#pragma once

#include "husmo/capture.hpp"
#include "husmo/packet.hpp"

#include <QObject>

#include <atomic>
#include <string>
#include <vector>

namespace husmo::gui {

// Runs a live capture on its own thread and hands packets to the GUI thread
// in batches, so heavy traffic does not flood the event queue.
class CaptureWorker : public QObject {
    Q_OBJECT

public:
    explicit CaptureWorker(std::string device_name, QObject* parent = nullptr);

    // Thread-safe. run() returns within one read timeout (250 ms).
    void requestStop() noexcept { stop_requested_ = true; }

public slots:
    // Opens the interface and captures until requestStop() or an error.
    void run();

signals:
    void started();
    void packetsCaptured(std::vector<husmo::PacketRecord> packets);
    void failed(husmo::capture::CaptureError error);
    void finished();

private:
    std::string device_name_;
    std::atomic<bool> stop_requested_{false};
};

}  // namespace husmo::gui
