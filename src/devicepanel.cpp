#include "devicepanel.h"
#include "protocol.h"
#include "compat.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QListWidget>
#include <QFrame>
#include <QDateTime>

static QLabel *makeTileName(const QString &text)
{
    QLabel *l = new QLabel(text);
    l->setObjectName("tileName");
    return l;
}

DevicePanel::DevicePanel(QWidget *parent)
    : QFrame(parent), m_connected(false)
{
    setObjectName("card");
    setProperty("boardCommands", true);
    setMinimumWidth(268);
    setMaximumWidth(340);
    buildUi();
    updateEnabled();
}

void DevicePanel::buildUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    /* 标题 */
    QHBoxLayout *head = new QHBoxLayout;
    QLabel *title = new QLabel("开发板控制");
    title->setObjectName("cardTitle");
    m_stateDot = new QLabel;
    m_stateDot->setFixedSize(8, 8);
    m_stateDot->setStyleSheet("background:#cbd5e1;border-radius:4px;");
    m_stateText = new QLabel("未连接");
    m_stateText->setObjectName("muted");
    head->addWidget(title);
    head->addStretch(1);
    head->addWidget(m_stateDot);
    head->addWidget(m_stateText);
    root->addLayout(head);

    /* 快捷连接 */
    QFrame *netBox = new QFrame;
    netBox->setObjectName("subCard");
    QVBoxLayout *nb = new QVBoxLayout(netBox);
    nb->setContentsMargins(10, 8, 10, 9);
    nb->setSpacing(6);

    QLabel *netTitle = new QLabel("快捷网络连接");
    netTitle->setObjectName("subTitle");
    nb->addWidget(netTitle);

    QHBoxLayout *addrRow = new QHBoxLayout;
    addrRow->setSpacing(6);
    m_ipEdit = new QLineEdit("192.168.137.91");
    m_ipEdit->setPlaceholderText("开发板 IP");
    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(66);
    m_portSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_connectBtn = new QPushButton("连接");
    m_connectBtn->setObjectName("primarySmall");
    m_connectBtn->setFixedWidth(56);
    addrRow->addWidget(m_ipEdit, 1);
    addrRow->addWidget(m_portSpin);
    addrRow->addWidget(m_connectBtn);
    nb->addLayout(addrRow);

    m_sshBtn = new QPushButton("SSH 登录（22，需免密）");
    m_sshBtn->setObjectName("ghost");
    m_sshBtn->setToolTip("用本机 ssh 客户端连板子，目标地址支持 root@IP");
    nb->addWidget(m_sshBtn);

    QLabel *hint = new QLabel("板端运行 board_agent.py 后即可连接");
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    nb->addWidget(hint);

    m_agentBtn = new QPushButton("通过串口启动板端服务");
    m_agentBtn->setObjectName("ghost");
    m_agentBtn->setToolTip("向当前串口发送启动命令：\n" + QString(Proto::kAgentStart));
    nb->addWidget(m_agentBtn);

    QHBoxLayout *agentRow = new QHBoxLayout;
    agentRow->setSpacing(6);
    m_probeBtn = new QPushButton("探测 IP");
    m_probeBtn->setObjectName("ghost");
    m_probeBtn->setToolTip("串口执行 ip addr，读出板端地址并填入上方输入框");
    m_deployBtn = new QPushButton("部署代理");
    m_deployBtn->setObjectName("ghost");
    m_deployBtn->setToolTip("通过串口把 board_agent.py 传到板子，再启动 8888 端口");
    agentRow->addWidget(m_probeBtn);
    agentRow->addWidget(m_deployBtn);
    nb->addLayout(agentRow);

    m_bgAgentBtn = new QPushButton("后台启动代理（串口留给 shell）");
    m_bgAgentBtn->setObjectName("ghost");
    m_bgAgentBtn->setToolTip("后台运行 board_agent.py，串口继续当 shell，控制走 TCP 8888");
    nb->addWidget(m_bgAgentBtn);
    root->addWidget(netBox);

    connect(m_connectBtn, &QPushButton::clicked, this, &DevicePanel::connectRequested);
    connect(m_agentBtn, &QPushButton::clicked, this, &DevicePanel::startAgentRequested);
    connect(m_probeBtn, &QPushButton::clicked, this, &DevicePanel::probeIpRequested);
    connect(m_deployBtn, &QPushButton::clicked, this, &DevicePanel::deployAgentRequested);
    connect(m_bgAgentBtn, &QPushButton::clicked, this, &DevicePanel::startAgentDaemonRequested);
    connect(m_sshBtn, &QPushButton::clicked, this, &DevicePanel::sshConnectRequested);

    /* 状态卡片 */
    QGridLayout *grid = new QGridLayout;
    grid->setSpacing(8);

    struct TileRefs { QLabel **dot; QLabel **text; };
    const char *names[4] = {"LED (sys-led)", "蜂鸣器", "按键 KEY", "触摸屏"};
    QLabel **dots[4] = {&m_ledDot, &m_beepDot, &m_keyDot, 0};
    QLabel **texts[4] = {&m_ledText, &m_beepText, &m_keyText, &m_touchText};

    for (int i = 0; i < 4; ++i) {
        QFrame *tile = new QFrame;
        tile->setObjectName("tile");
        QVBoxLayout *tl = new QVBoxLayout(tile);
        tl->setContentsMargins(9, 7, 9, 7);
        tl->setSpacing(3);

        QLabel *name = makeTileName(QString::fromUtf8(names[i]));
        tl->addWidget(name);

        QHBoxLayout *val = new QHBoxLayout;
        val->setSpacing(6);
        if (dots[i]) {
            QLabel *dot = new QLabel;
            dot->setFixedSize(10, 10);
            dot->setStyleSheet("background:#cbd5e1;border-radius:5px;");
            *dots[i] = dot;
            val->addWidget(dot);
        }
        QLabel *txt = new QLabel(i == 3 ? "—" : "未知");
        txt->setObjectName("tileValue");
        *texts[i] = txt;
        val->addWidget(txt, 1);
        tl->addLayout(val);

        grid->addWidget(tile, i / 2, i % 2);
    }
    root->addLayout(grid);

    /* 控制按钮 */
    QGridLayout *btns = new QGridLayout;
    btns->setSpacing(6);

    struct BtnDef { const char *text; const char *cmd; const char *style; };
    const BtnDef defs[] = {
        {"LED 亮",   "LED ON",      "ghost"},
        {"LED 灭",   "LED OFF",     "ghost"},
        {"LED 翻转", "LED TOGGLE",  "ghost"},
        {"蜂鸣 200ms", "BEEP 200",  "ghost"},
        {"蜂鸣 常响",  "BEEP ON",   "ghost"},
        {"蜂鸣 关",    "BEEP OFF",  "ghost"},
        {"全部关闭",   "__ALL_OFF__", "soft"},
        {"查询状态",   "STATUS",    "soft"},
        {"读取按键",   "KEY?",      "soft"}
    };
    for (int i = 0; i < 9; ++i) {
        QPushButton *b = new QPushButton(QString::fromUtf8(defs[i].text));
        b->setObjectName(defs[i].style);
        b->setCursor(Qt::PointingHandCursor);
        b->setProperty("cmd", QString(defs[i].cmd));
        connect(b, &QPushButton::clicked, this, [this, b]() {
            const QString cmd = b->property("cmd").toString();
            if (cmd == "__ALL_OFF__") {
                sendCmd(Proto::kLedOff);
                sendCmd(Proto::kBeepOff);
            } else {
                sendCmd(cmd);
            }
        });
        btns->addWidget(b, i / 3, i % 3);
        b->setMinimumHeight(30);
        m_cmdBtns.append(b);
    }
    root->addLayout(btns);

    /* 事件 */
    QLabel *evTitle = new QLabel("板端事件");
    evTitle->setObjectName("subTitle");
    root->addWidget(evTitle);

    m_events = new QListWidget;
    m_events->setObjectName("eventList");
    m_events->setMaximumHeight(96);
    m_events->setFocusPolicy(Qt::NoFocus);
    root->addWidget(m_events);

    /* 帮助 */
    QPushButton *help = new QPushButton("查看控制协议说明");
    help->setObjectName("link");
    help->setCursor(Qt::PointingHandCursor);
    connect(help, &QPushButton::clicked, this, &DevicePanel::helpRequested);
    root->addWidget(help, 0, Qt::AlignLeft);

    root->addStretch(1);
}

