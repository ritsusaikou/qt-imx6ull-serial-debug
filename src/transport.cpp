#include "transport.h"

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTcpSocket>
#include <QTcpServer>
#include <QUdpSocket>
#include <QHostAddress>
#include <QNetworkDatagram>
#include <QNetworkProxy>
#include <QProcess>
#include <QProcessEnvironment>
#include <QThread>
#include <QElapsedTimer>
#include <QTimer>
#include <QStandardPaths>

static QHostAddress toHost(const QString &text)
{
    if (text.trimmed().isEmpty() || text.trimmed() == "0.0.0.0")
        return QHostAddress::AnyIPv4;
    return QHostAddress(text.trimmed());
}

/* ------------------------------- 串口 ------------------------------- */

SerialTransport::SerialTransport(const SerialConfig &cfg, QObject *parent)
    : Transport(parent), m_port(new QSerialPort(this)), m_cfg(cfg)
{
    connect(m_port, &QSerialPort::readyRead, this, [this]() {
        const QByteArray data = m_port->readAll();
        if (!data.isEmpty())
            emit dataReceived(data);
    });

    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::NoError)
            return;
        emit errorText(m_port->errorString());
        if (e == QSerialPort::ResourceError)
            close();
    });
}

bool SerialTransport::open()
{
    if (m_port->isOpen())
        return true;

    m_port->setPortName(m_cfg.portName);
    m_port->setBaudRate(m_cfg.baudRate);
    m_port->setDataBits(static_cast<QSerialPort::DataBits>(m_cfg.dataBits));
    m_port->setParity(m_cfg.parity == 1 ? QSerialPort::EvenParity
                                        : (m_cfg.parity == 2 ? QSerialPort::OddParity
                                                             : QSerialPort::NoParity));
    m_port->setStopBits(m_cfg.stopBits == 2 ? QSerialPort::TwoStop : QSerialPort::OneStop);
    m_port->setFlowControl(m_cfg.flow == 1 ? QSerialPort::HardwareControl
                                           : (m_cfg.flow == 2 ? QSerialPort::SoftwareControl
                                                              : QSerialPort::NoFlowControl));

    if (!m_port->open(QIODevice::ReadWrite)) {
        emit errorText(QString("串口 %1 打开失败：%2").arg(m_cfg.portName, m_port->errorString()));
        return false;
    }
    emit opened();
    return true;
}

void SerialTransport::close()
{
    if (m_port->isOpen()) {
        m_port->close();
        emit closed();
    }
}

bool SerialTransport::isOpen() const
{
    return m_port->isOpen();
}

QString SerialTransport::describe() const
{
    return QString("串口 %1 · %2 · %3%4%5")
            .arg(m_cfg.portName)
            .arg(m_cfg.baudRate)
            .arg(m_cfg.dataBits)
            .arg(m_cfg.parity == 0 ? "N" : (m_cfg.parity == 1 ? "E" : "O"))
            .arg(m_cfg.stopBits);
}

qint64 SerialTransport::send(const QByteArray &data)
{
    if (!m_port->isOpen())
        return -1;
    return m_port->write(data);
}

/* ----------------------------- TCP 客户端 ----------------------------- */

TcpClientTransport::TcpClientTransport(const NetConfig &cfg, QObject *parent)
    : Transport(parent), m_socket(new QTcpSocket(this)), m_cfg(cfg)
{
    m_socket->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    connect(m_socket, &QTcpSocket::readyRead, this, [this]() {
        const QByteArray data = m_socket->readAll();
        if (!data.isEmpty())
            emit dataReceived(data);
    });
    connect(m_socket, &QTcpSocket::connected, this, [this]() {
        emit infoText(QString("已连接 %1:%2").arg(m_cfg.remoteAddr).arg(m_cfg.remotePort));
        emit opened();
    });
    connect(m_socket, &QTcpSocket::disconnected, this, [this]() {
        emit infoText("连接已断开");
        emit closed();
    });
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorText(m_socket->errorString());
    });
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error), this,
            [this](QAbstractSocket::SocketError) { emit errorText(m_socket->errorString()); });
#endif
}

bool TcpClientTransport::open()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
    m_socket->connectToHost(m_cfg.remoteAddr, static_cast<quint16>(m_cfg.remotePort));
    return m_socket->waitForConnected(3000);
}

void TcpClientTransport::close()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
        emit closed();
    }
}

bool TcpClientTransport::isOpen() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

