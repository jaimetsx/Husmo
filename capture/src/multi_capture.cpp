#include "husmo/multi_capture.hpp"

#include <utility>

namespace husmo::capture {

MultiCapture::MultiCapture(std::vector<std::unique_ptr<PacketSource>> sources)
    : sources_(std::move(sources)), running_(sources_.size()) {
    threads_.reserve(sources_.size());
    for (std::size_t index = 0; index < sources_.size(); ++index) {
        threads_.emplace_back([this, index](std::stop_token stop) { read_source(stop, index); });
    }
}

MultiCapture::~MultiCapture() {
    request_stop();
    threads_.clear();  // joins; done explicitly to make the order obvious
}

CaptureBatch MultiCapture::wait(std::chrono::milliseconds timeout) {
    std::unique_lock lock(mutex_);
    changed_.wait_for(lock, timeout, [this] { return !pending_.empty() || running_ == 0; });
    return std::exchange(pending_, {});
}

std::size_t MultiCapture::running() const {
    const std::scoped_lock lock(mutex_);
    return running_;
}

void MultiCapture::request_stop() noexcept {
    for (std::jthread& thread : threads_) {
        thread.request_stop();
    }
}

void MultiCapture::read_source(std::stop_token stop, std::size_t index) {
    PacketSource& source = *sources_[index];
    const auto interface_id = static_cast<std::uint32_t>(index);

    while (!stop.stop_requested()) {
        auto next = source.next();
        if (!next) {
            const std::scoped_lock lock(mutex_);
            pending_.failures.push_back({index, next.error()});
            break;  // notified below, together with the change in running_
        }
        if (!next->has_value()) {
            continue;  // read timeout: nothing to report
        }
        PacketRecord& packet = **next;
        packet.interface_id = interface_id;
        {
            const std::scoped_lock lock(mutex_);
            pending_.packets.push_back(std::move(packet));
        }
        changed_.notify_one();
    }

    {
        const std::scoped_lock lock(mutex_);
        --running_;
    }
    changed_.notify_one();
}

}  // namespace husmo::capture
