#include "deepseekclient.h"
#include "portalclient.h"
#include "window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QTextStream>
#include <QTimer>

namespace {
int activateExisting(const QString &appId)
{
    QLocalSocket socket;
    socket.setSocketOptions(QLocalSocket::AbstractNamespaceOption);
    socket.connectToServer(appId, QIODevice::WriteOnly);
    if (socket.waitForConnected(1000))
        return 0;
    qWarning().noquote() << "Slackjaw:" << socket.errorString();
    return 1;
}

void listenForActivation(QLocalServer &server, Window &window, bool debug)
{
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&server, &window, debug] {
        while (auto *socket = server.nextPendingConnection()) {
            socket->disconnectFromServer();
            socket->deleteLater();
            if (debug)
                QTextStream(stderr) << "[slackjaw] 收到单实例激活请求" << Qt::endl;
            window.trigger();
        }
    });
}
}

int main(int argc, char *argv[])
{
    const auto appId = QStringLiteral("com.timeofmei.slackjaw");
    QApplication::setDesktopFileName(appId);
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("slackjaw"));
    app.setApplicationDisplayName(QStringLiteral("Slackjaw"));
    app.setWindowIcon(QIcon(QStringLiteral(":/slackjaw.png")));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption once(QStringLiteral("once"), QStringLiteral("读取一次当前选区。"));
    const QCommandLineOption silent(QStringLiteral("silent"), QStringLiteral("在后台注册全局快捷键。"));
    const QCommandLineOption debug(QStringLiteral("debug"), QStringLiteral("输出运行诊断。"));
    parser.addOptions({once, silent, debug});
    parser.process(app);

    QLocalServer server;
    const bool standalone = parser.isSet(once);
    if (!standalone) {
        server.setSocketOptions(QLocalServer::AbstractNamespaceOption);
        if (!server.listen(appId)) {
            if (server.serverError() == QAbstractSocket::AddressInUseError)
                return activateExisting(appId);
            qWarning().noquote() << "Slackjaw:" << server.errorString();
            return 1;
        }
    }

    QNetworkAccessManager network;
    DeepSeekClient deepSeek(network);
    Window window(deepSeek, standalone, parser.isSet(debug));
    if (standalone) {
        QTimer::singleShot(800, &window, [&window] { window.trigger(true); });
        return app.exec();
    }

    const bool diagnostics = parser.isSet(debug);
    listenForActivation(server, window, diagnostics);
    PortalClient portal(appId);
    QObject::connect(&portal, &PortalClient::activated, &window,
                     [&window](const QString &token) { window.trigger(true, token); });
    QObject::connect(&portal, &PortalClient::bound, &window, &Window::setShortcut);
    QObject::connect(&portal, &PortalClient::failed, &window, &Window::showPortalError);
    portal.start();
    if (!parser.isSet(silent))
        QTimer::singleShot(250, &window, [&window] { window.trigger(); });
    return app.exec();
}
