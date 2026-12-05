#pragma once

#include "husmo/capture.hpp"
#include "husmo/packet.hpp"

#include <QObject>

#include <atomic>
#include <cstddef>
#include <string>
#include <vector>

namespace husmo::gui {

// Runs a live capture on one or more interfaces from its own thread and hands
// packets to the GUI thread in batches, so heavy traffic does not flood the
// event queue.
class CaptureWorker : public QObject {
    Q_OBJECT

public:
    // `filter` is a BPF expression; empty captures everything.
    CaptureWorker(std::vector<std::string> devices, std::string filter, QObject* parent = nullptr);

    // Thread-safe. run() returns within about one read timeout (250 ms).
    void requestStop() noexcept { stop_requested_ = true; }

public slots:
    // Opens the interfaces and captures until requestStop() or until every
    // interface has failed.
    void run();

signals:
    // At least one interface is open and capturing.
    void started();
    // Each packet's interface_id is its device's index in the constructor list.
    void packetsCaptured(std::vector<husmo::PacketRecord> packets);
    // The interface at `index` could not be opened or stopped with an error.
    // The others go on.
    void interfaceFailed(std::size_t index, husmo::capture::CaptureError error);
    void finished();

private:
    std::vector<std::string> devices_;
    std::string filter_;
    std::atomic<bool> stop_requested_{false};
};

}  // namespace husmo::gui
