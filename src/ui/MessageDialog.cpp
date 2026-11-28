#include "MessageDialog.h"

#include "core/I18n.h"
#include "ui/Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWindow>

namespace scc {

namespace {

constexpr int kCorner = 10;
constexpr int kIconSize = 36;

QColor accentFor(MessageDialog::Kind kind)
{
    switch (kind) {
    case MessageDialog::Kind::Warning:
        return theme::ThemeManager::instance().color(theme::StateWarn);
    case MessageDialog::Kind::Error:
        return theme::ThemeManager::instance().color(theme::StateError);
    case MessageDialog::Kind::Info:
    case MessageDialog::Kind::Question:
    default:
        return theme::ThemeManager::instance().color(theme::Accent);
    }
}

// 矢量图标：圆（信息/错误/询问）或三角（警告）+ 字形
class DialogIcon : public QWidget
{
public:
    DialogIcon(MessageDialog::Kind kind, QWidget* parent) : QWidget(parent), m_kind(kind)
    {
        setFixedSize(kIconSize, kIconSize);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QColor fill = accentFor(m_kind);
        const qreal c = kIconSize / 2.0;

        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        if (m_kind == MessageDialog::Kind::Warning) {
            QPainterPath tri;
            tri.moveTo(c, 2.0);
            tri.lineTo(kIconSize - 2.0, kIconSize - 3.0);
            tri.lineTo(2.0, kIconSize - 3.0);
            tri.closeSubpath();
            p.drawPath(tri);
        } else {
            p.drawEllipse(QPointF(c, c), c - 1.0, c - 1.0);
        }

        p.setPen(Qt::white);
        p.setBrush(Qt::white);
        if (m_kind == MessageDialog::Kind::Error) {
            QPen pen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap);
            p.setPen(pen);
            p.drawLine(QPointF(c - 5.5, c - 5.5), QPointF(c + 5.5, c + 5.5));
            p.drawLine(QPointF(c + 5.5, c - 5.5), QPointF(c - 5.5, c + 5.5));
        } else if (m_kind == MessageDialog::Kind::Question) {
            QFont f = font();
            f.setPixelSize(20);
            f.setBold(true);
            p.setFont(f);
            p.drawText(rect(), Qt::AlignCenter, QStringLiteral("?"));
        } else {
            // 信息：i —— 上方圆点 + 下方竖条
            const qreal top = (m_kind == MessageDialog::Kind::Warning) ? c - 6.0 : c - 8.0;
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(c, top), 1.9, 1.9);
            QPen bar(Qt::white, 3.0, Qt::SolidLine, Qt::RoundCap);
            p.setPen(bar);
            p.drawLine(QPointF(c, top + 5.0), QPointF(c, top + 13.0));
        }
    }

private:
    MessageDialog::Kind m_kind;
};

} // namespace

MessageDialog::MessageDialog(QWidget* parent, Kind kind, const QString& title,
                             const QString& text, bool confirm)
    : QDialog(parent)
    , m_kind(kind)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 18);
    root->setSpacing(0);

    auto* head = new QHBoxLayout();
    head->setSpacing(14);
    head->addWidget(new DialogIcon(kind, this), 0, Qt::AlignTop);

    auto* textCol = new QVBoxLayout();
    textCol->setSpacing(6);

    auto* titleLabel = new QLabel(title, this);
    titleLabel->setObjectName(QStringLiteral("dlgTitle"));
    titleLabel->setWordWrap(true);
    textCol->addWidget(titleLabel);

    auto* bodyLabel = new QLabel(text, this);
    bodyLabel->setObjectName(QStringLiteral("dlgBody"));
    bodyLabel->setWordWrap(true);
    bodyLabel->setTextFormat(Qt::AutoText);
    bodyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    textCol->addWidget(bodyLabel);

    head->addLayout(textCol, 1);
    root->addLayout(head);
    root->addSpacing(18);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    btnRow->addStretch(1);

    if (confirm) {
        auto* cancel = new QPushButton(T("取消"), this);
        cancel->setObjectName(QStringLiteral("dialogButton"));
        cancel->setCursor(Qt::PointingHandCursor);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        btnRow->addWidget(cancel);
    }

    auto* ok = new QPushButton(confirm ? T("确定") : T("关闭"), this);
    ok->setObjectName(QStringLiteral("primaryButton"));
    ok->setCursor(Qt::PointingHandCursor);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, [this] { accept(); });
    btnRow->addWidget(ok);

    root->addLayout(btnRow);

    setMinimumWidth(380);
    adjustSize();

    if (parent != nullptr) {
        const QWidget* anchor = parent->window() != nullptr ? parent->window() : parent;
        const QRect geo = anchor->frameGeometry();
        move(geo.center() - QPoint(width() / 2, height() / 2));
    }
}

void MessageDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    p.setPen(QPen(tm.color(theme::BorderStrong), 1.0));
    p.setBrush(tm.color(theme::BgPanel));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), kCorner, kCorner);
}

void MessageDialog::mousePressEvent(QMouseEvent* event)
{
    // 无边框：按住对话框任意空白处即可拖动
    if (event->button() == Qt::LeftButton && windowHandle() != nullptr) {
        windowHandle()->startSystemMove();
        event->accept();
        return;
    }
    QDialog::mousePressEvent(event);
}

void MessageDialog::info(QWidget* parent, const QString& title, const QString& text)
{
    MessageDialog dlg(parent, Kind::Info, title, text, false);
    dlg.exec();
}

void MessageDialog::warning(QWidget* parent, const QString& title, const QString& text)
{
    MessageDialog dlg(parent, Kind::Warning, title, text, false);
    dlg.exec();
}

void MessageDialog::error(QWidget* parent, const QString& title, const QString& text)
{
    MessageDialog dlg(parent, Kind::Error, title, text, false);
    dlg.exec();
}

bool MessageDialog::confirm(QWidget* parent, const QString& title, const QString& text)
{
    MessageDialog dlg(parent, Kind::Question, title, text, true);
    return dlg.exec() == QDialog::Accepted;
}

} // namespace scc
