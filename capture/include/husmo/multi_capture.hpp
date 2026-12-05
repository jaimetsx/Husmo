#pragma once

#include "husmo/capture.hpp"
#include "husmo/packet.hpp"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

namespace husmo::capture {

// A source that stopped because of an error. The other sources go on.
struct SourceFailure {
    std::size_t source;  // index in the list given to MultiCapture
    CaptureError error;
};

// What MultiCapture::wait() collected since the previous call.
struct CaptureBatch {
    std::vector<PacketRecord> packets;  // in arrival order
    std::vector<SourceFailure> failures;

    [[nodiscard]] bool empty() const noexcept { return packets.empty() && failures.empty(); }
};

// Reads several packet sources at once, each on its own thread, and merges
// their packets into one queue. Every packet's interface_id is set to the
// index of the source it came from.
//
// One thread per source keeps each read loop as simple as a single capture
// and lets a failing source end without disturbing the others.
class MultiCapture {
public:
    // Starts reading every source immediately.
    explicit MultiCapture(std::vector<std::unique_ptr<PacketSource>> sources);
    // Stops and joins the threads; takes at most one read timeout per source.
    ~MultiCapture();

    MultiCapture(const MultiCapture&) = delete;
    MultiCapture& operator=(const MultiCapture&) = delete;

    // Waits up to `timeout` until something happens, then returns everything
    // collected so far (possibly nothing). Returns at once if nothing is
    // pending and no source is running any more.
    [[nodiscard]] CaptureBatch wait(std::chrono::milliseconds timeout);

    // Number of sources still reading.
    [[nodiscard]] std::size_t running() const;

    // Asks every source to stop; returns without waiting for them.
    void request_stop() noexcept;

private:
    void read_source(std::stop_token stop, std::size_t index);

    std::vector<std::unique_ptr<PacketSource>> sources_;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    CaptureBatch pending_;     // guarded by mutex_
    std::size_t running_ = 0;  // guarded by mutex_
    // Last member: destroyed first, so the threads are joined before the
    // state they use goes away.
    std::vector<std::jthread> threads_;
};

}  // namespace husmo::capture
