#include "mainwindow.h"
#include "logview.h"
#include "devicepanel.h"
#include "theme.h"
#include "protocol.h"
#include "compat.h"

#include <QApplication>
#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QStackedWidget>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QButtonGroup>
#include <QMenu>
#include <QFileDialog>
#include <QMessageBox>
#include <QTimer>
#include <QDateTime>
#include <QStatusBar>
#include <QScreen>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QFile>
#include <QDir>
#include <QSerialPortInfo>
#include <QTextStream>
#include <QFile>
#include <QScrollBar>
#include <QKeyEvent>
#include <QTextCursor>
#include <QTextOption>
#include <QStyle>
#include <QAbstractSpinBox>
#include <QAction>

static QLabel *makeFieldLabel(const QString &text)
{
    QLabel *l = new QLabel(text);
    l->setObjectName("fieldLabel");
    return l;
}

static QString humanBytes(qint64 n)
{
    if (n < 1024)
        return QString("%1 B").arg(n);
    if (n < 1024 * 1024)
        return QString("%1 KB").arg(n / 1024.0, 0, 'f', 1);
    return QString("%1 MB").arg(n / 1048576.0, 0, 'f', 2);
}

/* ------------------------------------------------------------------ */

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_transport(0),
      m_mode(0),
      m_rxBytes(0),
      m_txBytes(0),
      m_rxFrames(0),
      m_txFrames(0),
      m_rxLineOpen(false),
      m_connected(false),
      m_rightVisible(true),
      m_narrow(false),
      m_stage(StageUnknown),
      m_expectIp(false),
      m_deploying(false),
      m_agentBytes(0),
      m_agentAlive(false)
{
    setWindowTitle("串口 / 网络调试终端  ·  i.MX6ULL");
    setWindowIcon(Theme::appIcon());
    setMinimumSize(960, 580);

    buildUi();

    m_elapsed.start();
    m_repeatTimer = new QTimer(this);
    connect(m_repeatTimer, &QTimer::timeout, this, &MainWindow::onRepeatTimeout);

    m_uptimeTimer = new QTimer(this);
    connect(m_uptimeTimer, &QTimer::timeout, this, &MainWindow::updateUptime);
    m_uptimeTimer->start(1000);

    m_deployTimer = new QTimer(this);
    m_deployTimer->setInterval(30);
    connect(m_deployTimer, &QTimer::timeout, this, &MainWindow::sendDeployChunk);

    refreshPorts();

    /* 依据屏幕可用区域决定初始窗口大小；小屏（开发板 1024x600）自动收起右侧面板 */
    QScreen *screen = QApplication::primaryScreen();
    if (screen) {
        const QSize avail = screen->availableGeometry().size();
        resize(qMin(1340, avail.width() - 30), qMin(840, avail.height() - 50));
    }
    const int physicalWidth = screen
            ? qRound(screen->geometry().width() * screen->devicePixelRatio())
            : width();
    if (physicalWidth < 1200) {
        m_narrow = true;
        m_device->hide();
        m_rightVisible = false;
        m_panelToggleBtn->setChecked(false);
    }

    appendNotice("欢迎使用串口 / 网络调试终端，默认处于串口调试模式。", "#7dd3fc");
    appendNotice("串口连接开发板调试口（COM9，115200），网络调试连接 192.168.137.91。", "#94a3b8");
    updateCounters();
}

MainWindow::~MainWindow()
{
}

/* ------------------------------- 界面 ------------------------------- */

void MainWindow::buildUi()
{
    QWidget *root = new QWidget;
    root->setObjectName("root");

    QVBoxLayout *outer = new QVBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(buildHeader());

    QHBoxLayout *body = new QHBoxLayout;
    body->setContentsMargins(12, 12, 12, 10);
    body->setSpacing(10);
    m_leftPanel = buildLeftPanel();
    body->addWidget(m_leftPanel);

    QVBoxLayout *center = new QVBoxLayout;
    center->setContentsMargins(0, 0, 0, 0);
    center->setSpacing(10);
    center->addWidget(buildLogPanel(), 1);
    center->addWidget(buildSendPanel());
    body->addLayout(center, 1);

    m_device = new DevicePanel;
    connect(m_device, &DevicePanel::commandRequested, this, &MainWindow::onDeviceCommand);
    connect(m_device, &DevicePanel::connectRequested, this, &MainWindow::onQuickNetConnect);
    connect(m_device, &DevicePanel::startAgentRequested, this, &MainWindow::onStartAgent);
    connect(m_device, &DevicePanel::startAgentDaemonRequested, this, &MainWindow::onStartAgentDaemon);
    connect(m_device, &DevicePanel::sshConnectRequested, this, &MainWindow::onQuickSshConnect);
    connect(m_device, &DevicePanel::probeIpRequested, this, &MainWindow::probeBoardIp);
    connect(m_device, &DevicePanel::deployAgentRequested, this, &MainWindow::deployAgent);
    connect(m_device, &DevicePanel::helpRequested, this, &MainWindow::showProtocolHelp);
    body->addWidget(m_device);

    outer->addLayout(body, 1);
    setCentralWidget(root);

    /* 状态栏 */
    m_statusLeft = new QLabel("就绪 · 串口未打开");
    m_statusLeft->setObjectName("statusText");
    m_statusRight = new QLabel("RX 0 B   TX 0 B   00:00:00");
    m_statusRight->setObjectName("statusText");
    statusBar()->addWidget(m_statusLeft, 1);
    statusBar()->addPermanentWidget(m_statusRight);
    QWidget *edgeSpacer = new QWidget;
    edgeSpacer->setFixedWidth(12);
    statusBar()->addPermanentWidget(edgeSpacer);
    statusBar()->setSizeGripEnabled(false);
}

QWidget *MainWindow::buildHeader()
{
    QFrame *header = new QFrame;
    header->setObjectName("header");
    header->setFixedHeight(60);

    QHBoxLayout *l = new QHBoxLayout(header);
    l->setContentsMargins(16, 0, 16, 0);
    l->setSpacing(12);

    QLabel *logo = new QLabel;
    logo->setFixedSize(32, 32);
    logo->setPixmap(Theme::appIcon().pixmap(32, 32));
    l->addWidget(logo);

    QVBoxLayout *titles = new QVBoxLayout;
    titles->setContentsMargins(0, 0, 0, 0);
    titles->setSpacing(0);
    QLabel *title = new QLabel("串口 / 网络调试终端");
    title->setObjectName("appTitle");
    QLabel *sub = new QLabel("i.MX6ULL 嵌入式调试工具 · 串口通信 / TCP / UDP / 板载外设控制");
    sub->setObjectName("appSub");
    titles->addWidget(title);
    titles->addWidget(sub);
    l->addLayout(titles);
    l->addStretch(1);

    QFrame *seg = new QFrame;
    seg->setObjectName("segmented");
    QHBoxLayout *segLayout = new QHBoxLayout(seg);
    segLayout->setContentsMargins(3, 3, 3, 3);
    segLayout->setSpacing(2);

    m_modeSerialBtn = new QPushButton("串口调试");
    m_modeNetBtn = new QPushButton("网络调试");
    QPushButton *modeBtns[2] = {m_modeSerialBtn, m_modeNetBtn};
    for (int i = 0; i < 2; ++i) {
        modeBtns[i]->setObjectName("segBtn");
        modeBtns[i]->setCheckable(true);
        modeBtns[i]->setCursor(Qt::PointingHandCursor);
        segLayout->addWidget(modeBtns[i]);
    }
    m_modeSerialBtn->setChecked(true);

    QButtonGroup *group = new QButtonGroup(this);
    group->setExclusive(true);
    group->addButton(m_modeSerialBtn, 0);
    group->addButton(m_modeNetBtn, 1);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    connect(group, &QButtonGroup::idClicked, this, &MainWindow::onModeSelected);
#else
    connect(group, QOverload<int>::of(&QButtonGroup::buttonClicked), this, &MainWindow::onModeSelected);
#endif

    l->addWidget(seg);

    m_stageLabel = new QLabel("阶段：未识别");
    m_stageLabel->setObjectName("pill");
    m_stageLabel->setToolTip("串口输出里识别到的板端阶段：\nU-Boot / 内核启动 / Linux，决定能做什么");
    l->addWidget(m_stageLabel);

    m_pillLabel = new QLabel("● 未连接");
    m_pillLabel->setObjectName("pill");
    l->addWidget(m_pillLabel);

    m_panelToggleBtn = new QPushButton("控制面板");
    m_panelToggleBtn->setObjectName("ghost");
    m_panelToggleBtn->setCheckable(true);
    m_panelToggleBtn->setChecked(true);
    m_panelToggleBtn->setCursor(Qt::PointingHandCursor);
    connect(m_panelToggleBtn, &QPushButton::toggled, this, [this](bool on) {
        m_rightVisible = on;
        /* 按物理像素判断窄屏：Qt 在 linuxfb 上可能给出非 1.0 的缩放因子 */
        QScreen *scr = QGuiApplication::primaryScreen();
        const int physW = scr ? qRound(scr->geometry().width() * scr->devicePixelRatio())
                              : width();
        if (physW < 1200 && m_leftPanel)
            m_leftPanel->setVisible(!on);
        if (m_device)
            m_device->setVisible(on);
    });
    l->addWidget(m_panelToggleBtn);

    return header;
}