void DevicePanel::setChannel(bool connected, const QString &text)
{
    m_connected = connected;
    m_stateText->setText(text);
    m_stateDot->setStyleSheet(connected ? "background:#16a34a;border-radius:4px;"
                                        : "background:#cbd5e1;border-radius:4px;");
    updateEnabled();
    if (!connected)
        resetState();
}

void DevicePanel::setSerialChannel(bool serial)
{
    m_agentBtn->setVisible(serial);
    m_probeBtn->setVisible(serial);
    m_deployBtn->setVisible(serial);
    m_bgAgentBtn->setVisible(serial);
    updateEnabled();
}

void DevicePanel::updateEnabled()
{
    const bool boardOk = m_connected && property("boardCommands").toBool();
    for (int i = 0; i < m_cmdBtns.size(); ++i)
        m_cmdBtns.at(i)->setEnabled(boardOk);
    m_connectBtn->setText(m_connected ? "已连接" : "连接");
    m_connectBtn->setEnabled(!m_connected);
    m_agentBtn->setEnabled(m_connected);
    m_probeBtn->setEnabled(m_connected);
    m_deployBtn->setEnabled(m_connected);
    m_bgAgentBtn->setEnabled(m_connected);
}

void DevicePanel::setBoardCommandsEnabled(bool on, const QString &reason)
{
    for (int i = 0; i < m_cmdBtns.size(); ++i) {
        m_cmdBtns.at(i)->setEnabled(on && m_connected);
        m_cmdBtns.at(i)->setToolTip(on ? QString() : reason);
    }
}

