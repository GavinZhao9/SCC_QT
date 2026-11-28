#include "UiAssets.h"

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

// 画一个圆角 chevron，返回写好的 PNG 路径
QString makeChevron(const QString& fileName, Qt::ArrowType direction, const QColor& color)
{
    const QString path = assetDir() + QLatin1Char('/') + fileName;
    if (QFileInfo::exists(path))
        return toUrlPath(path);

    const int w = 20 * kScale / 2 * 2; // 逻辑 10px -> 2x
    const int h = 12 * kScale / 2 * 2;
    QPixmap pm(w, h);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QPointF c(w / 2.0, h / 2.0);
    const qreal span = w * 0.55;
    const qreal depth = h * 0.55;

    QPainterPath path2;
    switch (direction) {
    case Qt::UpArrow:
        path2.moveTo(c.x() - span / 2, c.y() + depth / 2);
        path2.lineTo(c.x(), c.y() - depth / 2);
        path2.lineTo(c.x() + span / 2, c.y() + depth / 2);
        break;
    case Qt::RightArrow:
        path2.moveTo(c.x() - depth / 2, c.y() - span / 2);
        path2.lineTo(c.x() + depth / 2, c.y());
        path2.lineTo(c.x() - depth / 2, c.y() + span / 2);
        break;
    case Qt::LeftArrow:
        path2.moveTo(c.x() + depth / 2, c.y() - span / 2);
        path2.lineTo(c.x() - depth / 2, c.y());
        path2.lineTo(c.x() + depth / 2, c.y() + span / 2);
        break;
    case Qt::DownArrow:
    default:
        path2.moveTo(c.x() - span / 2, c.y() - depth / 2);
        path2.lineTo(c.x(), c.y() + depth / 2);
        path2.lineTo(c.x() + span / 2, c.y() - depth / 2);
        break;
    }

    QPen pen(color, 1.5 * kScale, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(path2);
    p.end();

    pm.save(path, "PNG");
    return toUrlPath(path);
}

} // namespace

QString chevronDown()
{
    return makeChevron(QStringLiteral("chevron-down.png"), Qt::DownArrow,
                       QColor(0xa1, 0xa1, 0xa6));
}

QString chevronUp()
{
    return makeChevron(QStringLiteral("chevron-up.png"), Qt::UpArrow, QColor(0xa1, 0xa1, 0xa6));
}

QString chevronRight()
{
    return makeChevron(QStringLiteral("chevron-right.png"), Qt::RightArrow,
                       QColor(0xa1, 0xa1, 0xa6));
}

QString chevronDownDim()
{
    return makeChevron(QStringLiteral("chevron-down-dim.png"), Qt::DownArrow,
                       QColor(0x5a, 0x5a, 0x5f));
}

} // namespace assets
} // namespace scc