QWidget *MainWindow::buildLeftPanel()
{
    QWidget *wrap = new QWidget;
    wrap->setFixedWidth(268);

    QVBoxLayout *v = new QVBoxLayout(wrap);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    /* ---- 连接参数 ---- */
    QFrame *cfg = new QFrame;
    cfg->setObjectName("card");
    QVBoxLayout *cl = new QVBoxLayout(cfg);
    cl->setContentsMargins(14, 12, 14, 13);
    cl->setSpacing(9);

    QLabel *cfgTitle = new QLabel("连接参数");
    cfgTitle->setObjectName("cardTitle");
    cl->addWidget(cfgTitle);

    m_connStack = new QStackedWidget;

    /* 串口页 */
    QWidget *serialPage = new QWidget;
    QGridLayout *sg = new QGridLayout(serialPage);
    sg->setContentsMargins(0, 0, 0, 0);
    sg->setHorizontalSpacing(8);
    sg->setVerticalSpacing(7);
    sg->setColumnStretch(1, 1);

    m_portBox = new QComboBox;
    m_portBox->setMinimumWidth(96);
    m_refreshBtn = new QPushButton("刷新");
    m_refreshBtn->setObjectName("ghost");
    m_refreshBtn->setFixedWidth(46);
    m_refreshBtn->setCursor(Qt::PointingHandCursor);
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    QHBoxLayout *portRow = new QHBoxLayout;
    portRow->setContentsMargins(0, 0, 0, 0);
    portRow->setSpacing(6);
    portRow->addWidget(m_portBox, 1);
    portRow->addWidget(m_refreshBtn);

    m_baudBox = new QComboBox;
    m_baudBox->setEditable(true);
    const int bauds[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600,
                         115200, 230400, 460800, 921600, 1500000};
    for (unsigned i = 0; i < sizeof(bauds) / sizeof(bauds[0]); ++i)
        m_baudBox->addItem(QString::number(bauds[i]));
    m_baudBox->setCurrentText("115200");

    m_dataBitsBox = new QComboBox;
    m_dataBitsBox->addItems(QStringList() << "5" << "6" << "7" << "8");
    m_dataBitsBox->setCurrentText("8");

    m_parityBox = new QComboBox;
    m_parityBox->addItems(QStringList() << "无" << "偶校验" << "奇校验");
    m_parityBox->setCurrentIndex(0);

    m_stopBitsBox = new QComboBox;
    m_stopBitsBox->addItems(QStringList() << "1" << "2");
    m_stopBitsBox->setCurrentIndex(0);

    m_flowBox = new QComboBox;
    m_flowBox->addItems(QStringList() << "无" << "硬件" << "软件");
    m_flowBox->setCurrentIndex(0);

    sg->addWidget(makeFieldLabel("串口"), 0, 0);
    sg->addLayout(portRow, 0, 1);
    sg->addWidget(makeFieldLabel("波特率"), 1, 0);
    sg->addWidget(m_baudBox, 1, 1);
    sg->addWidget(makeFieldLabel("数据位"), 2, 0);
    sg->addWidget(m_dataBitsBox, 2, 1);
    sg->addWidget(makeFieldLabel("校验位"), 3, 0);
    sg->addWidget(m_parityBox, 3, 1);
    sg->addWidget(makeFieldLabel("停止位"), 4, 0);
    sg->addWidget(m_stopBitsBox, 4, 1);
    sg->addWidget(makeFieldLabel("流控"), 5, 0);
    sg->addWidget(m_flowBox, 5, 1);

    /* 网络页 */
    QWidget *netPage = new QWidget;
    QGridLayout *ng = new QGridLayout(netPage);
    ng->setContentsMargins(0, 0, 0, 0);
    ng->setHorizontalSpacing(8);
    ng->setVerticalSpacing(7);
    ng->setColumnStretch(1, 1);

    m_protoBox = new QComboBox;
    m_protoBox->addItems(QStringList() << "TCP 连设备" << "TCP 等连入"
                                       << "UDP 无连接" << "SSH 命令");
    m_localAddrEdit = new QLineEdit("0.0.0.0");
    m_localPortSpin = new QSpinBox;
    m_localPortSpin->setRange(1, 65535);
    m_localPortSpin->setValue(8080);
    m_localPortSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_remoteAddrEdit = new QLineEdit("192.168.137.91");
    m_remotePortSpin = new QSpinBox;
    m_remotePortSpin->setRange(1, 65535);
    m_remotePortSpin->setValue(8888);
    m_remotePortSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);

    ng->addWidget(makeFieldLabel("协议"), 0, 0);
    ng->addWidget(m_protoBox, 0, 1);
    ng->addWidget(makeFieldLabel("本地地址"), 1, 0);
    ng->addWidget(m_localAddrEdit, 1, 1);
    ng->addWidget(makeFieldLabel("本地端口"), 2, 0);
    ng->addWidget(m_localPortSpin, 2, 1);
    ng->addWidget(makeFieldLabel("目标地址"), 3, 0);
    ng->addWidget(m_remoteAddrEdit, 3, 1);
    ng->addWidget(makeFieldLabel("目标端口"), 4, 0);
    ng->addWidget(m_remotePortSpin, 4, 1);

    m_sshTermChk = new QCheckBox("SSH 终端模式（保留提示符与回显）");
    m_sshTermChk->setChecked(true);
    m_sshTermChk->setToolTip("勾选：像终端一样一直敲命令，回车发送\n取消：每条命令独立输出，只显示结果");
    ng->addWidget(m_sshTermChk, 5, 0, 1, 2);

    m_protoHint = new QLabel;
    m_protoHint->setObjectName("hint");
    m_protoHint->setWordWrap(true);
    ng->addWidget(m_protoHint, 6, 0, 1, 2);

    m_protoHint->setText("主动连板子：填 192.168.137.91:8888，板端代理需在运行");

    m_connStack->addWidget(serialPage);
    m_connStack->addWidget(netPage);
    cl->addWidget(m_connStack);

    connect(m_protoBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (m_connected)
            return;
        if (idx == 3 && m_remotePortSpin->value() == 8888)
            m_remotePortSpin->setValue(22);
        else if (idx != 3 && m_remotePortSpin->value() == 22)
            m_remotePortSpin->setValue(8888);
        applyNetUi();
        if (m_protoHint) {
            static const char *tips[4] = {
                "主动连板子：填 192.168.137.91:8888，板端代理需在运行",
                "本机监听端口，等设备连进来；适合设备主动上报",
                "无连接：一个数据报一条指令，代理同样在 8888/UDP 监听",
                "走 22 端口，需免密；终端模式回车即发"
            };
            if (idx >= 0 && idx < 4)
                m_protoHint->setText(QString::fromUtf8(tips[idx]));
        }
        if (m_openHint)
            m_openHint->setText(idx == 3
                ? "SSH 走本机 ssh 客户端，目标地址可写 root@IP，需免密登录"
                : (m_mode == 0 ? "提示：开发板调试口默认 115200-8-N-1"
                               : "提示：TCP 客户端连 192.168.137.91:8888 即可控制开发板"));
    });

    m_openBtn = new QPushButton("打开串口");
    m_openBtn->setObjectName("primary");
    m_openBtn->setCursor(Qt::PointingHandCursor);
    m_openBtn->setMinimumHeight(34);
    connect(m_openBtn, &QPushButton::clicked, this, &MainWindow::toggleConnection);
    cl->addWidget(m_openBtn);

    m_openHint = new QLabel("提示：开发板调试口默认 115200-8-N-1");
    m_openHint->setObjectName("hint");
    m_openHint->setWordWrap(true);
    cl->addWidget(m_openHint);

    v->addWidget(cfg);

    /* ---- 统计 ---- */
    QFrame *stats = new QFrame;
    stats->setObjectName("card");
    QVBoxLayout *sl = new QVBoxLayout(stats);
    sl->setContentsMargins(14, 11, 14, 12);
    sl->setSpacing(7);

    QLabel *stTitle = new QLabel("通信统计");
    stTitle->setObjectName("cardTitle");
    sl->addWidget(stTitle);

    QGridLayout *grid = new QGridLayout;
    grid->setSpacing(8);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    const char *names[4] = {"接收字节", "发送字节", "接收帧数", "发送帧数"};
    QLabel **targets[4] = {&m_rxBytesLabel, &m_txBytesLabel, &m_rxFramesLabel, &m_txFramesLabel};
    for (int i = 0; i < 4; ++i) {
        QFrame *tile = new QFrame;
        tile->setObjectName("tile");
        QVBoxLayout *tl = new QVBoxLayout(tile);
        tl->setContentsMargins(9, 6, 9, 6);
        tl->setSpacing(1);
        QLabel *name = new QLabel(QString::fromUtf8(names[i]));
        name->setObjectName("tileName");
        QLabel *value = new QLabel("0");
        value->setObjectName("tileValue");
        *targets[i] = value;
        tl->addWidget(name);
        tl->addWidget(value);
        grid->addWidget(tile, i / 2, i % 2);
    }
    sl->addLayout(grid);
    v->addWidget(stats);
    v->addStretch(1);

    return wrap;
}