void DevicePanel::setBoardAddress(const QString &ip, int port)
{
    m_ipEdit->setText(ip);
    m_portSpin->setValue(port);
}

QString DevicePanel::boardAddress() const { return m_ipEdit->text().trimmed(); }
int DevicePanel::boardPort() const { return m_portSpin->value(); }

void DevicePanel::sendCmd(const QString &cmd)
{
    if (!m_connected) {
        addEvent("未连接，指令未发送", "#f59e0b");
        return;
    }
    emit commandRequested(cmd);
    addEvent(QString("TX  %1").arg(cmd), "#60a5fa");
}

void DevicePanel::setDot(QLabel *dot, bool on, const QString &onColor)
{
    dot->setStyleSheet(QString("background:%1;border-radius:5px;").arg(on ? onColor : "#cbd5e1"));
}

void DevicePanel::addEvent(const QString &text, const QString &color)
{
    QListWidgetItem *item = new QListWidgetItem(
                QString("[%1] %2").arg(QDateTime::currentDateTime().toString("HH:mm:ss"), text));
    item->setForeground(QColor(color));
    m_events->addItem(item);
    while (m_events->count() > 30)
        delete m_events->takeItem(0);
    m_events->scrollToBottom();
}

void DevicePanel::resetState()
{
    setDot(m_ledDot, false, "#22c55e");
    setDot(m_beepDot, false, "#f59e0b");
    setDot(m_keyDot, false, "#ef4444");
    m_ledText->setText("未知");
    m_beepText->setText("未知");
    m_keyText->setText("未知");
    m_touchText->setText("—");
}

bool DevicePanel::consumeLine(const QString &raw)
{
    const QString line = raw.trimmed();
    if (line.isEmpty())
        return false;

    if (line.startsWith("EVT ")) {
        const QString rest = line.mid(4);
        if (rest.startsWith("KEY")) {
            const QStringList parts = rest.split(' ', SKIP_EMPTY_PARTS);
            const bool down = parts.contains("DOWN");
            setDot(m_keyDot, down, "#ef4444");
            m_keyText->setText(down ? "按下" : "松开");
            addEvent(QString("按键 %1  %2").arg(down ? "按下" : "松开",
                                             parts.isEmpty() ? "" : parts.last()),
                     down ? "#f87171" : "#94a3b8");
        } else if (rest.startsWith("TOUCH")) {
            const QStringList parts = rest.split(' ', SKIP_EMPTY_PARTS);
            if (parts.size() >= 4)
                m_touchText->setText(QString("%1, %2").arg(parts.at(2)).arg(parts.at(3)));
            addEvent(rest, "#c084fc");
        } else {
            addEvent(rest, "#94a3b8");
        }
        return true;
    }

    if (line.startsWith("STATUS")) {
        const QStringList parts = line.split(' ', SKIP_EMPTY_PARTS);
        for (int i = 1; i < parts.size(); ++i) {
            const QString &kv = parts.at(i);
            const int eq = kv.indexOf('=');
            if (eq <= 0)
                continue;
            const QString key = kv.left(eq);
            const QString value = kv.mid(eq + 1);
            if (key == "LED") {
                const bool on = value != "0";
                setDot(m_ledDot, on, "#22c55e");
                m_ledText->setText(on ? "点亮" : "熄灭");
            } else if (key == "BEEP") {
                const bool on = value != "0";
                setDot(m_beepDot, on, "#f59e0b");
                m_beepText->setText(on ? "鸣响" : "静音");
            } else if (key == "KEY") {
                const bool pressed = value != "0";
                setDot(m_keyDot, pressed, "#ef4444");
                m_keyText->setText(pressed ? "按下" : "松开");
            } else if (key == "TOUCH") {
                m_touchText->setText(value);
            }
        }
        addEvent("状态已同步", "#4ade80");
        return true;
    }

    if (line.startsWith("OK ")) {
        const QString rest = line.mid(3);
        if (rest.startsWith("LED=")) {
            const bool on = rest.mid(4) != "0";
            setDot(m_ledDot, on, "#22c55e");
            m_ledText->setText(on ? "点亮" : "熄灭");
        } else if (rest.startsWith("BEEP=")) {
            const bool on = rest.mid(5) != "0";
            setDot(m_beepDot, on, "#f59e0b");
            m_beepText->setText(on ? "鸣响" : "静音");
        } else if (rest.startsWith("BLINK=")) {
            addEvent(QString("闪烁周期 %1 ms").arg(rest.mid(6)), "#4ade80");
        }
        addEvent(line, "#4ade80");
        return true;
    }

    if (line == "PONG") {
        addEvent("心跳正常 PONG", "#4ade80");
        return true;
    }
    if (line.startsWith("VER ")) {
        addEvent(line, "#38bdf8");
        return true;
    }
    if (line.startsWith("ERR")) {
        addEvent(line, "#f87171");
        return true;
    }
    if (line.startsWith("KEY=")) {
        m_keyText->setText(line.mid(4) == "0" ? "松开" : "按下");
        return true;
    }
    return false;
}
