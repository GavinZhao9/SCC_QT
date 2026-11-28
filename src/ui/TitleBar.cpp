#include "TitleBar.h"

#include "AppInfo.h"
#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>

#include <cmath>

namespace scc {

namespace {
constexpr int kTitleBarHeight = 44;
constexpr int kButtonWidth = 46;
} // namespace

// ---------------------------------------------------------------------------
// WindowButton
// ---------------------------------------------------------------------------

WindowButton::WindowButton(Kind kind, QWidget* parent)
    : QAbstractButton(parent)
    , m_kind(kind)
{
    const auto& tm = theme::ThemeManager::instance();
    setCursor(Qt::ArrowCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedSize(tm.scaled(kButtonWidth), tm.scaled(kTitleBarHeight));
}

void WindowButton::setKind(Kind kind)
{
    if (m_kind == kind)
        return;
    m_kind = kind;
    update();
}

QSize WindowButton::sizeHint() const
{
    return size();
}

void WindowButton::enterEvent(QEnterEvent* event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void WindowButton::leaveEvent(QEvent* event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void WindowButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    const bool isClose = (m_kind == Close);
    const bool active = m_hover || isDown();

    // 背景只在 hover/pressed 出现，且取主题 token：
    // 之前用 rgba(255,255,255,26) 叠在浅色 chrome 上几乎不可见（1.02:1）
    if (active) {
        QColor bg;
        if (isClose)
            bg = isDown() ? tm.color(theme::DangerFillPressed) : tm.color(theme::DangerFill);
        else
            bg = isDown() ? tm.color(theme::GlyphFillPressed) : tm.color(theme::GlyphFillHover);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRect(rect());
    }

    const QColor glyph =
        (isClose && active) ? tm.color(theme::OnAccent) : tm.color(theme::TextPrimary);
    // 笔画固定 1.5px：1.1px 落在像素中间会被 AA 摊成两行各 55%，峰值亮度只剩一半
    const qreal penWidth = qMax<qreal>(1.4, 1.1 * devicePixelRatioF());
    QPen pen(glyph, penWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    // 字形中心吸附到半像素，保证笔画满覆盖
    const QPointF c(std::floor(width() / 2.0) + 0.5, std::floor(height() / 2.0) + 0.5);
    const qreal h = tm.scaled(6.0); // 12x12 字形区

    switch (m_kind) {
    case Minimize:
        p.drawLine(QPointF(c.x() - h, c.y()), QPointF(c.x() + h, c.y()));
        break;
    case Maximize:
        p.drawRoundedRect(QRectF(c.x() - h, c.y() - h, h * 2, h * 2), 1.5, 1.5);
        break;
    case Restore: {
        const qreal s = tm.scaled(4.8);
        p.drawRoundedRect(QRectF(c.x() - s + 1.4, c.y() - s - 1.7, s * 2, s * 2), 1.5, 1.5);
        const QColor fill =
            active ? (isDown() ? tm.color(theme::GlyphFillPressed)
                               : tm.color(theme::GlyphFillHover))
                   : tm.color(theme::BgChrome);
        p.setBrush(fill);
        p.drawRoundedRect(QRectF(c.x() - s - 1.0, c.y() - s + 1.7, s * 2, s * 2), 1.5, 1.5);
        break;
    }
    case Close:
        p.drawLine(QPointF(c.x() - h, c.y() - h), QPointF(c.x() + h, c.y() + h));
        p.drawLine(QPointF(c.x() + h, c.y() - h), QPointF(c.x() - h, c.y() + h));
        break;
    }
}

// ---------------------------------------------------------------------------
// TitleBar
// ---------------------------------------------------------------------------

TitleBar::TitleBar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("titleBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setCursor(Qt::ArrowCursor);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 0, 0, 0);
    layout->setSpacing(0);

    m_icon = new QLabel(this);
    m_icon->setFixedSize(20, 20);
    m_icon->setScaledContents(false);
    m_icon->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_icon);
    layout->addSpacing(8);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("titleText"));
    layout->addWidget(m_title);

    layout->addStretch(1);

    m_credit = new QLabel(this);
    m_credit->setObjectName(QStringLiteral("titleCredit"));
    m_credit->setText(
        QStringLiteral("作者：%1    邮箱：%2")
            .arg(QString::fromLatin1(appinfo::Author),
                 QString::fromLatin1(appinfo::Email)));
    m_credit->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_credit->setToolTip(QStringLiteral("作者：%1\n邮箱：%2")
                             .arg(QString::fromLatin1(appinfo::Author),
                                  QString::fromLatin1(appinfo::Email)));
    layout->addWidget(m_credit, 0, Qt::AlignVCenter);
    layout->addSpacing(12);

    m_minimize = new WindowButton(WindowButton::Minimize, this);
    m_maximize = new WindowButton(WindowButton::Maximize, this);
    m_close = new WindowButton(WindowButton::Close, this);
    m_close->setObjectName(QStringLiteral("closeButton"));
    for (WindowButton* b : {m_minimize, m_maximize})
        b->setObjectName(QStringLiteral("windowButton"));

    layout->addWidget(m_minimize);
    layout->addWidget(m_maximize);
    layout->addWidget(m_close);

    connect(m_minimize, &QAbstractButton::clicked, this, &TitleBar::minimizeRequested);
    connect(m_maximize, &QAbstractButton::clicked, this, &TitleBar::maximizeRestoreRequested);
    connect(m_close, &QAbstractButton::clicked, this, &TitleBar::closeRequested);
    connect(&theme::ThemeManager::instance(), &theme::ThemeManager::changed, this,
            [this] { applyUiScale(); });
    applyUiScale();
}

void TitleBar::applyUiScale()
{
    const auto& tm = theme::ThemeManager::instance();
    setFixedHeight(tm.scaled(kTitleBarHeight));
    if (auto* layout = qobject_cast<QHBoxLayout*>(this->layout())) {
        layout->setContentsMargins(tm.scaled(8), 0, 0, 0);
        layout->setSpacing(0);
    }
    m_icon->setFixedSize(tm.scaled(20), tm.scaled(20));
    for (WindowButton* button : {m_minimize, m_maximize, m_close})
        button->setFixedSize(tm.scaled(kButtonWidth), tm.scaled(kTitleBarHeight));
}

void TitleBar::setTitle(const QString& title)
{
    m_title->setText(title);
}

void TitleBar::setSubtitle(const QString& subtitle)
{
    Q_UNUSED(subtitle); // 原版标题栏没有副标题，保留接口以兼容调用点
}

void TitleBar::setMaximized(bool maximized)
{
    m_maximize->setKind(maximized ? WindowButton::Restore : WindowButton::Maximize);
    m_maximize->setToolTip(maximized ? QStringLiteral("向下还原") : QStringLiteral("最大化"));
}

void TitleBar::setAppIcon(const QPixmap& pixmap)
{
    m_icon->setPixmap(pixmap);
}

void TitleBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        if (QWindow* handle = window()->windowHandle()) {
            handle->startSystemMove();
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit maximizeRestoreRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace scc