QWidget *MainWindow::buildLogPanel()
{
    QFrame *card = new QFrame;
    card->setObjectName("card");
    QVBoxLayout *v = new QVBoxLayout(card);
    v->setContentsMargins(12, 10, 12, 11);
    v->setSpacing(7);

    QHBoxLayout *row1 = new QHBoxLayout;
    row1->setSpacing(6);
    QLabel *title = new QLabel("数据日志");
    title->setObjectName("cardTitle");
    row1->addWidget(title);
    row1->addSpacing(6);
    QLabel *tip = new QLabel("RX 蓝色 / TX 绿色 / 事件 橙色");
    tip->setObjectName("muted");
    row1->addWidget(tip);
    row1->addStretch(1);

    m_pauseChk = new QCheckBox("暂停");
    m_pauseChk->setCursor(Qt::PointingHandCursor);
    QPushButton *clearBtn = new QPushButton("清空");
    clearBtn->setObjectName("ghost");
    clearBtn->setCursor(Qt::PointingHandCursor);
    QPushButton *saveBtn = new QPushButton("保存");
    saveBtn->setObjectName("ghost");
    saveBtn->setCursor(Qt::PointingHandCursor);
    row1->addWidget(m_pauseChk);
    row1->addWidget(clearBtn);
    row1->addWidget(saveBtn);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::clearLog);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveLog);

    v->addLayout(row1);

    QHBoxLayout *row2 = new QHBoxLayout;
    row2->setSpacing(10);
    m_hexViewChk = new QCheckBox("HEX 显示");
    m_ansiChk = new QCheckBox("ANSI 颜色");
    m_ansiChk->setChecked(true);
    m_ansiChk->setToolTip("解析终端颜色控制符；HEX 显示下不生效");
    m_ansiChk->setCursor(Qt::PointingHandCursor);
    m_timeChk = new QCheckBox("时间戳");
    m_wrapChk = new QCheckBox("自动换行");
    m_autoScrollChk = new QCheckBox("自动滚动");
    m_timeChk->setChecked(true);
    m_wrapChk->setChecked(true);
    m_autoScrollChk->setChecked(true);
    m_hexViewChk->setCursor(Qt::PointingHandCursor);
    m_timeChk->setCursor(Qt::PointingHandCursor);
    m_wrapChk->setCursor(Qt::PointingHandCursor);
    m_autoScrollChk->setCursor(Qt::PointingHandCursor);
    row2->addWidget(m_hexViewChk);
    row2->addWidget(m_ansiChk);
    row2->addWidget(m_timeChk);
    row2->addWidget(m_wrapChk);
    row2->addWidget(m_autoScrollChk);
    row2->addStretch(1);

    m_filterEdit = new QLineEdit;
    m_filterEdit->setPlaceholderText("关键字过滤");
    m_filterEdit->setFixedWidth(110);
    m_filterEdit->setClearButtonEnabled(true);
    row2->addWidget(m_filterEdit);
    v->addLayout(row2);

    m_log = new LogView;
    m_log->setMinimumHeight(120);
    v->addWidget(m_log, 1);

    connect(m_ansiChk, &QCheckBox::toggled, this, [this](bool) {
        if (m_log) m_log->resetAnsi();
    });
    connect(m_autoScrollChk, &QCheckBox::toggled, this, [this](bool on) {
        if (m_log) m_log->setAutoScroll(on);
    });
    connect(m_wrapChk, &QCheckBox::toggled, this, [this](bool on) {
        if (m_log) m_log->setWordWrapMode(on ? QTextOption::WrapAnywhere : QTextOption::NoWrap);
    });

    return card;
}

