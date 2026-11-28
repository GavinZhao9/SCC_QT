#include "UiAssets.h"

#include "Theme.h"

#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStandardPaths>

namespace scc {
namespace assets {

namespace {

constexpr int kScale = 2; // 按 2x 生成，QSS 里再缩到逻辑尺寸，HiDPI 下不发虚

QString assetDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                        + QStringLiteral("/scc_qt_ui");
    QDir().mkpath(dir);
    return dir;
}

QString toUrlPath(const QString& path)
{
    return QDir::toNativeSeparators(path).replace(QLatin1Char('\\'), QLatin1Char('/'));
}

QString makeChevron(const QString& fileName, Qt::ArrowType direction, const QColor& color)
{
    const QString path = assetDir() + QLatin1Char('/') + fileName;
    if (QFileInfo::exists(path))
        return toUrlPath(path);

    const int w = 10 * kScale;
    const int h = 6 * kScale;
    QPixmap pm(w, h);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QPointF c(w / 2.0, h / 2.0);
    const qreal span = w * 0.62;
    const qreal depth = h * 0.62;

    QPainterPath shape;
    switch (direction) {
    case Qt::UpArrow:
        shape.moveTo(c.x() - span / 2, c.y() + depth / 2);
        shape.lineTo(c.x(), c.y() - depth / 2);
        shape.lineTo(c.x() + span / 2, c.y() + depth / 2);
        break;
    case Qt::RightArrow:
        shape.moveTo(c.x() - depth / 2, c.y() - span / 2);
        shape.lineTo(c.x() + depth / 2, c.y());
        shape.lineTo(c.x() - depth / 2, c.y() + span / 2);
        break;
    case Qt::LeftArrow:
        shape.moveTo(c.x() + depth / 2, c.y() - span / 2);
        shape.lineTo(c.x() - depth / 2, c.y());
        shape.lineTo(c.x() + depth / 2, c.y() + span / 2);
        break;
    case Qt::DownArrow:
    default:
        shape.moveTo(c.x() - span / 2, c.y() - depth / 2);
        shape.lineTo(c.x(), c.y() + depth / 2);
        shape.lineTo(c.x() + span / 2, c.y() - depth / 2);
        break;
    }

    QPen pen(color, 1.5 * kScale, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(shape);
    p.end();

    pm.save(path, "PNG");
    return toUrlPath(path);
}

QString themedName(const QString& base, bool dark)
{
    return base + (dark ? QStringLiteral("-dark.png") : QStringLiteral("-light.png"));
}

} // namespace

QString chevronDown(bool dark)
{
    return makeChevron(themedName(QStringLiteral("chevron-down"), dark), Qt::DownArrow,
                       theme::ThemeManager::instance().color(theme::TextSecondary));
}

QString chevronUp(bool dark)
{
    return makeChevron(themedName(QStringLiteral("chevron-up"), dark), Qt::UpArrow,
                       theme::ThemeManager::instance().color(theme::TextSecondary));
}

QString chevronRight(bool dark)
{
    return makeChevron(themedName(QStringLiteral("chevron-right"), dark), Qt::RightArrow,
                       theme::ThemeManager::instance().color(theme::TextSecondary));
}

QString chevronDownDim(bool dark)
{
    return makeChevron(themedName(QStringLiteral("chevron-down-dim"), dark), Qt::DownArrow,
                       theme::ThemeManager::instance().color(theme::TextDisabled));
}

} // namespace assets
} // namespace scc
