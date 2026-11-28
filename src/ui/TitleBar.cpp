#include "TitleBar.h"

#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>

namespace scc {

namespace {
constexpr int kTitleBarHeight = 40;
constexpr int kButtonWidth = 46;
} // namespace

// ---------------------------------------------------------------------------
// WindowButton
// ---------------------------------------------------------------------------

WindowButton::WindowButton(Kind kind, QWidget* parent)
    : QAbstractButton(parent)
    , m_kind(kind)
{
    setCursor(Qt::ArrowCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedSize(kButtonWidth, kTitleBarHeight);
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
    return QSize(kButtonWidth, kTitleBarHeight);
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

    const bool isClose = (m_kind == Close);
    if (m_hover || isDown()) {
        QColor bg = isClose ? QColor(0xE8, 0x11, 0x23) : QColor(255, 255, 255, 26);
        if (isDown())
            bg = isClose ? QColor(0xF1, 0x70, 0x7A) : QColor(255, 255, 255, 42);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRect(rect());
    }

    const QColor glyph = (isClose && (m_hover || isDown())) ? Qt::white : theme::textPrimary();
    QPen pen(glyph, 1.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    const QPointF c = QRectF(rect()).center();
    const qreal h = 5.0;

    switch (m_kind) {
    case Minimize:
        p.drawLine(QPointF(c.x() - h, c.y()), QPointF(c.x() + h, c.y()));
        break;
    case Maximize:
        p.drawRoundedRect(QRectF(c.x() - h, c.y() - h, h * 2, h * 2), 1.5, 1.5);
        break;
    case Restore: {
        const qreal s = 4.3;
        p.drawRoundedRect(QRectF(c.x() - s + 1.2, c.y() - s - 0.0, s * 2 - 0.4, s * 2 - 0.4), 1.5,
                          1.5);
        QPainterPath front;
        front.addRoundedRect(QRectF(c.x() - s - 1.0, c.y() - s + 1.4, s * 2 - 0.4, s * 2 - 0.4),
                             1.5, 1.5);
        p.fillPath(front, theme::chromeBg());
        p.drawPath(front);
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
    setFixedHeight(kTitleBarHeight);
    setCursor(Qt::ArrowCursor);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 0, 0);
    layout->setSpacing(0);

    m_icon = new QLabel(this);
    m_icon->setFixedSize(18, 18);
    m_icon->setScaledContents(true);
    layout->addWidget(m_icon);
    layout->addSpacing(10);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("titleText"));
    layout->addWidget(m_title);

    layout->addSpacing(10);
    m_subtitle = new QLabel(this);
    m_subtitle->setObjectName(QStringLiteral("titleSubText"));
    layout->addWidget(m_subtitle);

    layout->addStretch(1);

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
}

void TitleBar::setTitle(const QString& title)
{
    m_title->setText(title);
}

void TitleBar::setSubtitle(const QString& subtitle)
{
    m_subtitle->setText(subtitle);
    m_subtitle->setVisible(!subtitle.isEmpty());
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