QWidget *MainWindow::buildSendPanel()
{
    QFrame *card = new QFrame;
    card->setObjectName("card");
    QVBoxLayout *v = new QVBoxLayout(card);
    v->setContentsMargins(12, 10, 12, 11);
    v->setSpacing(7);

    QHBoxLayout *row = new QHBoxLayout;
    row->setSpacing(8);
    QLabel *title = new QLabel("数据发送");
    title->setObjectName("cardTitle");
    row->addWidget(title);
    row->addStretch(1);

    m_hexSendChk = new QCheckBox("HEX 发送");
    m_crlfChk = new QCheckBox("加回车换行");
    m_crlfChk->setChecked(true);
    m_repeatChk = new QCheckBox("定时发送");
    m_repeatSpin = new QSpinBox;
    m_repeatSpin->setRange(10, 600000);
    m_repeatSpin->setValue(1000);
    m_repeatSpin->setFixedWidth(66);
    m_repeatSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);

    m_historyBtn = new QPushButton("历史");
    m_historyBtn->setObjectName("ghost");
    m_historyBtn->setCursor(Qt::PointingHandCursor);
    connect(m_historyBtn, &QPushButton::clicked, this, &MainWindow::onHistoryClicked);

    m_sendBtn = new QPushButton("发 送");
    m_sendBtn->setObjectName("primary");
    m_sendBtn->setMinimumWidth(76);
    m_sendBtn->setCursor(Qt::PointingHandCursor);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::sendData);

    row->addWidget(m_hexSendChk);
    row->addWidget(m_crlfChk);
    row->addWidget(m_repeatChk);
    row->addWidget(m_repeatSpin);
    row->addWidget(m_historyBtn);
    row->addWidget(m_sendBtn);
    v->addLayout(row);

    m_sendEdit = new QPlainTextEdit;
    m_sendEdit->setObjectName("sendEdit");
    m_sendEdit->setFixedHeight(62);
    m_sendEdit->setPlaceholderText("输入待发送内容，Ctrl+Enter 快捷发送；HEX 模式示例：AA 55 01 02");
    m_sendEdit->installEventFilter(this);
    v->addWidget(m_sendEdit);


    connect(m_repeatChk, &QCheckBox::toggled, this, &MainWindow::onRepeatToggle);

    return card;
}

/* ---------------------------- 模式切换 ---------------------------- */

void MainWindow::setDevicePanelVisible(bool on)
{
    if (m_panelToggleBtn)
        m_panelToggleBtn->setChecked(on);
}

void MainWindow::openNetworkSession(const QString &host, int port)
{
    if (m_connected)
        toggleConnection();
    m_protoBox->setCurrentIndex(0);
    m_remoteAddrEdit->setText(host);
    m_remotePortSpin->setValue(port);
    m_modeNetBtn->setChecked(true);
    onModeSelected(1);
    toggleConnection();
}

void MainWindow::openSerialSession(const QString &portName, int baud)
{
    if (m_connected)
        toggleConnection();

    int idx = m_portBox->findText(portName);
    if (idx < 0) {
        m_portBox->addItem(portName);
        idx = m_portBox->count() - 1;
    }
    m_portBox->setCurrentIndex(idx);
    m_baudBox->setCurrentText(QString::number(baud));
    m_modeSerialBtn->setChecked(true);
    onModeSelected(0);
    toggleConnection();
}

void MainWindow::onModeSelected(int mode)
{
    if (mode == m_mode)
        return;

    if (m_connected)
        toggleConnection();

    m_mode = mode;
    if (m_device)
        m_device->setSerialChannel(mode == 0);
    m_connStack->setCurrentIndex(mode);
    m_openBtn->setText(mode == 0 ? "打开串口" : "连接 / 监听");
    m_openHint->setText(mode == 0
                        ? "提示：开发板调试口默认 115200-8-N-1"
                        : "提示：TCP 客户端连 192.168.137.91:8888 即可控制开发板");
    m_statusLeft->setText(mode == 0 ? "就绪 · 串口未打开" : "就绪 · 网络未连接");
    applySerialUi();
    applyNetUi();
}

void MainWindow::applySerialUi()
{
    const bool serialMode = (m_mode == 0);
    m_portBox->setEnabled(serialMode && !m_connected);
    m_refreshBtn->setEnabled(serialMode && !m_connected);
    m_baudBox->setEnabled(serialMode && !m_connected);
    m_dataBitsBox->setEnabled(serialMode && !m_connected);
    m_parityBox->setEnabled(serialMode && !m_connected);
    m_stopBitsBox->setEnabled(serialMode && !m_connected);
    m_flowBox->setEnabled(serialMode && !m_connected);
}

void MainWindow::applyNetUi()
{
    const bool netMode = (m_mode == 1);
    const bool editable = netMode && !m_connected;
    m_protoBox->setEnabled(editable);
    const int proto = m_protoBox->currentIndex();
    m_localAddrEdit->setEnabled(editable && proto != 0 && proto != 3);
    m_localPortSpin->setEnabled(editable && proto != 0 && proto != 3);
    m_remoteAddrEdit->setEnabled(editable && proto != 1);
    m_remotePortSpin->setEnabled(editable && proto != 1);
    m_remoteAddrEdit->setPlaceholderText(proto == 3 ? "root@192.168.137.91" : "开发板 IP");
    if (m_sshTermChk) {
        m_sshTermChk->setEnabled(editable && proto == 3);
        m_sshTermChk->setVisible(proto == 3);
    }
}

/* ---------------------------- 连接管理 ---------------------------- */

void MainWindow::toggleConnection()
{
    if (m_transport && m_transport->isOpen()) {
        m_transport->close();
        return;
    }

    if (m_mode == 0) {
        m_serialCfg.portName = m_portBox->currentText().trimmed();
        m_serialCfg.baudRate = m_baudBox->currentText().toInt();
        m_serialCfg.dataBits = m_dataBitsBox->currentText().toInt();
        m_serialCfg.parity = m_parityBox->currentIndex();
        m_serialCfg.stopBits = m_stopBitsBox->currentText().toInt();
        m_serialCfg.flow = m_flowBox->currentIndex();

        if (m_serialCfg.portName.isEmpty()) {
            appendNotice("没有可用串口，请检查 USB 转串口连接后点击刷新。", "#f87171");
            return;
        }

        SerialTransport *t = new SerialTransport(m_serialCfg, this);
        connect(t, &Transport::opened, this, &MainWindow::onOpened);
        connect(t, &Transport::closed, this, &MainWindow::onClosed);
        connect(t, &Transport::dataReceived, this, &MainWindow::onData);
        connect(t, &Transport::errorText, this, &MainWindow::onTransportError);
        connect(t, &Transport::infoText, this, &MainWindow::onTransportInfo);
        m_transport = t;
        if (!t->open()) {
            m_transport = 0;
            t->deleteLater();
            setConnectedUi(false);
        }
    } else {
        m_netCfg.mode = m_protoBox->currentIndex();
        m_netCfg.localAddr = m_localAddrEdit->text().trimmed();
        m_netCfg.localPort = m_localPortSpin->value();
        m_netCfg.remoteAddr = m_remoteAddrEdit->text().trimmed();
        m_netCfg.remotePort = m_remotePortSpin->value();

        Transport *t = 0;
        if (m_netCfg.mode == 0)
            t = new TcpClientTransport(m_netCfg, this);
        else if (m_netCfg.mode == 3) {
            QString host = m_netCfg.remoteAddr;
            QString user = "root";
            const int at = host.indexOf('@');
            if (at > 0) {
                user = host.left(at);
                host = host.mid(at + 1);
            }
            m_netCfg.remoteAddr = host;
            t = new SshTransport(m_netCfg, user,
                                 m_sshTermChk ? m_sshTermChk->isChecked() : true, this);
        }
        else if (m_netCfg.mode == 1)
            t = new TcpServerTransport(m_netCfg, this);
        else
            t = new UdpTransport(m_netCfg, this);

        connect(t, &Transport::opened, this, &MainWindow::onOpened);
        connect(t, &Transport::closed, this, &MainWindow::onClosed);
        connect(t, &Transport::dataReceived, this, &MainWindow::onData);
        connect(t, &Transport::errorText, this, &MainWindow::onTransportError);
        connect(t, &Transport::infoText, this, &MainWindow::onTransportInfo);
        m_transport = t;
        if (!t->open()) {
            m_transport = 0;
            t->deleteLater();
            setConnectedUi(false);
        }
    }
}

