#pragma once

#include <QDialog>
#include <QString>
#include <QVector>

class QCheckBox;
class QButtonGroup;
class QComboBox;
class QLineEdit;
class QRadioButton;
class QSpinBox;
class QTableWidget;

namespace scc {

// ---------------------------------------------------------------------------
// 配置数据结构（与原版注册表键对应，读写由 MainWindow 负责）
// ---------------------------------------------------------------------------

struct TriggerRule
{
    bool enabled = false;
    int receivedLine = 0; // 收到第几行（1 基）
    int sendLine = 0;     // 发送第几行（1 基）
};

struct SendSettings
{
    int intervalMs = 1000;
    int mode = 0;        // 0 = 单行，1 = 多行循环
    int whichLine = 0;   // 0 = 当前行，1 = 指定行
    int singleLine = 1;
    int startLine = 1;
    int endLine = 2;
    int triggerDelayMs = 0;
    QVector<TriggerRule> rules; // 固定 10 条
};

struct FilterRule
{
    bool enabled = false;
    int byteNo = 0; // 1..255
    int value = 0;  // 0..255
};

struct FilterSettings
{
    bool enabled = false;
    bool onlyCurrentPort = false;
    QVector<FilterRule> rules; // 固定 10 条
};

struct TransmitSettings
{
    bool enabled = false;
    int srcPort = 1; // 1 基
    int dstPort = 2; // 1 基
};

struct AutoSaveSettings
{
    bool enabled = false;
    bool clearAfterSave = false;
    int intervalMinutes = 1;
    QString directory;
};

// ---------------------------------------------------------------------------
// 对话框
// ---------------------------------------------------------------------------

class SendSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SendSettingsDialog(const SendSettings& settings, QWidget* parent = nullptr);

    SendSettings settings() const;

private slots:
    void updateEnabledState();
    void onAccept();

private:
    SendSettings m_settings;
    QButtonGroup* m_modeGroup = nullptr;
    QButtonGroup* m_lineGroup = nullptr;

    QSpinBox* m_interval = nullptr;
    QRadioButton* m_modeSingle = nullptr;
    QRadioButton* m_modeMulti = nullptr;
    QRadioButton* m_lineCurrent = nullptr;
    QRadioButton* m_lineFixed = nullptr;
    QSpinBox* m_singleLine = nullptr;
    QSpinBox* m_startLine = nullptr;
    QSpinBox* m_endLine = nullptr;
    QSpinBox* m_triggerDelay = nullptr;
    QTableWidget* m_rules = nullptr;
};

class FilterDialog : public QDialog
{
    Q_OBJECT
public:
    explicit FilterDialog(const FilterSettings& settings, QWidget* parent = nullptr);

    FilterSettings settings() const;

private slots:
    void onAccept();

private:
    FilterSettings m_settings;
    QCheckBox* m_enabled = nullptr;
    QCheckBox* m_onlyCurrent = nullptr;
    QTableWidget* m_rules = nullptr;
};

class TransmitDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TransmitDialog(const TransmitSettings& settings, QWidget* parent = nullptr);

    TransmitSettings settings() const;

private slots:
    void onAccept();

private:
    TransmitSettings m_settings;
    QCheckBox* m_enabled = nullptr;
    QComboBox* m_src = nullptr;
    QComboBox* m_dst = nullptr;
};

class AutoSaveDialog : public QDialog
{
    Q_OBJECT
public:
    explicit AutoSaveDialog(const AutoSaveSettings& settings, QWidget* parent = nullptr);

    AutoSaveSettings settings() const;

private slots:
    void onBrowse();
    void onAccept();

private:
    AutoSaveSettings m_settings;
    QCheckBox* m_enabled = nullptr;
    QCheckBox* m_clear = nullptr;
    QSpinBox* m_interval = nullptr;
    QLineEdit* m_directory = nullptr;
};

} // namespace scc
