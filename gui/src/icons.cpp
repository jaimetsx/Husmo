#include "icons.hpp"

#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QSvgRenderer>

namespace husmo::gui {

namespace {

[[nodiscard]] QString resource(IconName name) {
    switch (name) {
    case IconName::Start: return QStringLiteral(":/icons/start.svg");
    case IconName::Stop: return QStringLiteral(":/icons/stop.svg");
    case IconName::Clear: return QStringLiteral(":/icons/clear.svg");
    case IconName::Refresh: return QStringLiteral(":/icons/refresh.svg");
    case IconName::Interfaces: return QStringLiteral(":/icons/interfaces.svg");
    case IconName::Filter: return QStringLiteral(":/icons/filter.svg");
    case IconName::Layer: return QStringLiteral(":/icons/layer.svg");
    case IconName::App: return QStringLiteral(":/icons/husmo.svg");
    }
    return {};
}

[[nodiscard]] QIcon render(IconName name) {
    QSvgRenderer renderer(resource(name));
    QIcon result;
    if (!renderer.isValid()) {
        return result;
    }
    // Sizes for menus, toolbars and the title bar, at 1x and 2x scaling.
    for (const int size : {16, 20, 24, 32, 40, 48, 64, 256}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        painter.end();
        result.addPixmap(pixmap);
    }
    return result;
}

}  // namespace

QIcon icon(IconName name) {
    // Rendering is cheap but not free; every icon is drawn once.
    static QHash<int, QIcon> cache;
    const int key = static_cast<int>(name);
    if (const auto found = cache.constFind(key); found != cache.constEnd()) {
        return *found;
    }
    return *cache.insert(key, render(name));
}

}  // namespace husmo::gui