void MainWindow::onOpened()
{
    setConnectedUi(true);
    const QString desc = m_transport ? m_transport->describe() : QString();
    appendNotice(QString("连接已建立：%1").arg(desc), "#4ade80");
    m_statusLeft->setText(QString("已连接 · %1").arg(desc));

    /* 连的是板端代理（默认 8888）时，说明它和 shell 的区别，并给出退出方式 */
    if (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 0
        && m_netCfg.remotePort == 8888) {
        m_statusLeft->setText(QString("已连接 · 板端代理 %1:%2")
                              .arg(m_netCfg.remoteAddr).arg(m_netCfg.remotePort));
        appendNotice("当前是板端代理：只认 LED/BEEP/STATUS 等指令；发 EXIT 会退出代理（串口回到 shell，本连接断开）", "#38bdf8");
    }

    /* SSH 终端：先发个空行，让远端把提示符打出来 */
    if (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 3
        && m_sshTermChk && m_sshTermChk->isChecked()) {
        QTimer::singleShot(300, this, [this]() {
            if (m_transport && m_transport->isOpen())
                m_transport->send("\n");
        });
    }

    /* 网络直连板端代理时，自动同步一次板载状态；SSH 是 shell，不能发设备指令 */
    if (m_mode == 1 && m_protoBox->currentIndex() != 3) {
        QTimer::singleShot(400, this, [this]() {
            if (m_transport && m_transport->isOpen())
                onDeviceCommand(QString::fromUtf8(Proto::kStatus));
        });
    }
}

void MainWindow::onClosed()
{
    appendNotice("连接已关闭", "#f59e0b");
    m_statusLeft->setText("未连接");
    if (m_repeatTimer)
        m_repeatTimer->stop();
    if (m_repeatChk)
        m_repeatChk->setChecked(false);
    destroyTransport();
}

void MainWindow::destroyTransport()
{
    if (!m_transport)
        return;
    m_transport->disconnect(this);
    m_transport->deleteLater();
    m_transport = 0;
    m_connected = false;
    setConnectedUi(false);
}

void MainWindow::setConnectedUi(bool on)
{
    m_connected = on;

    if (on) {
        m_openBtn->setText(m_mode == 0 ? "关闭串口" : "断开连接");
        m_pillLabel->setText("● 已连接");
        m_pillLabel->setObjectName("pillOn");
        m_openHint->setText(m_transport ? m_transport->describe() : QString());
        m_device->setChannel(true, m_transport ? m_transport->describe() : QString());
        m_device->setSerialChannel(m_mode == 0);
        if (m_mode == 1 && m_netCfg.mode == 0)
            m_device->setBoardAddress(m_netCfg.remoteAddr, m_netCfg.remotePort);
    } else {
        m_openBtn->setText(m_mode == 0 ? "打开串口" : "连接 / 监听");
        m_pillLabel->setText("● 未连接");
        m_pillLabel->setObjectName("pill");
        m_openHint->setText(m_mode == 0 ? "提示：开发板调试口默认 115200-8-N-1"
                                        : "提示：TCP 客户端连 192.168.137.91:8888 即可控制开发板");
        m_device->setChannel(false, "未连接");
        m_device->setSerialChannel(m_mode == 0);
        m_stageBuf.clear();
        setBoardStage(StageUnknown);
    }

    m_pillLabel->style()->unpolish(m_pillLabel);
    m_pillLabel->style()->polish(m_pillLabel);

    applySerialUi();
    applyNetUi();
}

/* ---------------------------- 数据收发 ---------------------------- */

/* ---------------------------- 板端阶段识别 ---------------------------- */

void MainWindow::setBoardStage(BoardStage s)
{
    if (m_stage == s)
        return;

    const BoardStage prev = m_stage;
    m_stage = s;

    QString text;
    QString color;
    switch (s) {
    case StageUboot:  text = "阶段：U-Boot";      color = "#fbbf24"; break;
    case StageKernel: text = "阶段：内核启动";    color = "#60a5fa"; break;
    case StageLinux:  text = "阶段：Linux 就绪";  color = "#4ade80"; break;
    default:          text = "阶段：未识别";      color = "#94a3b8"; break;
    }

    if (m_stageLabel) {
        m_stageLabel->setText(text);
        m_stageLabel->setStyleSheet(QString("color:%1;").arg(color));
    }
    if (m_device) {
        m_device->setProperty("boardCommands", s != StageUboot);
        m_device->setBoardCommandsEnabled(s != StageUboot,
            "U-Boot 下没有 LED/蜂鸣器服务，启动 Linux 后再用");
    }

    /* 阶段只作为顶栏提示，不干预串口收发；Linux 起来时给一次切网络的建议 */
    if (s == StageLinux && prev != StageLinux)
        appendNotice("检测到 Linux shell：可“探测 IP”后切到网络调试（SSH 或板端代理）", "#4ade80");
}

static QString stripAnsiForStage(const QString &in)
{
    /* 去掉 ESC[... 与 OSC 序列，避免颜色码把 root@ 拆开 */
    QString out = in;
    out.remove(QRegularExpression("\\x1b\\[[0-9;?]*[ -/]*[@-~]"));
    out.remove(QRegularExpression("\\x1b\\][^\\x07]*(\\x07|\\x1b\\\\)"));
    out.remove(QRegularExpression("\\x1b."));
    return out;
}

void MainWindow::detectStage(const QString &text)
{
    m_stageBuf += stripAnsiForStage(text);
    if (m_stageBuf.size() > 6000)
        m_stageBuf = m_stageBuf.right(3000);

    /* 取“最近出现”的那一类，板子重启时能把 Linux 判回 U-Boot */
    const int pLinux = qMax(qMax(m_stageBuf.lastIndexOf(QString("login:")),
                                 m_stageBuf.lastIndexOf(QString("Password:"))),
                            qMax(m_stageBuf.lastIndexOf(QString("root@")),
                                 m_stageBuf.lastIndexOf(QString("Welcome to "))));
    const int pUboot = qMax(qMax(m_stageBuf.lastIndexOf(QString("U-Boot 20")),
                                 m_stageBuf.lastIndexOf(QString("Hit any key to stop autoboot"))),
                            m_stageBuf.lastIndexOf(QString("\n=> ")));
    const int pKernel = qMax(qMax(m_stageBuf.lastIndexOf(QString("Starting kernel")),
                                  m_stageBuf.lastIndexOf(QString("Booting Linux"))),
                             m_stageBuf.lastIndexOf(QString("Linux version ")));

    if (pLinux < 0 && pUboot < 0 && pKernel < 0)
        return;

    if (pLinux >= pUboot && pLinux >= pKernel)
        setBoardStage(StageLinux);
    else if (pUboot >= pKernel)
        setBoardStage(StageUboot);
    else
        setBoardStage(StageKernel);
}

/* ---------------------------- 探测与部署 ---------------------------- */

void MainWindow::probeBoardIp()
{
    if (!m_transport || !m_transport->isOpen() || m_mode != 0) {
        appendNotice("请先连接串口再探测板端地址", "#fbbf24");
        return;
    }
    if (m_stage == StageUboot) {
        appendNotice("当前是 U-Boot 阶段，没有 ip 命令；可手工用 printenv ipaddr 查看", "#fbbf24");
        return;
    }

    const QByteArray cmd = "ip -4 addr show eth0 2>/dev/null || ifconfig eth0\n";
    m_expectIp = true;
    m_transport->send(cmd);
    m_txBytes += cmd.size();
    ++m_txFrames;
    updateCounters();
    appendLog(tagPrefix("TX·设备"), QColor("#22d3ee"), " ip addr（探测板端地址）");
}

