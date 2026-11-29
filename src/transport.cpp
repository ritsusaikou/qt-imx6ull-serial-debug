#include "transport.h"

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTcpSocket>
#include <QTcpServer>
#include <QUdpSocket>
#include <QHostAddress>
#include <QNetworkDatagram>
#include <QNetworkProxy>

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
