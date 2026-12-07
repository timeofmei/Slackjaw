#pragma once

#include <QObject>

class QNetworkAccessManager;

class DeepSeekClient final : public QObject
{
    Q_OBJECT

public:
    explicit DeepSeekClient(QNetworkAccessManager &network, QObject *parent = nullptr);
    void translate(const QString &text, const QString &language, const QString &apiKey);

signals:
    void finished(const QString &translation, const QString &error, bool invalidKey);

private:
    QNetworkAccessManager &m_network;
};