void MainWindow::deployAgent()
{
    if (!m_transport || !m_transport->isOpen() || m_mode != 0) {
        appendNotice("部署需要串口连接", "#fbbf24");
        return;
    }
    if (m_stage != StageLinux) {
        appendNotice("未检测到 Linux shell，无法部署板端代理（U-Boot 下只能串口调试）", "#fbbf24");
        return;
    }
    if (m_deploying)
        return;

    QFile f(":/board/board_agent.py");
    if (!f.open(QIODevice::ReadOnly)) {
        appendNotice("内置代理文件缺失，无法部署", "#f87171");
        return;
    }
    const QByteArray py = f.readAll();
    f.close();

    const QByteArray b64 = py.toBase64();
    QByteArray script;
    script += "stty -echo 2>/dev/null\n";
    script += "cat > /root/board_agent.py.b64 <<'B64EOF'\n";
    for (int i = 0; i < b64.size(); i += 76)
        script += b64.mid(i, 76) + "\n";
    script += "B64EOF\n";
    script += "base64 -d /root/board_agent.py.b64 > /root/board_agent.py && "
              "chmod +x /root/board_agent.py && rm -f /root/board_agent.py.b64 && "
              "echo AGENT_OK $(wc -c < /root/board_agent.py)\n";
    script += "stty echo 2>/dev/null\n";

    m_deployData = script;
    m_deploying = true;
    m_agentBytes = 0;
    m_rxLineOpen = false;
    appendNotice(QString("开始部署板端代理（%1 KB，约 3 秒）...").arg(py.size() / 1024), "#38bdf8");
    sendDeployChunk();
    m_deployTimer->start();
}

void MainWindow::sendDeployChunk()
{
    if (m_deployData.isEmpty()) {
        m_deployTimer->stop();
        m_rxLineOpen = false;
        /* 再等 0.9 秒收尾，把回显和提示符一起丢掉，日志保持干净 */
        QTimer::singleShot(900, this, [this]() {
            m_deploying = false;
            m_rxLineOpen = false;
            if (m_agentBytes > 0)
                appendNotice(QString("代理部署完成（%1 字节），点“通过串口启动板端服务”开 8888 端口")
                             .arg(m_agentBytes), "#4ade80");
            else
                appendNotice("部署结束，但没收到 AGENT_OK，请检查板端是否有 base64 与写权限", "#fbbf24");
        });
        return;
    }
    if (!m_transport || !m_transport->isOpen()) {
        m_deployTimer->stop();
        m_deploying = false;
        m_deployData.clear();
        return;
    }

    const QByteArray chunk = m_deployData.left(256);
    m_deployData.remove(0, chunk.size());
    m_transport->send(chunk);
    m_txBytes += chunk.size();
    ++m_txFrames;
    updateCounters();
}

void MainWindow::onData(const QByteArray &data)
{
    if (data.isEmpty())
        return;

    m_rxBytes += data.size();
    ++m_rxFrames;
    parseDeviceLines(data);
    updateCounters();

    const QString incoming = QString::fromLocal8Bit(data);

    /* 串口输出里识别板端阶段（U-Boot / 内核 / Linux） */
    if (m_mode == 0)
        detectStage(incoming);

    if (m_mode == 0 && m_stage == StageLinux) {
        /* 同一包里谁最后出现：提示符 → shell；OK/STATUS/PONG → 代理 */
        const int pPrompt = qMax(incoming.lastIndexOf("root@"), incoming.lastIndexOf("~#"));
        const int pAgent = qMax(qMax(incoming.lastIndexOf("PONG"), incoming.lastIndexOf("OK LED=")),
                                qMax(incoming.lastIndexOf("STATUS LED="),
                                     incoming.lastIndexOf("ERR UNKNOWN_CMD")));
        if (pPrompt >= 0 && pPrompt > pAgent)
            m_agentAlive = false;
        else if (pAgent >= 0)
            m_agentAlive = true;
    }

    /* 等 ip addr 的结果，抓第一个 IPv4 地址 */
    if (m_expectIp) {
        QRegularExpression re("inet (?:addr:)?([0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+)");
        QRegularExpressionMatch mt = re.match(incoming);
        if (mt.hasMatch()) {
            m_expectIp = false;
            const QString ip = mt.captured(1);
            if (m_remoteAddrEdit)
                m_remoteAddrEdit->setText(ip);
            if (m_device)
                m_device->setBoardAddress(ip, m_netCfg.remotePort);
            appendNotice(QString("板端地址：%1，可切换到网络调试").arg(ip), "#4ade80");
        }
    }

    /* 部署期间板上会把 base64 回显回来，静默处理，只记录 ACK */
    if (m_deploying) {
        QRegularExpression ack("AGENT_OK ([0-9]+)");
        QRegularExpressionMatch am = ack.match(incoming);
        if (am.hasMatch())
            m_agentBytes = am.captured(1).toInt();
        return;
    }

    if (m_pauseChk->isChecked())
        return;

    const QString filter = m_filterEdit->text().trimmed();
    if (!filter.isEmpty()) {
        const QString probe = QString::fromLocal8Bit(data);
        if (probe.indexOf(filter, 0, Qt::CaseInsensitive) < 0)
            return;
    }

    if (m_hexViewChk->isChecked()) {
        appendLog(tagPrefix("RX"), QColor("#38bdf8"), " " + LogView::toHexText(data));
        m_rxLineOpen = false;
        return;
    }

    QString raw = QString::fromLocal8Bit(data);
    raw.replace("\r\n", "\n");
    raw.replace('\r', '\n');

    QString body = raw;
    if (body.endsWith("\n"))
        body.chop(1);                     /* 结尾换行不参与缩进，避免多出空白行 */
    body.replace("\n", "\n         ");

    if (body.isEmpty()) {
        m_rxLineOpen = false;
        return;
    }

    /* 串口数据可能被拆成多个包，未收到换行时接着上一行显示 */
    if (m_ansiChk->isChecked()) {
        /* 终端模式：解析 ESC 序列，按 ANSI 配色渲染，光标移动等控制符丢弃 */
        if (m_rxLineOpen)
            m_log->appendAnsiInline(body, QColor("#dbe6f5"));
        else
            m_log->appendAnsiBlock(tagPrefix("RX"), QColor("#38bdf8"), " " + body, QColor("#dbe6f5"));
    } else if (m_rxLineOpen) {
        m_log->appendInline(body, QColor("#dbe6f5"));
    } else {
        appendLog(tagPrefix("RX"), QColor("#38bdf8"), " " + body);
    }
    m_rxLineOpen = !raw.endsWith("\n");
}

void MainWindow::appendLog(const QString &tag, const QColor &tagColor,
                           const QString &body, const QColor &bodyColor)
{
    if (!m_log)
        return;
    m_log->appendBlock(tag, tagColor, body, bodyColor);
}

void MainWindow::appendNotice(const QString &text, const QString &color)
{
    appendLog(tagPrefix("··"), QColor("#64748b"), " " + text, QColor(color));
}

QString MainWindow::tagPrefix(const QString &kind) const
{
    QString prefix;
    if (m_timeChk && m_timeChk->isChecked())
        prefix = QDateTime::currentDateTime().toString("HH:mm:ss.zzz ");
    return prefix + kind;
}

void MainWindow::parseDeviceLines(const QByteArray &chunk)
{
    m_protoBuf.append(chunk);
    if (m_protoBuf.size() > 8192)
        m_protoBuf = m_protoBuf.right(4096);

    int idx = -1;
    while ((idx = m_protoBuf.indexOf('\n')) >= 0) {
        QByteArray line = m_protoBuf.left(idx);
        m_protoBuf.remove(0, idx + 1);
        line.replace('\r', "");
        const QString text = QString::fromUtf8(line).trimmed();
        if (!text.isEmpty() && m_device)
            m_device->consumeLine(text);
    }
}

