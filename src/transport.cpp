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

SshTransport::SshTransport(const NetConfig &cfg, const QString &user, QObject *parent)
    : Transport(parent), m_cfg(cfg), m_user(user), m_proc(0), m_ready(false), m_busy(false)
{
    m_ssh = QStandardPaths::findExecutable("ssh");
}

bool SshTransport::open()
{
    if (m_ssh.isEmpty()) {
        emit errorText("未找到 ssh 命令：请先安装 OpenSSH 客户端，或改用板端代理");
        return false;
    }

    QStringList args;
    args << "-o" << "BatchMode=yes"
         << "-o" << "StrictHostKeyChecking=accept-new"
         << "-o" << "HostKeyAlgorithms=+ssh-rsa"
         << "-o" << "PubkeyAcceptedKeyTypes=+ssh-rsa"
         << "-o" << "LogLevel=ERROR"
         << "-o" << "ConnectTimeout=6"
         << "-p" << QString::number(m_cfg.remotePort)
         << (m_user.isEmpty() ? m_cfg.remoteAddr : m_user + "@" + m_cfg.remoteAddr)
         << "echo SNT_OK";

    QProcess probe;
    probe.start(m_ssh, args);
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

    m_ready = true;
    emit opened();
    emit infoText("SSH 已就绪：发送框里每行会作为一条远程命令执行（需免密登录）");
    return true;
}

void SshTransport::close()
{
    if (m_proc) {
        m_proc->kill();
        m_proc->deleteLater();
        m_proc = 0;
    }
    m_queue.clear();
    m_busy = false;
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

    QString text = QString::fromLocal8Bit(data);
    text.replace("\r\n", "\n");
    const QStringList lines = text.split('\n');
    for (int i = 0; i < lines.size(); ++i) {
        QString cmd = lines.at(i).trimmed();
        if (cmd.isEmpty())
            continue;

        /* cd 单独处理：非交互 ssh 每条命令一个新会话，靠前缀模拟“保持目录” */
        if (cmd == "cd" || cmd.startsWith("cd ") || cmd.startsWith("cd\t")) {
            QString dir = cmd.mid(2).trimmed();
            dir.remove(QChar('\''));                  /* 简单去引号 */
            dir.remove(QChar('"'));
            if (dir.isEmpty() || dir == "~")
                m_cwd = "/root";
            else if (dir == "-")
                ;                                       /* 忽略，保持原目录 */
            else if (dir.startsWith("/"))
                m_cwd = dir;
            else if (dir == ".")
                ;
            else if (dir == "..") {
                const int p = m_cwd.lastIndexOf('/');
                m_cwd = (p > 0) ? m_cwd.left(p) : "/";
            } else
                m_cwd = (m_cwd.isEmpty() ? "/root" : m_cwd) + (m_cwd.endsWith('/') ? "" : "/") + dir;

            emit infoText(QString("工作目录 → %1（后续命令自动 cd 过去）").arg(m_cwd));
            continue;
        }
        /* 非交互 shell 不加载别名，常见的 ll/la 直接展开 */
        if (cmd == "ll")
            cmd = "ls -l";
        else if (cmd.startsWith("ll "))
            cmd = "ls -l " + cmd.mid(3);
        else if (cmd == "la")
            cmd = "ls -la";
        else if (cmd.startsWith("la "))
            cmd = "ls -la " + cmd.mid(3);
        m_queue.append(cmd);
    }
    if (!m_busy && !m_queue.isEmpty())
        runNext(m_queue.takeFirst());
    return data.size();
}

void SshTransport::runNext(const QString &cmd)
{
    if (!m_proc) {
        m_proc = new QProcess(this);
        connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus) {
            QByteArray out = m_proc->readAllStandardOutput();
            QByteArray err = m_proc->readAllStandardError();
            if (!out.endsWith('\n'))
                out += '\n';
            if (!err.isEmpty() && !err.endsWith('\n'))
                err += '\n';
            if (!out.isEmpty())
                emit dataReceived(out);
            if (!err.isEmpty())
                emit dataReceived(err);
            if (code == 127)
                emit infoText("退出码 127：非交互 shell 不加载别名，ll/la 请改用 ls -l");
            else if (code != 0)
                emit infoText(QString("SSH 命令退出码 %1").arg(code));
            m_busy = false;
            if (!m_queue.isEmpty())
                runNext(m_queue.takeFirst());
        });
    }

    QString wire = cmd;
    if (!m_cwd.isEmpty())
        wire = QString("cd %1 && %2").arg(m_cwd, cmd);

    QStringList args;
    args << "-o" << "BatchMode=yes"
         << "-o" << "StrictHostKeyChecking=accept-new"
         << "-o" << "HostKeyAlgorithms=+ssh-rsa"
         << "-o" << "PubkeyAcceptedKeyTypes=+ssh-rsa"
         << "-o" << "LogLevel=ERROR"
         << "-o" << "ConnectTimeout=6"
         << "-p" << QString::number(m_cfg.remotePort)
         << (m_user.isEmpty() ? m_cfg.remoteAddr : m_user + "@" + m_cfg.remoteAddr)
         << wire;

    m_busy = true;
    emit infoText(QString("SSH $ %1").arg(wire));
    m_proc->start(m_ssh, args);
}
