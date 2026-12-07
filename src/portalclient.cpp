#include "portalclient.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>

namespace {
const auto service = QStringLiteral("org.freedesktop.portal.Desktop");
const auto desktopPath = QStringLiteral("/org/freedesktop/portal/desktop");
const auto shortcutsInterface = QStringLiteral("org.freedesktop.portal.GlobalShortcuts");
const auto requestInterface = QStringLiteral("org.freedesktop.portal.Request");
const auto connectionName = QStringLiteral("slackjaw-portal");
const auto shortcutId = QStringLiteral("pick-text");
const auto preferredTrigger = QStringLiteral("ALT+SHIFT+e");

QString token()
{
    return QStringLiteral("sj_") + QUuid::createUuid().toString(QUuid::Id128);
}
}

struct PortalShortcut
{
    QString id;
    QVariantMap properties;
};
Q_DECLARE_METATYPE(PortalShortcut)

QDBusArgument &operator<<(QDBusArgument &argument, const PortalShortcut &shortcut)
{
    argument.beginStructure();
    argument << shortcut.id << shortcut.properties;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalShortcut &shortcut)
{
    argument.beginStructure();
    argument >> shortcut.id >> shortcut.properties;
    argument.endStructure();
    return argument;
}

PortalClient::PortalClient(QString appId)
    : m_appId(std::move(appId)),
      m_bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, connectionName))
{
    qDBusRegisterMetaType<PortalShortcut>();
    qDBusRegisterMetaType<QList<PortalShortcut>>();
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        fail(tr("等待全局快捷键授权超时。"));
    });
}

PortalClient::~PortalClient()
{
    QDBusConnection::disconnectFromBus(connectionName);
}

void PortalClient::start()
{
    if (!m_bus.isConnected()) {
        fail(tr("无法连接到桌面会话总线。"));
        return;
    }

    // Use a dedicated bus connection for both the application registration and its session.
    auto message = QDBusMessage::createMethodCall(
        service, desktopPath, QStringLiteral("org.freedesktop.host.portal.Registry"),
        QStringLiteral("Register"));
    message.setArguments({m_appId, QVariantMap{}});
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            fail(tr("无法注册应用身份：%1").arg(reply.error().message()));
            return;
        }
        request(QStringLiteral("CreateSession"), {},
                {{QStringLiteral("session_handle_token"), token()}}, 30000);
    });
}

void PortalClient::request(const QString &method, QVariantList arguments, QVariantMap options,
                           int timeout)
{
    const auto handle = token();
    options.insert(QStringLiteral("handle_token"), handle);
    arguments.append(options);
    auto sender = m_bus.baseService().mid(1);
    sender.replace(u'.', u'_');
    m_requestPath = desktopPath + QStringLiteral("/request/") + sender + u'/' + handle;
    const auto path = m_requestPath;
    // Subscribe before calling so an immediate Response cannot be missed.
    if (!m_bus.connect(service, path, requestInterface, QStringLiteral("Response"),
                       this, SLOT(response(uint,QVariantMap)))) {
        fail(tr("无法订阅桌面授权响应。"));
        return;
    }

    auto message = QDBusMessage::createMethodCall(service, desktopPath, shortcutsInterface,
                                                   method);
    message.setArguments(arguments);
    m_timeout.start(timeout);
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, path, method] {
        const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_requestPath != path)
            return;
        if (reply.isError())
            fail(tr("%1 失败：%2").arg(method, reply.error().message()));
        else if (reply.value().path() != path)
            fail(tr("桌面返回了意外的授权请求路径。"));
    });
}

void PortalClient::clearRequest()
{
    m_timeout.stop();
    if (m_requestPath.isEmpty())
        return;
    m_bus.disconnect(service, m_requestPath, requestInterface, QStringLiteral("Response"),
                     this, SLOT(response(uint,QVariantMap)));
    m_requestPath.clear();
}

void PortalClient::fail(const QString &message)
{
    clearRequest();
    emit failed(message);
}

void PortalClient::response(uint code, const QVariantMap &results)
{
    clearRequest();
    if (code != 0) {
        fail(tr("桌面拒绝了全局快捷键请求（%1）。").arg(code));
        return;
    }

    if (m_session.path().isEmpty()) {
        const auto handle = results.value(QStringLiteral("session_handle"));
        // The portal can return the session path as a string for compatibility.
        m_session = handle.metaType() == QMetaType::fromType<QDBusObjectPath>()
            ? handle.value<QDBusObjectPath>() : QDBusObjectPath(handle.toString());
        if (m_session.path().isEmpty()) {
            fail(tr("桌面未返回快捷键会话。"));
            return;
        }
        if (!m_bus.connect(service, desktopPath, shortcutsInterface, QStringLiteral("Activated"),
                           this, SLOT(shortcutActivated(QDBusObjectPath,QString,qulonglong,QVariantMap)))) {
            fail(tr("无法订阅全局快捷键事件。"));
            return;
        }
        const QList<PortalShortcut> shortcuts{
            {shortcutId, {{QStringLiteral("description"), tr("读取当前选区")},
                          {QStringLiteral("preferred_trigger"), preferredTrigger}}}
        };
        request(QStringLiteral("BindShortcuts"),
                {QVariant::fromValue(m_session), QVariant::fromValue(shortcuts), QStringLiteral("")},
                {}, 300000);
        return;
    }

    const auto shortcuts = qdbus_cast<QList<PortalShortcut>>(results.value(QStringLiteral("shortcuts")));
    for (const auto &shortcut : shortcuts) {
        if (shortcut.id == shortcutId) {
            emit bound(shortcut.properties.value(QStringLiteral("trigger_description"),
                                                  preferredTrigger).toString());
            return;
        }
    }
    fail(tr("桌面未分配全局快捷键。"));
}

void PortalClient::shortcutActivated(const QDBusObjectPath &session, const QString &id,
                                     qulonglong, const QVariantMap &options)
{
    if (session == m_session && id == shortcutId)
        emit activated(options.value(QStringLiteral("activation_token")).toString());
}