bool MainWindow::buildPayload(const QString &text, bool hex, bool crlf,
                              QByteArray *out, QString *err)
{
    QByteArray payload;
    if (hex) {
        QString clean;
        for (int i = 0; i < text.size(); ++i) {
            const QChar c = text.at(i);
            if (c.isSpace() || c == ',' || c == ';')
                continue;
            clean.append(c);
        }
        if (clean.startsWith("0x", Qt::CaseInsensitive))
            clean = clean.mid(2);
        if (clean.isEmpty()) {
            *err = "HEX 内容为空";
            return false;
        }
        if (clean.size() % 2 != 0) {
            *err = "HEX 长度必须为偶数";
            return false;
        }
        for (int i = 0; i < clean.size(); i += 2) {
            bool ok = false;
            const int v = clean.mid(i, 2).toInt(&ok, 16);
            if (!ok) {
                *err = QString("非法 HEX 字符：%1").arg(clean.mid(i, 2));
                return false;
            }
            payload.append(static_cast<char>(v));
        }
    } else {
        payload = text.toUtf8();
    }

    if (crlf)
        payload.append("\r\n");

    *out = payload;
    return true;
}

void MainWindow::sendData()
{
    if (!m_transport || !m_transport->isOpen()) {
        appendNotice("发送失败：请先打开串口或建立网络连接。", "#f87171");
        return;
    }

    const QString text = m_sendEdit->toPlainText();
    const bool termMode = (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 3
                           && m_sshTermChk && m_sshTermChk->isChecked());
    if (text.trimmed().isEmpty() && !termMode)
        return;

    QByteArray payload;
    QString err;
    if (termMode) {
        payload = text.toUtf8() + "\n";
    } else if (!buildPayload(text, m_hexSendChk->isChecked(), m_crlfChk->isChecked(), &payload, &err)) {
        appendNotice("发送失败：" + err, "#f87171");
        return;
    }

    const qint64 written = m_transport->send(payload);
    if (written < 0) {
        appendNotice("发送失败：通道未就绪。", "#f87171");
        return;
    }

    m_txBytes += payload.size();
    ++m_txFrames;
    updateCounters();
    pushHistory(text);

    /* SSH 模式下 transport 已经打印 “SSH $ 命令”，这里不再重复 TX */
    const bool sshMode = (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 3);
    if (!sshMode) {
        const QString body = m_hexViewChk->isChecked()
                ? LogView::toHexText(payload)
                : QString::fromLocal8Bit(payload).replace("\r\n", "\\r\\n");
        appendLog(tagPrefix("TX"), QColor("#4ade80"), " " + body);
    }
}

void MainWindow::sendQuick(const QString &text)
{
    if (!m_transport || !m_transport->isOpen()) {
        appendNotice("请先连接后再发送快捷指令。", "#f87171");
        return;
    }
    QByteArray payload = text.toUtf8() + "\r\n";
    m_transport->send(payload);
    m_txBytes += payload.size();
    ++m_txFrames;
    updateCounters();
    appendLog(tagPrefix("TX"), QColor("#4ade80"), " " + text);
}

/* Linux shell 下的设备指令：按正点原子文档，LED 先切 none 触发再写 brightness；
   蜂鸣器为有源，直接写 brightness。 */
static QString shellEquivalent(const QString &cmd)
{
    const QString led = "/sys/class/leds/sys-led";
    if (cmd == "LED ON")
        return QString("echo none > %1/trigger; echo 1 > %1/brightness; echo OK").arg(led);
    if (cmd == "LED OFF")
        return QString("echo none > %1/trigger; echo 0 > %1/brightness; echo OK").arg(led);
    if (cmd == "LED TOGGLE")
        return QString("echo none > %1/trigger; v=$(cat %1/brightness); echo $((1-v)) > %1/brightness; echo OK").arg(led);
    if (cmd == "STATUS")
        return QString("echo STATUS LED=$(cat %1/brightness) BEEP=$(cat /sys/class/leds/beep/brightness)").arg(led);
    if (cmd == "BEEP ON")
        return "echo 1 > /sys/class/leds/beep/brightness; echo OK";
    if (cmd == "BEEP OFF")
        return "echo 0 > /sys/class/leds/beep/brightness; echo OK";
    if (cmd.startsWith("BEEP "))
        return QString("echo 1 > /sys/class/leds/beep/brightness; sleep 0.2 2>/dev/null || sleep 1; "
                       "echo 0 > /sys/class/leds/beep/brightness; echo OK");
    return QString();
}

void MainWindow::onDeviceCommand(const QString &cmd)
{
    if (!m_transport || !m_transport->isOpen()) {
        appendNotice("开发板指令发送失败：未连接。", "#f87171");
        return;
    }

    /* 去重：同一指令 150 ms 内只发一次，避免双击让 LED TOGGLE 连发 */
    static QString lastCmd;
    static qint64 lastMs = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (cmd == lastCmd && now - lastMs < 150)
        return;
    lastCmd = cmd;
    lastMs = now;

    if (m_mode == 0 && m_stage == StageUboot) {
        appendNotice("U-Boot 没有 LED/蜂鸣器服务：这些按钮只在 Linux 下有效；"
                     "U-Boot 里可先用 help / printenv / mmc list 等命令", "#fbbf24");
        return;
    }

    const bool sshMode = (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 3);
    const bool serialShell = (m_mode == 0 && m_stage != StageUboot && !m_agentAlive);
    const bool shellMode = sshMode || serialShell;
    QString wire = cmd;
    if (shellMode) {
        wire = shellEquivalent(cmd);
        if (wire.isEmpty()) {
            appendNotice("SSH 模式下这条指令没有等价命令；请直接用 shell，或切到板端代理", "#fbbf24");
            return;
        }
    }

    QByteArray payload = wire.toUtf8() + "\r\n";
    m_transport->send(payload);
    m_txBytes += payload.size();
    ++m_txFrames;
    updateCounters();
    appendLog(tagPrefix(sshMode ? "TX·SSH" : (serialShell ? "TX·SHELL" : "TX·设备")),
              QColor("#22d3ee"), " " + wire);
}

void MainWindow::onQuickSshConnect()
{
    if (m_connected)
        toggleConnection();

    QString ip = m_device->boardAddress();
    if (ip.isEmpty())
        ip = m_remoteAddrEdit->text().trimmed();
    m_remoteAddrEdit->setText(ip);
    m_remotePortSpin->setValue(22);
    m_protoBox->setCurrentIndex(3);
    m_modeNetBtn->setChecked(true);
    onModeSelected(1);
    toggleConnection();
}

void MainWindow::onQuickNetConnect()
{
    if (m_connected)
        toggleConnection();

    m_remoteAddrEdit->setText(m_device->boardAddress());
    m_remotePortSpin->setValue(m_device->boardPort());
    m_protoBox->setCurrentIndex(0);
    m_modeNetBtn->setChecked(true);
    onModeSelected(1);
    toggleConnection();
}

void MainWindow::onStartAgent()
{
    if (!m_connected || m_mode != 0) {
        appendNotice("请先在串口模式下连接开发板调试口。", "#f87171");
        return;
    }
    const QString cmd = QString::fromUtf8(Proto::kAgentStart);
    QByteArray payload = cmd.toUtf8() + "\r\n";
    m_transport->send(payload);
    m_txBytes += payload.size();
    ++m_txFrames;
    updateCounters();
    appendLog(tagPrefix("TX·设备"), QColor("#22d3ee"), " " + cmd);
    appendNotice("已向调试串口发送板端服务启动命令，等待 READY 提示。", "#facc15");
}

void MainWindow::onStartAgentDaemon()
{
    if (!m_connected || m_mode != 0) {
        appendNotice("请先在串口模式下连接开发板调试口。", "#f87171");
        return;
    }
    const QString cmd = "python3 /root/board_agent.py --tcp 8888 --daemon --quiet >/dev/null 2>&1 &";
    QByteArray payload = cmd.toUtf8() + "\r\n";
    m_transport->send(payload);
    m_txBytes += payload.size();
    ++m_txFrames;
    updateCounters();
    appendLog(tagPrefix("TX·设备"), QColor("#22d3ee"), " " + cmd);
    appendNotice("代理已后台启动，串口保持 shell；切到网络调试连 8888 即可控制外设", "#4ade80");
}

