#pragma once

#include <QByteArray>
#include <QList>
#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "core/PortConfig.h"
#include "core/SerialManager.h"
#include "ui/Dialogs.h"
#include "ui/LogView.h"
#include "ui/Theme.h"

class QAction;
class QActionGroup;
class QCloseEvent;
class QComboBox;
class QLabel;
class QMenu;
class QMenuBar;
class QSpinBox;
class QSplitter;
class QTimer;
class QToolButton;

namespace scc {

class LogView;
class AutomationServer;
class SendPane;
class TitleBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

signals:
    void automationSerialData(int comNo, const QByteArray& data, bool received);

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;

private slots:
    void onPortBoxChanged(int index);
    void onRefreshPorts();
    void onToggleOpen();
    void onDefaultParams();
    void onDataBurst(int comNo, const QByteArray& data);
    void onPortOpened(int comNo);
    void onPortClosed(int comNo);
    void onPortError(int comNo, const QString& message);
    void onSendCurrentLine();
    void onCycleTimeout();
    void onTriggerTimeout();
    void onAutoSaveTimeout();
    void onCursorInfo(int line, int column);
    void onChecksumTriggered(int mode);
    void onShowSendSettings();
    void onShowFilterSettings();
    void onShowTransmitSettings();
    void onShowAutoSave();
    void onOpenLog();
    void onSaveLog();
    void onSaveLogAs();
    void onPrintLog();
    void onPrintPreview();
    void onClearLog();
    void onFind();
    void onFindNext();
    void onOpenSendFile();
    void onSaveSendFile();
    void onToggleCycle(bool on);
    void onQuickSendModeChanged(int index);
    void onQuickSendIntervalChanged(int value);
    void onQuickSendIntervalCommitted();
    void onToggleTrigger(bool on);
    void onTogglePause(bool on);
    void onToggleAsciiRecv(bool on);
    void onToggleAsciiSend(bool on);
    void onToggleTopMost(bool on);
    void onToggleReadOnly(bool on);
    void onToggleWrap(bool on);
    void onToggleTime(bool on);
    void onTogglePortLabel(bool on);
    void onToggleDir(bool on);
    void onToggleSendDisplay(bool on);
    void onToggleToNext(bool on);
    void onToggleAddStx(bool on);
    void onToggleAddEtx(bool on);
    void onToggleAddEnter(bool on);
    void onToggleAddEcho(bool on);
    void onToggleToolBar(bool on);
    void onToggleStatusBar(bool on);
    void onToggleConfigBar(bool on);
    void onToggleSendPane(bool on);
    void onToggleAiControl(bool on);
    void onWindowLayout(int layout);
    void onShowAbout();
    void onShowUsage();
    void onValidationFailed(const QString& error, int positionInLine);
    void onUpdateLockIndicators();
    void onMinimize();
    void onMaximizeRestore();
    void onThemeAction(int mode);
    void onThemeChanged();
    void onLanguageAction(int index);
    void onEditUndo();
    void onEditCut();
    void onEditCopy();
    void onEditPaste();
    void onEditSelectAll();
    void onOpenRecent(int index);

private:
    friend class AutomationServer;

    void buildUi();
    void buildMenus();
    void buildActionRail();
    void buildConfigBar();
    void buildStatusBar();
    void connectSignals();
    void loadSettings();
    void saveSettings();
    void loadSendPaneDraft();
    void saveSendPaneDraft();
    void loadPortConfig(int comNo);
    void storePortConfig(int comNo);
    void applyFilterToLog();
    void updateUiState();
    void updateStatus();
    void refreshToolIcons();
    void applyUiMetrics();
    void updateConfigControlWidths();
    void setSendPaneCollapsed(bool collapsed);
    void captureSendPaneHeight();
    void retranslate();
    void syncSendQuickControls();
    bool resolveCycleLine(int* line);

    QHash<QAction*, QString> m_sourceText;
    QHash<QAction*, QString> m_sourceTip;
    QAction* m_langZhAction = nullptr;
    QAction* m_langEnAction = nullptr;
    int m_lastCursorLine = 1;
    int m_lastCursorColumn = 1;
    bool m_initialFocusDone = false;
    void refreshComboPorts();
    void refreshRecentMenu();
    void addToRecent(const QString& path);
    PortConfig currentPortConfigFromUi() const;
    bool sendLine(int comNo, int lineIndex);
    void checkTrigger(int comNo, const QByteArray& received);
    void forwardIfNeeded(int comNo, const QByteArray& data);
    void applyAutoSaveTimer();
    void showInfo(const QString& title, const QString& text);
    QString formatForCompare(const QByteArray& data) const;
    QString sendPaneLine(int lineIndex) const;
    void applyRoundedCorners();

    SerialManager m_serial;
    LogView* m_log = nullptr;
    SendPane* m_send = nullptr;