QString TcpClientTransport::describe() const
{
    return QString("TCP客户端 → %1:%2").arg(m_cfg.remoteAddr).arg(m_cfg.remotePort);
}

qint64 TcpClientTransport::send(const QByteArray &data)
{
    if (!isOpen())
        return -1;
    return m_socket->write(data);
}

/* ----------------------------- TCP 服务端 ----------------------------- */

TcpServerTransport::TcpServerTransport(const NetConfig &cfg, QObject *parent)
    : Transport(parent), m_server(new QTcpServer(this)), m_cfg(cfg)
{
    connect(m_server, &QTcpServer::newConnection, this, &TcpServerTransport::onNewConnection);
}

void TcpServerTransport::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *sock = m_server->nextPendingConnection();
        m_clients.append(sock);
        emit infoText(QString("客户端接入：%1:%2")
                      .arg(sock->peerAddress().toString())
                      .arg(sock->peerPort()));

        connect(sock, &QTcpSocket::readyRead, this, [this, sock]() {
            const QByteArray data = sock->readAll();
            if (!data.isEmpty())
                emit dataReceived(data);
        });
        connect(sock, &QTcpSocket::disconnected, this, [this, sock]() {
            m_clients.removeAll(sock);
            emit infoText(QString("客户端断开：%1:%2")
                          .arg(sock->peerAddress().toString())
                          .arg(sock->peerPort()));
            sock->deleteLater();
        });
    }
}

bool TcpServerTransport::open()
{
    if (!m_server->listen(toHost(m_cfg.localAddr), static_cast<quint16>(m_cfg.localPort))) {
        emit errorText(QString("监听失败：%1").arg(m_server->errorString()));
        return false;
    }
    emit infoText(QString("正在监听 %1:%2").arg(m_cfg.localAddr).arg(m_cfg.localPort));
    emit opened();
    return true;
}

void TcpServerTransport::close()
{
    for (int i = 0; i < m_clients.size(); ++i)
        m_clients.at(i)->abort();
    m_clients.clear();
    if (m_server->isListening()) {
        m_server->close();
        emit closed();
    }
}

bool TcpServerTransport::isOpen() const
{
    return m_server->isListening();
}

QString TcpServerTransport::describe() const
{
    return QString("TCP服务端 %1:%2（%3 个客户端）")
            .arg(m_cfg.localAddr).arg(m_cfg.localPort).arg(m_clients.size());
}

qint64 TcpServerTransport::send(const QByteArray &data)
{
    qint64 total = 0;
    for (int i = 0; i < m_clients.size(); ++i)
        total += m_clients.at(i)->write(data);
    return total;
}

/* -------------------------------- UDP -------------------------------- */

UdpTransport::UdpTransport(const NetConfig &cfg, QObject *parent)
    : Transport(parent), m_socket(new QUdpSocket(this)), m_cfg(cfg)
{
    m_socket->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    connect(m_socket, &QUdpSocket::readyRead, this, [this]() {
        while (m_socket->hasPendingDatagrams()) {
            QNetworkDatagram dg = m_socket->receiveDatagram();
            if (!dg.data().isEmpty())
                emit dataReceived(dg.data());
        }
    });
}

bool UdpTransport::open()
{
    if (!m_socket->bind(toHost(m_cfg.localAddr), static_cast<quint16>(m_cfg.localPort),
                        QUdpSocket::ShareAddress)) {
        emit errorText(QString("UDP 绑定失败：%1").arg(m_socket->errorString()));
        return false;
    }
    emit infoText(QString("UDP 已绑定 %1:%2").arg(m_cfg.localAddr).arg(m_cfg.localPort));
    emit opened();
    return true;
}

void UdpTransport::close()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->close();
        emit closed();
    }
}

bool UdpTransport::isOpen() const
{
    return m_socket->state() == QAbstractSocket::BoundState;
}

QString UdpTransport::describe() const
{
    return QString("UDP %1:%2 → %3:%4")
            .arg(m_cfg.localAddr).arg(m_cfg.localPort)
            .arg(m_cfg.remoteAddr).arg(m_cfg.remotePort);
}

qint64 UdpTransport::send(const QByteArray &data)
{
    if (!isOpen())
        return -1;
    return m_socket->writeDatagram(data, QHostAddress(m_cfg.remoteAddr),
                                   static_cast<quint16>(m_cfg.remotePort));
}

/* ------------------------------- SSH ------------------------------- */

