#ifndef TRANSPORT_H
#define TRANSPORT_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QList>

QT_BEGIN_NAMESPACE
class QSerialPort;
class QTcpSocket;
class QTcpServer;
class QUdpSocket;
QT_END_NAMESPACE

/* 统一的通信通道抽象：串口 / TCP客户端 / TCP服务端 / UDP 共用一套收发接口 */
class Transport : public QObject
{
    Q_OBJECT
public:
    explicit Transport(QObject *parent = 0) : QObject(parent) {}
    virtual ~Transport() {}

    virtual bool open() = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual QString describe() const = 0;
    virtual qint64 send(const QByteArray &data) = 0;

signals:
    void opened();
    void closed();
    void dataReceived(const QByteArray &data);
    void errorText(const QString &msg);
    void infoText(const QString &msg);
};

struct SerialConfig
{
    QString portName;
    int baudRate;
    int dataBits;     // 5..8
    int parity;       // 0=None 1=Even 2=Odd
    int stopBits;     // 1, 2
    int flow;         // 0=None 1=Hardware 2=Software

    SerialConfig() : baudRate(115200), dataBits(8), parity(0), stopBits(1), flow(0) {}
};

class SerialTransport : public Transport
{
    Q_OBJECT
public:
    explicit SerialTransport(const SerialConfig &cfg, QObject *parent = 0);

    bool open();
    void close();
    bool isOpen() const;
    QString describe() const;
    qint64 send(const QByteArray &data);

private:
    QSerialPort *m_port;
    SerialConfig m_cfg;
};

struct NetConfig
{
    int mode;           // 0=TCP客户端 1=TCP服务端 2=UDP
    QString localAddr;
    int localPort;
    QString remoteAddr;
    int remotePort;

    NetConfig() : mode(0), localAddr("0.0.0.0"), localPort(8080),
                  remoteAddr("192.168.137.91"), remotePort(8888) {}
};

class TcpClientTransport : public Transport
{
    Q_OBJECT
public:
    explicit TcpClientTransport(const NetConfig &cfg, QObject *parent = 0);

    bool open();
    void close();
    bool isOpen() const;
    QString describe() const;
    qint64 send(const QByteArray &data);

private:
    QTcpSocket *m_socket;
    NetConfig m_cfg;
};

class TcpServerTransport : public Transport
{
    Q_OBJECT
public:
    explicit TcpServerTransport(const NetConfig &cfg, QObject *parent = 0);

    bool open();
    void close();
    bool isOpen() const;
    QString describe() const;
    qint64 send(const QByteArray &data);

private slots:
    void onNewConnection();

private:
    QTcpServer *m_server;
    QList<QTcpSocket *> m_clients;
    NetConfig m_cfg;
};

class UdpTransport : public Transport
{
    Q_OBJECT
public:
    explicit UdpTransport(const NetConfig &cfg, QObject *parent = 0);

    bool open();
    void close();
    bool isOpen() const;
    QString describe() const;
    qint64 send(const QByteArray &data);

private:
    QUdpSocket *m_socket;
    NetConfig m_cfg;
};

#endif // TRANSPORT_H
