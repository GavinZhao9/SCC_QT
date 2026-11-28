#pragma once

#include <QByteArray>
#include <QMainWindow>
#include <QString>

#include "core/PortConfig.h"
#include "core/SerialManager.h"
#include "ui/Dialogs.h"
#include "ui/LogView.h"

class QAction;
class QComboBox;
class QLabel;
class QTimer;

namespace scc {

class LogView;
class SendPane;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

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
    void onWindowLayout(int layout);
    void onShowAbout();
    void onValidationFailed(const QString& error, int positionInLine);

private:
    void buildUi();
    void buildMenus();
    void buildToolBar();
    void buildStatusBar();
    void connectSignals();
    void loadSettings();
    void saveSettings();
    void loadPortConfig(int comNo);
    void storePortConfig(int comNo);
    void applyFilterToLog();
    void updateUiState();
    void updateStatus();
    void refreshComboPorts();
    PortConfig currentPortConfigFromUi() const;
    bool sendLine(int comNo, int lineIndex);
    bool parseLineAt(int lineIndex, QByteArray* bytes, QString* error) const;
    void checkTrigger(int comNo, const QByteArray& received);
    void forwardIfNeeded(int comNo, const QByteArray& data);
    void applyAutoSaveTimer();
    void showInfo(const QString& title, const QString& text);
    QString formatForCompare(const QByteArray& data) const;
    QString sendPaneLine(int lineIndex) const;

    SerialManager m_serial;
    LogView* m_log = nullptr;
    SendPane* m_send = nullptr;

    QComboBox* m_portBox = nullptr;
    QComboBox* m_baudBox = nullptr;
    QComboBox* m_parityBox = nullptr;
    QComboBox* m_dataBox = nullptr;
    QComboBox* m_stopBox = nullptr;
    QComboBox* m_rtoBox = nullptr;
    QComboBox* m_flowBox = nullptr;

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

    QLabel* m_statusPort = nullptr;
    QLabel* m_statusCursor = nullptr;
    QLabel* m_statusCounters = nullptr;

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

    int m_cycleLine = 0;
    int m_pendingTriggerRule = -1;
    int m_pendingTriggerPort = -1;
    int m_curCom = 0;
    qint64 m_rxBytes = 0;
    qint64 m_txBytes = 0;
};

} // namespace scc