/* 去掉 CSI / OSC 等控制序列 */
static QString sshStripAnsi(const QString &in)
{
    QString out;
    out.reserve(in.size());
    int i = 0;
    while (i < in.size()) {
        const QChar c = in.at(i);
        if (c != QChar(0x1b)) {
            out += c;
            ++i;
            continue;
        }
        if (i + 1 >= in.size())
            break;
        const QChar kind = in.at(i + 1);
        if (kind == '[') {
            int j = i + 2;
            while (j < in.size()) {
                const ushort u = in.at(j).unicode();
                if (u >= 0x40 && u <= 0x7e)
                    break;
                ++j;
            }
            i = (j < in.size()) ? j + 1 : in.size();
        } else if (kind == ']') {
            int j = i + 2;
            while (j < in.size() && in.at(j) != QChar(0x07))
                ++j;
            i = (j < in.size()) ? j + 1 : in.size();
        } else {
            i += 2;
        }
    }
    return out;
}

SshTransport::SshTransport(const NetConfig &cfg, const QString &user, bool terminal, QObject *parent)
    : Transport(parent), m_cfg(cfg), m_user(user), m_proc(0), m_cmdTimer(0),
      m_ready(false), m_busy(false), m_terminal(terminal)
{
    m_ssh = QStandardPaths::findExecutable("ssh");

    m_cmdTimer = new QTimer(this);
    m_cmdTimer->setSingleShot(true);
    m_cmdTimer->setInterval(20000);
    connect(m_cmdTimer, &QTimer::timeout, this, [this]() {
        if (!m_busy)
            return;
        emit infoText("命令超时（20 s），已截断本次输出");
        finishCommand(-1, m_buf);
    });
}

bool SshTransport::open()
{
    if (m_ssh.isEmpty()) {
        emit errorText("未找到 ssh 命令：请先安装 OpenSSH 客户端，或改用板端代理");
        return false;
    }

    QStringList common;
    common << "-o" << "BatchMode=yes"
           << "-o" << "StrictHostKeyChecking=accept-new"
           << "-o" << "HostKeyAlgorithms=+ssh-rsa"
           << "-o" << "PubkeyAcceptedKeyTypes=+ssh-rsa"
           << "-o" << "LogLevel=ERROR"
           << "-o" << "ConnectTimeout=6"
           << "-p" << QString::number(m_cfg.remotePort)
           << (m_user.isEmpty() ? m_cfg.remoteAddr : m_user + "@" + m_cfg.remoteAddr);

    /* 先用一次性命令验证权限，错误信息更直观 */
    {
        QStringList probeArgs = common;
        probeArgs << "echo SNT_OK";
        QProcess probe;
        probe.start(m_ssh, probeArgs);
        if (!probe.waitForStarted(3000)) {
            emit errorText("ssh 启动失败");
            return false;
        }
        if (!probe.waitForFinished(9000)) {
            probe.kill();
            emit errorText("SSH 连接超时");
            return false;
        }
        const QString out = QString::fromLocal8Bit(probe.readAllStandardOutput());
        const QString err = QString::fromLocal8Bit(probe.readAllStandardError()).trimmed();
        if (probe.exitCode() != 0 || !out.contains("SNT_OK")) {
            emit errorText(QString("SSH 连接失败：%1").arg(err.isEmpty() ? out.trimmed() : err));
            return false;
        }
    }

    /* 常驻会话：分配 PTY，只登录一次 */
    m_proc = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("TERM", "dumb");
    m_proc->setProcessEnvironment(env);

    m_proc->start(m_ssh, QStringList() << "-tt" << common);
    if (!m_proc->waitForStarted(5000)) {
        emit errorText("常驻会话启动失败");
        delete m_proc;
        m_proc = 0;
        return false;
    }

    /* 等首个提示符，确认 shell 已就绪 */
    QByteArray seen;
    QElapsedTimer wait;
    wait.start();
    while (wait.elapsed() < 9000 && m_proc->state() == QProcess::Running) {
        m_proc->waitForReadyRead(250);
        seen += m_proc->readAllStandardOutput();
        if (seen.contains('#') || seen.contains('$'))
            break;
    }
    if (seen.isEmpty()) {
        emit errorText("SSH 会话没有响应（可能被拒绝或网络不通）");
        m_proc->kill();
        m_proc->deleteLater();
        m_proc = 0;
        return false;
    }

    if (!m_terminal) {
        /* 命令模式：关回显、清提示符，输出只剩结果 */
        m_proc->write("stty -echo 2>/dev/null; PS1=''; PS2=''\n");
        m_proc->waitForBytesWritten(300);
        QThread::msleep(250);
        m_proc->readAllStandardOutput();
    } else {
        m_buf.clear();
        m_proc->readAllStandardOutput();
    }

    connect(m_proc, &QProcess::readyReadStandardOutput, this, &SshTransport::onOutput);
    connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) {
        if (m_ready) {
            m_ready = false;
            emit infoText("SSH 会话已结束");
            emit closed();
        }
    });

    m_ready = true;
    emit opened();
    emit infoText(m_terminal
        ? "SSH 终端已就绪：直接敲命令、回车发送；cd/别名在会话内保持"
        : "SSH 命令会话已就绪：cd、环境变量在会话内保持");
    return true;
}

