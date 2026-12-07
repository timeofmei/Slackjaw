#pragma once

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class PortalClient final : public QObject
{
    Q_OBJECT

public:
    explicit PortalClient(QString appId);
    ~PortalClient() override;
    void start();

signals:
    void activated(const QString &activationToken);
    void bound(const QString &trigger);
    void failed(const QString &message);

private slots:
    void response(uint code, const QVariantMap &results);
    void shortcutActivated(const QDBusObjectPath &session, const QString &id,
                           qulonglong timestamp, const QVariantMap &options);

private:
    void request(const QString &method, QVariantList arguments, QVariantMap options,
                 int timeout);
    void clearRequest();
    void fail(const QString &message);

    QString m_appId;
    QDBusConnection m_bus;
    QTimer m_timeout;
    QString m_requestPath;
    QDBusObjectPath m_session;
};