/* ------------------------------ 辅助 ------------------------------ */

void MainWindow::onTransportError(const QString &msg)
{
    appendNotice(msg, "#f87171");
    m_statusLeft->setText("通信错误：" + msg);

    const bool refused = msg.contains("refused", Qt::CaseInsensitive)
            || msg.contains("拒绝") || msg.contains("Connection reset");
    if (refused && m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 0
        && m_netCfg.remotePort == 8888) {
        appendNotice("板端代理没有在跑：可在右侧点“后台启动代理”，或先串口部署代理后再连 8888", "#fbbf24");
    }
}

void MainWindow::onTransportInfo(const QString &msg)
{
    appendNotice(msg, "#7dd3fc");
}

void MainWindow::refreshPorts()
{
    const QString current = m_portBox->currentText();
    m_portBox->clear();

    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (int i = 0; i < ports.size(); ++i) {
        const QSerialPortInfo &info = ports.at(i);
        m_portBox->addItem(info.portName(), info.portName());
    }

    if (m_portBox->count() == 0)
        return;

    int idx = m_portBox->findText(current);
    if (idx < 0)
        idx = m_portBox->findText("COM9");
    if (idx < 0)
        idx = 0;
    m_portBox->setCurrentIndex(idx);
}

void MainWindow::clearLog()
{
    if (m_log)
        m_log->clear();
    m_protoBuf.clear();
    m_rxLineOpen = false;
    if (m_log)
        m_log->resetAnsi();
}

void MainWindow::saveLog()
{
    if (!m_log)
        return;
    const QString defaultName = QString("serial_log_%1.txt")
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    const QString path = QFileDialog::getSaveFileName(
                this, "保存日志", defaultName, "文本文件 (*.txt);;所有文件 (*.*)");
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        appendNotice("日志保存失败：" + file.errorString(), "#f87171");
        return;
    }
    QTextStream ts(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    ts.setCodec("UTF-8");
#endif
    ts << m_log->toPlainText();
    file.close();
    appendNotice("日志已保存到 " + path, "#4ade80");
}

void MainWindow::onRepeatToggle(bool on)
{
    if (on) {
        if (!m_transport || !m_transport->isOpen()) {
            appendNotice("定时发送需要先建立连接。", "#f87171");
            m_repeatChk->setChecked(false);
            return;
        }
        m_repeatTimer->start(m_repeatSpin->value());
        appendNotice(QString("定时发送已开启，周期 %1 ms").arg(m_repeatSpin->value()), "#facc15");
    } else {
        if (m_repeatTimer)
            m_repeatTimer->stop();
    }
}

void MainWindow::onRepeatTimeout()
{
    if (m_transport && m_transport->isOpen())
        sendData();
}

void MainWindow::updateCounters()
{
    if (m_rxBytesLabel) {
        m_rxBytesLabel->setText(humanBytes(m_rxBytes));
        m_txBytesLabel->setText(humanBytes(m_txBytes));
        m_rxFramesLabel->setText(QString::number(m_rxFrames));
        m_txFramesLabel->setText(QString::number(m_txFrames));
    }
}

void MainWindow::updateUptime()
{
    if (!m_statusRight)
        return;
    const qint64 secs = m_elapsed.elapsed() / 1000;
    const QString uptime = QString("%1:%2:%3")
            .arg(secs / 3600, 2, 10, QChar('0'))
            .arg((secs % 3600) / 60, 2, 10, QChar('0'))
            .arg(secs % 60, 2, 10, QChar('0'));
    m_statusRight->setText(QString("RX %1   TX %2   %3")
                           .arg(humanBytes(m_rxBytes), humanBytes(m_txBytes), uptime));
}

void MainWindow::pushHistory(const QString &text)
{
    if (text.trimmed().isEmpty())
        return;
    m_history.removeAll(text);
    m_history.prepend(text);
    while (m_history.size() > 20)
        m_history.removeLast();
}

void MainWindow::onHistoryClicked()
{
    if (m_history.isEmpty()) {
        appendNotice("暂无发送历史。", "#94a3b8");
        return;
    }

    QMenu menu(this);
    for (int i = 0; i < m_history.size(); ++i) {
        QString preview = m_history.at(i);
        preview.replace("\n", " ");
        if (preview.size() > 42)
            preview = preview.left(42) + "…";
        QAction *act = menu.addAction(preview);
        act->setData(m_history.at(i));
    }
    QAction *chosen = menu.exec(m_historyBtn->mapToGlobal(
                                    QPoint(0, -menu.sizeHint().height())));
    if (chosen)
        m_sendEdit->setPlainText(chosen->data().toString());
}

bool MainWindow::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == m_sendEdit && ev->type() == QEvent::KeyPress) {
        QKeyEvent *ke = static_cast<QKeyEvent *>(ev);
        const bool enter = (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter);

        /* SSH 终端模式：回车直接发送，输入框清空，像终端一样连续敲 */
        const bool termMode = (m_mode == 1 && m_protoBox && m_protoBox->currentIndex() == 3
                               && m_sshTermChk && m_sshTermChk->isChecked());
        if (termMode && enter && !(ke->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
            sendData();
            m_sendEdit->clear();
            return true;
        }
        if ((ke->modifiers() & Qt::ControlModifier) && enter) {
            sendData();
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::showProtocolHelp()
{
    const QString html = QString::fromUtf8(
        "<h3>开发板控制协议</h3>"
        "<p>ASCII 文本命令，每条以 CRLF 结尾，由板端 <code>board_agent.py</code> 解析。</p>"
        "<table cellspacing='0' cellpadding='5' border='1' style='border-collapse:collapse'>"
        "<tr><th>指令</th><th>说明</th><th>返回</th></tr>"
        "<tr><td>PING</td><td>心跳检测</td><td>PONG</td></tr>"
        "<tr><td>VER</td><td>查询板端版本</td><td>VER BoardAgent 1.0</td></tr>"
        "<tr><td>STATUS</td><td>查询 LED / 蜂鸣器 / 按键 / 触摸</td><td>STATUS LED=1 BEEP=0 KEY=0 TOUCH=512,300</td></tr>"
        "<tr><td>LED ON | OFF | TOGGLE</td><td>控制 sys-led</td><td>OK LED=1</td></tr>"
        "<tr><td>LED BLINK 400</td><td>按周期闪烁</td><td>OK BLINK=400</td></tr>"
        "<tr><td>BEEP ON | OFF</td><td>蜂鸣器常响 / 关闭</td><td>OK BEEP=1</td></tr>"
        "<tr><td>BEEP 200</td><td>鸣响 200 ms</td><td>OK BEEP=200</td></tr>"
        "<tr><td>KEY?</td><td>读取按键状态</td><td>KEY=0</td></tr>"
        "<tr><td>ECHO 文本</td><td>回显测试</td><td>ECHO 文本</td></tr>"
        "</table>"
        "<p>板端主动上报：<code>EVT KEY DOWN 28</code>、<code>EVT TOUCH DOWN x y</code>、"
        "<code>EVT TOUCH MOVE x y</code>、<code>EVT TOUCH UP x y</code>。</p>"
        "<p>启动方式：串口终端执行 <code>python3 /root/board_agent.py --stdio --tcp 8888</code>，"
        "或后台运行 <code>python3 /root/board_agent.py --tcp 8888 --daemon</code>。</p>");

    QMessageBox box(this);
    box.setWindowTitle("控制协议说明");
    box.setTextFormat(Qt::RichText);
    box.setText(html);
    box.setStandardButtons(QMessageBox::Ok);
    box.exec();
}
