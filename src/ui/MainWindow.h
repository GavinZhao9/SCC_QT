#pragma once

#include <QByteArray>
#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "core/PortConfig.h"
#include "core/SerialManager.h"
#include "ui/Dialogs.h"
#include "ui/LogView.h"

class QAction;
class QCloseEvent;
class QComboBox;
class QLabel;
class QMenu;
class QMenuBar;
class QTimer;
class QToolButton;

namespace scc {

class LogView;
class SendPane;
class TitleBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;

private slots:
    void onPortBoxChanged(int index);
    void onToggleOpen();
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
    void onClearLog();
    void onToggleCycle(bool on);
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
    void onToggleConfigBar(bool on);
    void onToggleSendPane(bool on);
    void onWindowLayout(int layout);
    void onShowAbout();
    void onShowUsage();
    void onValidationFailed(const QString& error, int positionInLine);
    void onUpdateLockIndicators();
    void onMinimize();
    void onMaximizeRestore();
    void onToggleMaximizeState();
    void onEditUndo();
    void onEditCut();
    void onEditCopy();
    void onEditPaste();
    void onEditSelectAll();
    void onOpenRecent(int index);
    void onUpdateRecentMenu();

private:
    void buildUi();
    void buildMenus();
    void buildConfigBar();
    void buildStatusBar();
    void connectSignals();
    void loadSettings();
    void saveSettings();
    void loadPortConfig(int comNo);
    void storePortConfig(int comNo);
    void applyFilterToLog();
    void updateUiState();
    void updateStatus();
    void updateTitleStatus();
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
    QWidget* m_configBar = nullptr;
    QWidget* m_sendHeader = nullptr;
    QLabel* m_sendMetrics = nullptr;
    QComboBox* m_portBox = nullptr;
    QComboBox* m_baudBox = nullptr;
    QComboBox* m_parityBox = nullptr;
    QComboBox* m_dataBox = nullptr;
    QComboBox* m_stopBox = nullptr;
    QComboBox* m_rtoBox = nullptr;
    QComboBox* m_flowBox = nullptr;

    QToolButton* m_openButton = nullptr;
    QToolButton* m_sendButton = nullptr;
    QToolButton* m_chipSend = nullptr;
    QToolButton* m_chipTime = nullptr;
    QToolButton* m_chipPause = nullptr;

    QAction* m_openAction = nullptr;
    QAction* m_cycleAction = nullptr;
    QAction* m_triggerAction = nullptr;
    QAction* m_pauseAction = nullptr;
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
    QAction* m_configBarAction = nullptr;
    QAction* m_sendPaneAction = nullptr;

    QMenu* m_recentMenu = nullptr;
    QAction* m_recentActions[4] = {nullptr, nullptr, nullptr, nullptr};

    QLabel* m_stateChip = nullptr;
    QLabel* m_countChip = nullptr;
    QLabel* m_posChip = nullptr;
    QLabel* m_capsChip = nullptr;
    QLabel* m_numChip = nullptr;
    QLabel* m_scrollChip = nullptr;
    QTimer* m_lockTimer = nullptr;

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
    QStringList m_recentFiles;

    int m_cycleLine = 0;
    int m_pendingTriggerRule = -1;
    int m_pendingTriggerPort = -1;
    int m_curCom = 0;
    qint64 m_rxBytes = 0;
    qint64 m_txBytes = 0;
};

} // namespace scc