void SshTransport::close()
{
    if (m_cmdTimer)
        m_cmdTimer->stop();
    if (m_proc) {
        m_proc->write("exit\n");
        m_proc->waitForFinished(600);
        if (m_proc->state() != QProcess::NotRunning)
            m_proc->kill();
        m_proc->deleteLater();
        m_proc = 0;
    }
    m_queue.clear();
    m_buf.clear();
    m_busy = false;
    m_pending.clear();
    if (m_ready) {
        m_ready = false;
        emit closed();
    }
}

bool SshTransport::isOpen() const
{
    return m_ready;
}

QString SshTransport::describe() const
{
    return QString("SSH %1@%2:%3").arg(m_user, m_cfg.remoteAddr).arg(m_cfg.remotePort);
}

qint64 SshTransport::send(const QByteArray &data)
{
    if (!m_ready)
        return -1;

    if (m_terminal) {
        QByteArray line = data;
        while (line.endsWith('\n') || line.endsWith('\r'))
            line.chop(1);
        if (m_proc && m_proc->state() == QProcess::Running) {
            m_proc->write(line + "\n");
            return data.size();
        }
        return -1;
    }

    QString text = QString::fromLocal8Bit(data);
    text.replace("\r\n", "\n");
    const QStringList lines = text.split('\n');
    for (int i = 0; i < lines.size(); ++i) {
        const QString cmd = lines.at(i).trimmed();
        if (!cmd.isEmpty())
            m_queue.append(cmd);
    }
    if (!m_busy && !m_queue.isEmpty())
        runNext(m_queue.takeFirst());
    return data.size();
}

void SshTransport::runNext(const QString &cmd)
{
    if (!m_proc || m_proc->state() != QProcess::Running) {
        emit errorText("SSH 会话不可用");
        return;
    }

    m_pending = cmd;
    m_buf.clear();
    m_busy = true;
    m_cmdTimer->start();

    /* 结束标记带上退出码，用来切分每条命令的输出 */
    m_proc->write(cmd.toUtf8() + "; echo __SNT_DONE__$?\n");
    emit infoText(QString("SSH $ %1").arg(cmd));
}

void SshTransport::onOutput()
{
    if (m_terminal) {
        const QByteArray raw = m_proc->readAllStandardOutput();
        if (!raw.isEmpty())
            emit dataReceived(raw);
        return;
    }

    m_buf += m_proc->readAllStandardOutput();

    const int idx = m_buf.indexOf("__SNT_DONE__");
    if (idx < 0)
        return;
    const int eol = m_buf.indexOf('\n', idx);
    if (eol < 0)
        return;

    const QByteArray codeText = m_buf.mid(idx + 12, eol - idx - 12).trimmed();
    const int code = codeText.toInt();
    const QByteArray body = m_buf.left(idx);
    m_buf.remove(0, eol + 1);

    finishCommand(code, body);
}

QString SshTransport::cleanOutput(const QString &in) const
{
    QString text = sshStripAnsi(in);
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');

    QStringList lines = text.split('\n');
    /* 万一 echo 没关掉，第一行就是命令本身 */
    while (!lines.isEmpty() && lines.first().trimmed() == m_pending.trimmed())
        lines.removeFirst();
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();

    return lines.join("\n");
}

void SshTransport::finishCommand(int code, const QByteArray &body)
{
    m_cmdTimer->stop();

    const QString out = cleanOutput(QString::fromLocal8Bit(body));
    if (!out.isEmpty())
        emit dataReceived((out + "\n").toUtf8());

    if (code == 127)
        emit infoText("退出码 127：命令不存在（非交互 shell 不加载别名）");
    else if (code > 0)
        emit infoText(QString("退出码 %1").arg(code));
    else if (code < 0)
        emit infoText("命令未正常结束");

    m_busy = false;
    m_pending.clear();
    if (!m_queue.isEmpty())
        runNext(m_queue.takeFirst());
}
