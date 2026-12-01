#ifndef DEVICEPANEL_H
#define DEVICEPANEL_H

#include <QFrame>
#include <QString>

QT_BEGIN_NAMESPACE
class QLabel;
class QLineEdit;
class QSpinBox;
class QPushButton;
class QListWidget;
QT_END_NAMESPACE

/* 开发板控制面板：快捷连接、LED/蜂鸣器控制、按键与触摸事件显示 */
class DevicePanel : public QFrame
{
    Q_OBJECT
public:
    explicit DevicePanel(QWidget *parent = 0);

    void setChannel(bool connected, const QString &text);
    void setSerialChannel(bool serial);
    void setBoardCommandsEnabled(bool on, const QString &reason = QString());
    void setBoardAddress(const QString &ip, int port);
    QString boardAddress() const;
    int boardPort() const;

    /* 解析板端返回的一行文本，命中协议则返回 true */
    bool consumeLine(const QString &line);
    void resetState();

signals:
    void commandRequested(const QString &cmd);
    void connectRequested();
    void startAgentRequested();
    void probeIpRequested();
    void deployAgentRequested();
    void startAgentDaemonRequested();
    void sshConnectRequested();
    void helpRequested();

private:
    void buildUi();
    void sendCmd(const QString &cmd);
    void addEvent(const QString &text, const QString &color);
    void setDot(QLabel *dot, bool on, const QString &onColor);
    void updateEnabled();

    QLabel      *m_stateDot;
    QLabel      *m_stateText;
    QLineEdit   *m_ipEdit;
    QSpinBox    *m_portSpin;
    QPushButton *m_connectBtn;
    QPushButton *m_agentBtn;
    QPushButton *m_probeBtn;
    QPushButton *m_deployBtn;
    QPushButton *m_bgAgentBtn;
    QPushButton *m_sshBtn;
    QList<QPushButton *> m_cmdBtns;

    QLabel *m_ledDot;
    QLabel *m_ledText;
    QLabel *m_beepDot;
    QLabel *m_beepText;
    QLabel *m_keyDot;
    QLabel *m_keyText;
    QLabel *m_touchText;

    QListWidget *m_events;
    bool m_connected;
};

#endif // DEVICEPANEL_H
