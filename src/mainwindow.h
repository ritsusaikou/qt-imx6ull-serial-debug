#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QByteArray>
#include <QStringList>
#include <QElapsedTimer>
#include <QColor>

#include "transport.h"

QT_BEGIN_NAMESPACE
class QLabel;
class QPushButton;
class QComboBox;
class QLineEdit;
class QSpinBox;
class QCheckBox;
class QStackedWidget;
class QPlainTextEdit;
class QTimer;
QT_END_NAMESPACE

class LogView;
class DevicePanel;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

    /* 供命令行参数 / 外部调用：直接建立连接 */
    void openNetworkSession(const QString &host, int port);
    void openSerialSession(const QString &portName, int baud);
    void setDevicePanelVisible(bool on);

    /* 板端所处阶段：决定串口能做什么、网络调试是否可用 */
    enum BoardStage { StageUnknown, StageUboot, StageKernel, StageLinux };

protected:
    bool eventFilter(QObject *obj, QEvent *ev);

private:
    void detectStage(const QString &text);
    void setBoardStage(BoardStage s);
    void probeBoardIp();
    void deployAgent();
    void sendDeployChunk();

private slots:
    void onModeSelected(int mode);
    void toggleConnection();
    void onOpened();
    void onClosed();
    void onData(const QByteArray &data);
    void onTransportError(const QString &msg);
    void onTransportInfo(const QString &msg);

    void sendData();
    void sendQuick(const QString &text);
    void onDeviceCommand(const QString &cmd);
    void onQuickNetConnect();
    void onQuickSshConnect();
    void onStartAgent();
    void onStartAgentDaemon();
    void showProtocolHelp();

    void clearLog();
    void saveLog();
    void refreshPorts();
    void onRepeatToggle(bool on);
    void onRepeatTimeout();
    void updateCounters();
    void updateUptime();
    void onHistoryClicked();

private:
    void buildUi();
    QWidget *buildHeader();
    QWidget *buildLeftPanel();
    QWidget *buildLogPanel();
    QWidget *buildSendPanel();
    void applySerialUi();
    void applyNetUi();
    void setConnectedUi(bool on);
    void appendLog(const QString &tag, const QColor &tagColor,
                   const QString &body, const QColor &bodyColor = QColor("#e2e8f0"));
    void appendNotice(const QString &text, const QString &color = "#94a3b8");
    void parseDeviceLines(const QByteArray &chunk);
    bool buildPayload(const QString &text, bool hex, bool crlf, QByteArray *out, QString *err);
    void pushHistory(const QString &text);
    QString tagPrefix(const QString &kind) const;
    void destroyTransport();

    /* 界面 */
    QPushButton *m_modeSerialBtn;
    QPushButton *m_modeNetBtn;
    QLabel      *m_pillLabel;
    QPushButton *m_panelToggleBtn;

    QStackedWidget *m_connStack;
    QComboBox *m_portBox;
    QComboBox *m_baudBox;
    QComboBox *m_dataBitsBox;
    QComboBox *m_parityBox;
    QComboBox *m_stopBitsBox;
    QComboBox *m_flowBox;
    QPushButton *m_refreshBtn;
    QPushButton *m_openBtn;
    QLabel      *m_openHint;

    QComboBox  *m_protoBox;
    QLineEdit  *m_localAddrEdit;
    QSpinBox   *m_localPortSpin;
    QLineEdit  *m_remoteAddrEdit;
    QSpinBox   *m_remotePortSpin;

    QLabel *m_rxBytesLabel;
    QLabel *m_txBytesLabel;
    QLabel *m_rxFramesLabel;
    QLabel *m_txFramesLabel;

    LogView *m_log;
    QCheckBox *m_hexViewChk;
    QCheckBox *m_ansiChk;
    QCheckBox *m_sshTermChk;
    QLabel *m_protoHint;
    QCheckBox *m_timeChk;
    QCheckBox *m_wrapChk;
    QCheckBox *m_autoScrollChk;
    QCheckBox *m_pauseChk;
    QLineEdit *m_filterEdit;

    QPlainTextEdit *m_sendEdit;
    QCheckBox *m_hexSendChk;
    QCheckBox *m_crlfChk;
    QCheckBox *m_repeatChk;
    QSpinBox  *m_repeatSpin;
    QPushButton *m_sendBtn;
    QPushButton *m_historyBtn;

    DevicePanel *m_device;

    QWidget *m_leftPanel;
    QLabel *m_stageLabel;
    QLabel *m_statusLeft;
    QLabel *m_statusRight;


    /* 状态 */
    Transport *m_transport;
    int m_mode;                 // 0=串口 1=网络
    SerialConfig m_serialCfg;
    NetConfig m_netCfg;
    QByteArray m_protoBuf;
    qint64 m_rxBytes;
    qint64 m_txBytes;
    int m_rxFrames;
    int m_txFrames;

    QTimer *m_repeatTimer;
    QTimer *m_uptimeTimer;
    QElapsedTimer m_elapsed;

    QStringList m_history;
    bool m_rxLineOpen;
    bool m_connected;
    bool m_rightVisible;
    bool m_narrow;

    BoardStage m_stage;
    QString m_stageBuf;
    bool m_expectIp;
    bool m_deploying;
    QByteArray m_deployData;
    QTimer *m_deployTimer;
    int m_agentBytes;
    bool m_agentAlive;
};

#endif // MAINWINDOW_H