    TitleBar* m_titleBar = nullptr;
    QMenuBar* m_menuBar = nullptr;
    QWidget* m_actionRail = nullptr;
    QList<QToolButton*> m_railButtons;
    QWidget* m_configBar = nullptr;
    QWidget* m_logCard = nullptr;
    QWidget* m_logHeader = nullptr;
    QLabel* m_logMeta = nullptr;
    QLabel* m_legendSend = nullptr;
    QLabel* m_legendRecv = nullptr;
    QWidget* m_sendHeader = nullptr;
    QLabel* m_sendMetrics = nullptr;
    QComboBox* m_sendModeBox = nullptr;
    QSpinBox* m_sendIntervalBox = nullptr;
    QToolButton* m_sendAdvancedButton = nullptr;
    QToolButton* m_sendChecksumButton = nullptr;
    QMenu* m_sendChecksumMenu = nullptr;
    QWidget* m_sendWrap = nullptr;
    QSplitter* m_splitter = nullptr;
    QToolButton* m_paneCollapse = nullptr;
    QToolButton* m_paneClose = nullptr;
    bool m_sendCollapsed = false;
    int m_appliedUiScale = 0;

    QComboBox* m_portBox = nullptr;
    QComboBox* m_baudBox = nullptr;
    QComboBox* m_parityBox = nullptr;
    QComboBox* m_dataBox = nullptr;
    QComboBox* m_stopBox = nullptr;
    QComboBox* m_rtoBox = nullptr;

    QAction* m_openAction = nullptr;
    QAction* m_saveAction = nullptr;
    QAction* m_aiControlAction = nullptr;
    QAction* m_paneAction = nullptr;
    QAction* m_pauseAction = nullptr;
    QAction* m_clearAction = nullptr;
    QAction* m_filterAction = nullptr;
    QAction* m_sendLineAction = nullptr;
    QAction* m_cycleAction = nullptr;
    QAction* m_triggerAction = nullptr;
    QAction* m_asciiRecvAction = nullptr;
    QAction* m_asciiSendAction = nullptr;
    QAction* m_topMostAction = nullptr;
    QAction* m_readOnlyAction = nullptr;
    QAction* m_wrapAction = nullptr;
    QAction* m_timeAction = nullptr;
    QAction* m_portLabelAction = nullptr;
    QAction* m_dirAction = nullptr;
    QAction* m_sendDisplayAction = nullptr;
    QAction* m_toNextAction = nullptr;
    QAction* m_stxAction = nullptr;
    QAction* m_etxAction = nullptr;
    QAction* m_enterAction = nullptr;
    QAction* m_echoAction = nullptr;
    QAction* m_toolBarAction = nullptr;
    QAction* m_statusBarAction = nullptr;
    QAction* m_configBarAction = nullptr;
    QAction* m_defaultParamsAction = nullptr;

    QActionGroup* m_themeGroup = nullptr;
    QActionGroup* m_uiScaleGroup = nullptr;
    QAction* m_themeAuto = nullptr;
    QAction* m_themeLight = nullptr;
    QAction* m_themeDark = nullptr;

    QMenu* m_recentMenu = nullptr;
    QAction* m_recentActions[10] = {nullptr};

    QLabel* m_stateDot = nullptr;
    QLabel* m_stateChip = nullptr;  // 状态栏左格：就绪 / 已连接
    QLabel* m_capsChip = nullptr;
    QLabel* m_numChip = nullptr;
    QLabel* m_scrollChip = nullptr;
    QLabel* m_aiChip = nullptr;
    QTimer* m_lockTimer = nullptr;
    AutomationServer* m_automation = nullptr;

    LogOptions m_logOptions;
    bool m_asciiSend = false;
    bool m_toNext = false;
    bool m_addStx = false;
    bool m_addEtx = false;
    bool m_addEnter = false;
    bool m_addEcho = false;
    bool m_triggerEnabled = false;

    SendSettings m_sendSettings;
    FilterSettings m_filter;
    TransmitSettings m_transmit;
    AutoSaveSettings m_autoSave;

    QTimer* m_cycleTimer = nullptr;
    QTimer* m_triggerTimer = nullptr;
    QTimer* m_autoSaveTimer = nullptr;

    QString m_lastSavePath;
    QString m_initialDir;
    QString m_findText;
    QStringList m_recentFiles;

    int m_cycleLine = 0;
    int m_pendingTriggerRule = -1;
    int m_pendingTriggerPort = -1;
    QToolButton* m_refreshPortsButton = nullptr;
    int m_curCom = -1; // -1 = 未选择（没有检测到可用串口）
    int m_paneHeight = 150;
    qint64 m_rxBytes = 0;
    qint64 m_txBytes = 0;
};

} // namespace scc
