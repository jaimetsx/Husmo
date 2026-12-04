#include "capture_worker.hpp"

#include <chrono>
#include <utility>

namespace husmo::gui {

namespace {

constexpr auto batch_interval = std::chrono::milliseconds(100);

}  // namespace

CaptureWorker::CaptureWorker(std::string device_name, QObject* parent)
    : QObject(parent), device_name_(std::move(device_name)) {}

void CaptureWorker::run() {
    auto capture = capture::LiveCapture::open(device_name_);
    if (!capture) {
        emit failed(capture.error());
        emit finished();
        return;
    }
    emit started();

    std::vector<PacketRecord> batch;
    auto last_sent = std::chrono::steady_clock::now();
    const auto send_batch = [&] {
        if (!batch.empty()) {
            emit packetsCaptured(std::exchange(batch, {}));
        }
        last_sent = std::chrono::steady_clock::now();
    };

    while (!stop_requested_) {
        auto next = capture->next();
        if (!next) {
            send_batch();
            emit failed(next.error());
            break;
        }
        if (next->has_value()) {
            batch.push_back(std::move(**next));
        }
        if (std::chrono::steady_clock::now() - last_sent >= batch_interval) {
            send_batch();
        }
    }
    send_batch();
    emit finished();
}

}  // namespace husmo::gui
