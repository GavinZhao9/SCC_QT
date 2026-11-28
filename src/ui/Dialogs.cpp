#include "Dialogs.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include "core/I18n.h"
#include "ui/MessageDialog.h"
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

namespace scc {

namespace {

constexpr int kRuleCount = 10;

QTableWidget* makeTable(const QStringList& headers, QWidget* parent)
{
    auto* table = new QTableWidget(kRuleCount, headers.size(), parent);
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectItems);
    table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::AnyKeyPressed
                           | QAbstractItemView::SelectedClicked);
    table->setAlternatingRowColors(true);
    return table;
}

QTableWidgetItem* checkItem(bool checked)
{
    auto* item = new QTableWidgetItem;
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
    item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    return item;
}

} // namespace

// ===========================================================================
// SendSettingsDialog
// ===========================================================================

SendSettingsDialog::SendSettingsDialog(const SendSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(T("高级发送设置"));
    setMinimumWidth(520);

    m_interval = new QSpinBox(this);
    m_interval->setRange(20, 108000000);
    m_interval->setSingleStep(100);
    m_interval->setSuffix(QStringLiteral(" ms"));
    m_interval->setValue(m_settings.intervalMs);

    m_modeSingle = new QRadioButton(T("循环发送单行"), this);
    m_modeMulti = new QRadioButton(T("循环发送多行"), this);

    m_lineCurrent = new QRadioButton(T("当前行"), this);
    m_lineFixed = new QRadioButton(T("指定行"), this);
    for (QRadioButton* button : {m_modeSingle, m_modeMulti, m_lineCurrent, m_lineFixed})
        button->setAutoExclusive(false);

    m_modeGroup = new QButtonGroup(this);
    m_modeGroup->setExclusive(true);
    m_modeGroup->addButton(m_modeSingle, 0);
    m_modeGroup->addButton(m_modeMulti, 1);
    m_lineGroup = new QButtonGroup(this);
    m_lineGroup->setExclusive(true);
    m_lineGroup->addButton(m_lineCurrent, 0);
    m_lineGroup->addButton(m_lineFixed, 1);

    m_modeSingle->setChecked(m_settings.mode == 0);
    m_modeMulti->setChecked(m_settings.mode != 0);
    m_lineCurrent->setChecked(m_settings.whichLine == 0);
    m_lineFixed->setChecked(m_settings.whichLine != 0);

    m_singleLine = new QSpinBox(this);
    m_singleLine->setRange(1, 60000);
    m_singleLine->setValue(m_settings.singleLine);

    m_startLine = new QSpinBox(this);
    m_startLine->setRange(1, 60000);
    m_startLine->setValue(m_settings.startLine);

    m_endLine = new QSpinBox(this);
    m_endLine->setRange(1, 60000);
    m_endLine->setValue(m_settings.endLine);

    m_triggerDelay = new QSpinBox(this);
    m_triggerDelay->setRange(0, 60000);
    m_triggerDelay->setSuffix(QStringLiteral(" ms"));
    m_triggerDelay->setValue(m_settings.triggerDelayMs);

    auto* singleRow = new QHBoxLayout;
    singleRow->addWidget(m_lineCurrent);
    singleRow->addWidget(m_lineFixed);
    singleRow->addWidget(m_singleLine);
    singleRow->addStretch();

    auto* multiRow = new QHBoxLayout;
    multiRow->addWidget(new QLabel(T("从"), this));
    multiRow->addWidget(m_startLine);
    multiRow->addWidget(new QLabel(T("到"), this));
    multiRow->addWidget(m_endLine);
    multiRow->addStretch();

    auto* cycleBox = new QGroupBox(T("定时循环发送"), this);
    auto* cycleForm = new QFormLayout(cycleBox);
    cycleForm->addRow(T("发送间隔"), m_interval);
    cycleForm->addRow(m_modeSingle);
    cycleForm->addRow(T("单行来源"), singleRow);
    cycleForm->addRow(m_modeMulti);
    cycleForm->addRow(T("多行范围"), multiRow);

    m_rules = makeTable({T("收到第 N 行内容时"),
                         T("发送第 M 行"),
                         T("启用")},
                        this);
    for (int i = 0; i < kRuleCount; ++i) {
        const TriggerRule rule = (i < m_settings.rules.size()) ? m_settings.rules.at(i)
                                                               : TriggerRule{};
        auto* recv = new QTableWidgetItem(QString::number(rule.receivedLine));
        auto* send = new QTableWidgetItem(QString::number(rule.sendLine));
        m_rules->setItem(i, 0, recv);
        m_rules->setItem(i, 1, send);
        m_rules->setItem(i, 2, checkItem(rule.enabled));
    }

    auto* triggerBox = new QGroupBox(T("触发发送"), this);
    auto* triggerLayout = new QVBoxLayout(triggerBox);
    triggerLayout->addWidget(m_rules);
    auto* delayRow = new QHBoxLayout;
    delayRow->addWidget(new QLabel(T("触发后延迟"), this));
    delayRow->addWidget(m_triggerDelay);
    delayRow->addStretch();
    triggerLayout->addLayout(delayRow);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(T("应用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(T("隐藏"));
    connect(buttons, &QDialogButtonBox::accepted, this, &SendSettingsDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(cycleBox);
    layout->addWidget(triggerBox);
    layout->addWidget(buttons);

    connect(m_modeSingle, &QRadioButton::toggled, this, &SendSettingsDialog::updateEnabledState);
    connect(m_modeMulti, &QRadioButton::toggled, this, &SendSettingsDialog::updateEnabledState);
    connect(m_lineCurrent, &QRadioButton::toggled, this, &SendSettingsDialog::updateEnabledState);
    connect(m_lineFixed, &QRadioButton::toggled, this, &SendSettingsDialog::updateEnabledState);
    updateEnabledState();
}

void SendSettingsDialog::updateEnabledState()
{
    const bool single = m_modeSingle->isChecked();
    m_lineCurrent->setEnabled(single);
    m_lineFixed->setEnabled(single);
    m_singleLine->setEnabled(single && m_lineFixed->isChecked());
    m_startLine->setEnabled(!single);
    m_endLine->setEnabled(!single);
}

SendSettings SendSettingsDialog::settings() const
{
    return m_settings;
}

void SendSettingsDialog::onAccept()
{
    SendSettings s;
    s.intervalMs = m_interval->value();
    s.mode = m_modeGroup->checkedId() == 1 ? 1 : 0;
    s.whichLine = m_lineGroup->checkedId() == 1 ? 1 : 0;
    s.singleLine = m_singleLine->value();
    s.startLine = m_startLine->value();
    s.endLine = m_endLine->value();
    s.triggerDelayMs = m_triggerDelay->value();

    for (int i = 0; i < kRuleCount; ++i) {
        TriggerRule rule;
        const auto* recvItem = m_rules->item(i, 0);
        const auto* sendItem = m_rules->item(i, 1);
        const auto* check = m_rules->item(i, 2);
        rule.receivedLine = recvItem ? recvItem->text().toInt() : 0;
        rule.sendLine = sendItem ? sendItem->text().toInt() : 0;
        rule.enabled = check && check->checkState() == Qt::Checked;

        if (rule.enabled && (rule.receivedLine < 1 || rule.receivedLine > 60000
                             || rule.sendLine < 1 || rule.sendLine > 60000)) {
            MessageDialog::warning(this, T("参数错误"),
                                 T("第 %1 条触发规则的行号必须在 1~60000 之间")
                                     .arg(i + 1));
            return;
        }
        s.rules.append(rule);
    }

    if (s.mode == 1 && s.endLine < s.startLine) {
        MessageDialog::warning(this, T("参数错误"),
                             T("多行范围的结束行不能小于起始行"));
        return;
    }

    m_settings = s;
    accept();
}

// ===========================================================================
// FilterDialog
// ===========================================================================

FilterDialog::FilterDialog(const FilterSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(T("报文过滤"));
    setMinimumWidth(440);

    m_enabled = new QCheckBox(T("启用字节过滤（只显示匹配的报文）"), this);
    m_enabled->setChecked(m_settings.enabled);
    m_onlyCurrent = new QCheckBox(T("只监视当前串口"), this);
    m_onlyCurrent->setChecked(m_settings.onlyCurrentPort);

    m_rules = makeTable({T("第 N 个字节"),
                         T("值（十六进制）"),
                         T("启用")},
                        this);
    for (int i = 0; i < kRuleCount; ++i) {
        const FilterRule rule = (i < m_settings.rules.size()) ? m_settings.rules.at(i)
                                                              : FilterRule{};
        auto* no = new QTableWidgetItem(rule.byteNo > 0 ? QString::number(rule.byteNo)
                                                        : QString());
        auto* value = new QTableWidgetItem(
            rule.byteNo > 0 ? QStringLiteral("%1").arg(rule.value, 2, 16, QLatin1Char('0')).toUpper()
                            : QString());
        m_rules->setItem(i, 0, no);
        m_rules->setItem(i, 1, value);
        m_rules->setItem(i, 2, checkItem(rule.enabled));
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(T("应用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(T("隐藏"));
    connect(buttons, &QDialogButtonBox::accepted, this, &FilterDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_enabled);
    layout->addWidget(m_onlyCurrent);
    layout->addWidget(m_rules);
    layout->addWidget(buttons);
}

FilterSettings FilterDialog::settings() const
{
    return m_settings;
}

void FilterDialog::onAccept()
{
    FilterSettings s;
    s.enabled = m_enabled->isChecked();
    s.onlyCurrentPort = m_onlyCurrent->isChecked();

    for (int i = 0; i < kRuleCount; ++i) {
        FilterRule rule;
        const auto* noItem = m_rules->item(i, 0);
        const auto* valueItem = m_rules->item(i, 1);
        const auto* check = m_rules->item(i, 2);

        bool okNo = false;
        bool okValue = false;
        const int byteNo = noItem ? noItem->text().trimmed().toInt(&okNo) : 0;
        const QString valueText = valueItem ? valueItem->text().trimmed() : QString();
        const int value = valueText.isEmpty() ? 0 : valueText.toInt(&okValue, 16);

        rule.enabled = check && check->checkState() == Qt::Checked;
        if (!rule.enabled)
            continue;

        if (!okNo || byteNo < 1 || byteNo > 255) {
            MessageDialog::warning(
                this, T("参数错误"),
                T("第 %1 条过滤规则的字节序号必须在 1~255 之间").arg(i + 1));
            return;
        }
        if (!okValue || value < 0 || value > 255) {
            MessageDialog::warning(this, T("参数错误"),
                                 T("第 %1 条过滤规则的字节值必须是 00~FF").arg(i + 1));
            return;
        }
        rule.byteNo = byteNo;
        rule.value = value;
        s.rules.append(rule);
    }

    m_settings = s;
    accept();
}

// ===========================================================================
// TransmitDialog
// ===========================================================================

TransmitDialog::TransmitDialog(const TransmitSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(T("端口转发"));
    setMinimumWidth(340);

    m_enabled = new QCheckBox(T("启用转发（任一端口收到的数据转发到另一端口）"), this);
    m_enabled->setChecked(m_settings.enabled);

    m_src = new QComboBox(this);
    m_dst = new QComboBox(this);
    for (int i = 1; i <= 255; ++i) {
        m_src->addItem(QStringLiteral("COM%1").arg(i));
        m_dst->addItem(QStringLiteral("COM%1").arg(i));
    }
    m_src->setCurrentIndex(m_settings.srcPort - 1);
    m_dst->setCurrentIndex(m_settings.dstPort - 1);

    auto* form = new QFormLayout;
    form->addRow(T("端口 A"), m_src);
    form->addRow(T("端口 B"), m_dst);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(T("应用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(T("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &TransmitDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_enabled);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

TransmitSettings TransmitDialog::settings() const
{
    return m_settings;
}

void TransmitDialog::onAccept()
{
    if (m_src->currentIndex() == m_dst->currentIndex()) {
        MessageDialog::warning(this, T("参数错误"),
                             T("必须选择两个不同的串口"));
        return;
    }
    m_settings.enabled = m_enabled->isChecked();
    m_settings.srcPort = m_src->currentIndex() + 1;
    m_settings.dstPort = m_dst->currentIndex() + 1;
    accept();
}

// ===========================================================================
// AutoSaveDialog
// ===========================================================================

AutoSaveDialog::AutoSaveDialog(const AutoSaveSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(T("自动保存"));
    setMinimumWidth(460);

    m_enabled = new QCheckBox(T("启用定时保存监视内容"), this);
    m_enabled->setChecked(m_settings.enabled);

    m_clear = new QCheckBox(T("每次保存后清空显示"), this);
    m_clear->setChecked(m_settings.clearAfterSave);

    m_interval = new QSpinBox(this);
    m_interval->setRange(1, 60000);
    m_interval->setSuffix(T(" 分钟"));
    m_interval->setValue(m_settings.intervalMinutes);

    m_directory = new QLineEdit(m_settings.directory, this);
    auto* browse = new QPushButton(T("浏览…"), this);
    connect(browse, &QPushButton::clicked, this, &AutoSaveDialog::onBrowse);

    auto* dirRow = new QHBoxLayout;
    dirRow->addWidget(m_directory);
    dirRow->addWidget(browse);

    auto* form = new QFormLayout;
    form->addRow(T("保存间隔"), m_interval);
    form->addRow(T("保存目录"), dirRow);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(T("应用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(T("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &AutoSaveDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_enabled);
    layout->addWidget(m_clear);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

void AutoSaveDialog::onBrowse()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, T("选择自动保存目录"), m_directory->text());
    if (!dir.isEmpty())
        m_directory->setText(dir);
}

AutoSaveSettings AutoSaveDialog::settings() const
{
    return m_settings;
}

void AutoSaveDialog::onAccept()
{
    const QString dir = m_directory->text().trimmed();
    if (m_enabled->isChecked() && dir.isEmpty()) {
        MessageDialog::warning(this, T("参数错误"),
                             T("启用自动保存时必须选择保存目录"));
        return;
    }

    m_settings.enabled = m_enabled->isChecked();
    m_settings.clearAfterSave = m_clear->isChecked();
    m_settings.intervalMinutes = m_interval->value();
    m_settings.directory = dir;
    accept();
}

} // namespace scc
