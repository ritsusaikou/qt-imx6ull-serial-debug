#include <QApplication>
#include <QFont>
#include <QTimer>
#include <QStringList>
#include <QNetworkProxy>

#include "mainwindow.h"
#include "theme.h"

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication app(argc, argv);

    /* 调试工具需要直连开发板，禁用系统代理，避免局域网地址被代理拦截 */
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy));

    app.setApplicationName("SerialNetTool");
    app.setOrganizationName("i.MX6ULL Lab");
    app.setWindowIcon(Theme::appIcon());
    app.setStyleSheet(Theme::styleSheet());

    QFont f = app.font();
    f.setPointSize(9);
    app.setFont(f);

    /* 可选命令行参数：
     *   SerialNetTool.exe --tcp 192.168.137.91:8888
     *   SerialNetTool.exe --serial COM9:115200
     */
    QString tcpHost;
    int tcpPort = 8888;
    QString serialPort;
    int serialBaud = 115200;
    bool showPanel = false;

    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &a = args.at(i);
        if (a == "--tcp" && i + 1 < args.size()) {
            const QStringList parts = args.at(i + 1).split(':');
            tcpHost = parts.value(0);
            if (parts.size() > 1)
                tcpPort = parts.at(1).toInt();
            ++i;
        } else if (a == "--panel") {
            showPanel = true;
        } else if (a == "--serial" && i + 1 < args.size()) {
            const QStringList parts = args.at(i + 1).split(':');
            serialPort = parts.value(0);
            if (parts.size() > 1)
                serialBaud = parts.at(1).toInt();
            ++i;
        }
    }

    MainWindow window;
    window.show();

    if (showPanel)
        window.setDevicePanelVisible(true);

    if (!tcpHost.isEmpty()) {
        QTimer::singleShot(300, &window, [&window, tcpHost, tcpPort]() {
            window.openNetworkSession(tcpHost, tcpPort);
        });
    } else if (!serialPort.isEmpty()) {
        QTimer::singleShot(300, &window, [&window, serialPort, serialBaud]() {
            window.openSerialSession(serialPort, serialBaud);
        });
    }

    return app.exec();
}
