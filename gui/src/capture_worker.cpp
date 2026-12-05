#include "capture_worker.hpp"

#include "husmo/multi_capture.hpp"

#include <chrono>
#include <memory>
#include <utility>

namespace husmo::gui {

namespace {

constexpr auto batch_interval = std::chrono::milliseconds(100);

}  // namespace

CaptureWorker::CaptureWorker(std::vector<std::string> devices, std::string filter,
                             QObject* parent)
    : QObject(parent), devices_(std::move(devices)), filter_(std::move(filter)) {}

void CaptureWorker::run() {
    // MultiCapture numbers the sources it is given; `opened[i]` is the
    // position in devices_ of source i, used to report everything in terms of
    // the caller's list.
    std::vector<std::unique_ptr<capture::PacketSource>> sources;
    std::vector<std::size_t> opened;
    for (std::size_t index = 0; index < devices_.size() && !stop_requested_; ++index) {
        auto capture = capture::LiveCapture::open(devices_[index], filter_);
        if (!capture) {
            emit interfaceFailed(index, capture.error());
            continue;
        }
        sources.push_back(std::make_unique<capture::LiveCapture>(std::move(*capture)));
        opened.push_back(index);
    }
    if (sources.empty() || stop_requested_) {
        emit finished();
        return;
    }
    emit started();

    capture::MultiCapture capture(std::move(sources));
    std::vector<PacketRecord> batch;
    auto last_sent = std::chrono::steady_clock::now();
    const auto send_batch = [&] {
        if (!batch.empty()) {
            emit packetsCaptured(std::exchange(batch, {}));
        }
        last_sent = std::chrono::steady_clock::now();
    };

    while (!stop_requested_ && capture.running() > 0) {
        capture::CaptureBatch events = capture.wait(batch_interval);
        for (PacketRecord& packet : events.packets) {
            packet.interface_id = static_cast<std::uint32_t>(opened[packet.interface_id]);
            batch.push_back(std::move(packet));
        }
        for (const capture::SourceFailure& failure : events.failures) {
            emit interfaceFailed(opened[failure.source], failure.error);
        }
        if (std::chrono::steady_clock::now() - last_sent >= batch_interval) {
            send_batch();
        }
    }
    send_batch();
    emit finished();
}

}  // namespace husmo::gui
