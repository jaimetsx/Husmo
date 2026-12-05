#include "elapsed_time.hpp"

#include <algorithm>

namespace husmo::gui {

QString formatElapsed(std::chrono::seconds elapsed) {
    const auto total = std::max<long long>(elapsed.count(), 0);
    const long long hours = total / 3600;
    const long long minutes = (total / 60) % 60;
    const long long seconds = total % 60;
    const QChar zero(u'0');
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, zero)
            .arg(seconds, 2, 10, zero);
    }
    return QStringLiteral("%1:%2").arg(minutes, 2, 10, zero).arg(seconds, 2, 10, zero);
}

}  // namespace husmo::gui
