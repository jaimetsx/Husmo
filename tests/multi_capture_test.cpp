#include "husmo/multi_capture.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <deque>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

using namespace husmo;
using namespace husmo::capture;
using namespace std::chrono_literals;
using husmo::test::make_record;

namespace {

using SourceResult = Result<std::optional<PacketRecord>, CaptureError>;

// Hands out a fixed script of results, then reports "no packet" forever,
// pausing like a real read timeout would.
class ScriptedSource final : public PacketSource {
public:
    explicit ScriptedSource(std::deque<SourceResult> script) : script_(std::move(script)) {}

    SourceResult next() override {
        if (script_.empty()) {
            std::this_thread::sleep_for(5ms);
            return std::optional<PacketRecord>{};
        }
        SourceResult result = std::move(script_.front());
        script_.pop_front();
        return result;
    }

private:
    std::deque<SourceResult> script_;
};

SourceResult packet(std::uint8_t marker) {
    return std::optional<PacketRecord>{make_record({marker})};
}

SourceResult no_packet() {
    return std::optional<PacketRecord>{};
}

SourceResult failure(std::string detail) {
    return CaptureError{CaptureErrorKind::ReadFailed, std::move(detail)};
}

std::unique_ptr<PacketSource> source(std::deque<SourceResult> script) {
    return std::make_unique<ScriptedSource>(std::move(script));
}

// Collects until `packets` packets and `failures` failures arrived, or a
// generous deadline passes (so a bug fails the test instead of hanging it).
CaptureBatch collect(MultiCapture& capture, std::size_t packets, std::size_t failures) {
    CaptureBatch all;
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while ((all.packets.size() < packets || all.failures.size() < failures) &&
           std::chrono::steady_clock::now() < deadline) {
        CaptureBatch batch = capture.wait(50ms);
        for (PacketRecord& record : batch.packets) {
            all.packets.push_back(std::move(record));
        }
        for (SourceFailure& failure : batch.failures) {
            all.failures.push_back(std::move(failure));
        }
    }
    return all;
}

}  // namespace

TEST(MultiCapture, MergesPacketsAndTagsTheirInterface) {
    std::vector<std::unique_ptr<PacketSource>> sources;
    sources.push_back(source({packet(1), no_packet(), packet(2)}));
    sources.push_back(source({packet(10)}));
    MultiCapture capture(std::move(sources));

    const CaptureBatch all = collect(capture, 3, 0);
    ASSERT_EQ(all.packets.size(), 3u);
    EXPECT_TRUE(all.failures.empty());
    for (const PacketRecord& record : all.packets) {
        ASSERT_EQ(record.data.size(), 1u);
        const std::uint32_t expected_interface = record.data[0] < 10 ? 0u : 1u;
        EXPECT_EQ(record.interface_id, expected_interface);
    }
    EXPECT_EQ(capture.running(), 2u);
}

TEST(MultiCapture, KeepsTheOrderOfEachSource) {
    std::vector<std::unique_ptr<PacketSource>> sources;
    sources.push_back(source({packet(1), packet(2), packet(3), packet(4)}));
    MultiCapture capture(std::move(sources));

    const CaptureBatch all = collect(capture, 4, 0);
    ASSERT_EQ(all.packets.size(), 4u);
    for (std::size_t i = 0; i < all.packets.size(); ++i) {
        EXPECT_EQ(all.packets[i].data[0], i + 1);
    }
}

TEST(MultiCapture, AFailingSourceDoesNotStopTheOthers) {
    std::vector<std::unique_ptr<PacketSource>> sources;
    sources.push_back(source({failure("cable unplugged")}));
    sources.push_back(source({no_packet(), packet(7)}));
    MultiCapture capture(std::move(sources));

    const CaptureBatch all = collect(capture, 1, 1);
    ASSERT_EQ(all.failures.size(), 1u);
    EXPECT_EQ(all.failures[0].source, 0u);
    EXPECT_EQ(all.failures[0].error.detail, "cable unplugged");
    ASSERT_EQ(all.packets.size(), 1u);
    EXPECT_EQ(all.packets[0].interface_id, 1u);
    EXPECT_EQ(capture.running(), 1u);
}

TEST(MultiCapture, WaitReturnsAtOnceWhenEverySourceEnded) {
    std::vector<std::unique_ptr<PacketSource>> sources;
    sources.push_back(source({failure("a")}));
    sources.push_back(source({failure("b")}));
    MultiCapture capture(std::move(sources));

    const CaptureBatch all = collect(capture, 0, 2);
    EXPECT_EQ(all.failures.size(), 2u);
    EXPECT_EQ(capture.running(), 0u);

    const auto before = std::chrono::steady_clock::now();
    EXPECT_TRUE(capture.wait(10s).empty());
    EXPECT_LT(std::chrono::steady_clock::now() - before, 1s);
}

TEST(MultiCapture, StopEndsEverySource) {
    std::vector<std::unique_ptr<PacketSource>> sources;
    sources.push_back(source({}));
    sources.push_back(source({}));
    MultiCapture capture(std::move(sources));

    capture.request_stop();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (capture.running() > 0 && std::chrono::steady_clock::now() < deadline) {
        (void)capture.wait(50ms);
    }
    EXPECT_EQ(capture.running(), 0u);
}

TEST(MultiCapture, WorksWithNoSources) {
    MultiCapture capture({});
    EXPECT_EQ(capture.running(), 0u);
    EXPECT_TRUE(capture.wait(1s).empty());
}
