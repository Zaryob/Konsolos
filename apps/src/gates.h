// The runner's permission gates for a community app (framework stage 1).
//
// NetworkGate: requests go out only to the host names in the manifest
// (and their subdomains); everything else fails before touching the network.
// ImportGate: the app may load files from its own folder and import only
// QtQuick, QtQml and Konsolos.UI; other modules (file access, processes…)
// fail to load.
//
// This is not a sandbox: QML apps from people you do not know need the
// process isolation of stage 2.
#pragma once

#include <QNetworkAccessManager>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlNetworkAccessManagerFactory>
#include <QStringList>
#include <QUrl>

namespace apps {

// True when url is http(s) to one of the hosts (or a subdomain of one).
bool hostAllowed(const QUrl &url, const QStringList &hosts);

class GatedNetworkManager : public QNetworkAccessManager
{
public:
    GatedNetworkManager(const QStringList &hosts, QObject *parent);

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request,
                                 QIODevice *outgoingData) override;

private:
    QStringList m_hosts;
};

class NetworkGate : public QQmlNetworkAccessManagerFactory
{
public:
    explicit NetworkGate(const QStringList &hosts) : m_hosts(hosts) {}
    QNetworkAccessManager *create(QObject *parent) override;

private:
    QStringList m_hosts;
};

class ImportGate : public QQmlAbstractUrlInterceptor
{
public:
    // appDir: the app's folder. qtQmlDir: Qt's QML import directory.
    ImportGate(const QString &appDir, const QString &qtQmlDir);
    QUrl intercept(const QUrl &url, DataType type) override;

    // Exposed for tests: whether a URL may be loaded.
    bool allowed(const QUrl &url, DataType type) const;
    QStringList blocked() const { return m_blocked; }

private:
    QString m_appDir;
    QString m_qtQmlDir;
    QStringList m_blocked;
};

} // namespace apps
