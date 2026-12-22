#include "gates.h"

#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>

namespace apps {

bool hostAllowed(const QUrl &url, const QStringList &hosts)
{
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("https") && scheme != QLatin1String("http"))
        return false;
    const QString host = url.host().toLower();
    if (host.isEmpty())
        return false;
    for (const QString &h : hosts) {
        if (host == h || host.endsWith(QLatin1Char('.') + h))
            return true;
    }
    return false;
}

namespace {

// A reply that fails at once without any network traffic.
class RefusedReply : public QNetworkReply
{
public:
    RefusedReply(const QNetworkRequest &req, QNetworkAccessManager::Operation op, QObject *parent)
        : QNetworkReply(parent)
    {
        setRequest(req);
        setUrl(req.url());
        setOperation(op);
        setError(ContentAccessDenied, QStringLiteral("host not allowed by the app's manifest"));
        open(ReadOnly);
        QTimer::singleShot(0, this, [this] {
            emit errorOccurred(ContentAccessDenied);
            setFinished(true);
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return 0; }

protected:
    qint64 readData(char *, qint64) override { return -1; }
};

} // namespace

GatedNetworkManager::GatedNetworkManager(const QStringList &hosts, QObject *parent)
    : QNetworkAccessManager(parent)
    , m_hosts(hosts)
{
}

QNetworkReply *GatedNetworkManager::createRequest(Operation op, const QNetworkRequest &request,
                                                  QIODevice *outgoingData)
{
    const QUrl url = request.url();
    // Local package files (qrc:, file: under the app) are not network.
    if (url.isLocalFile() || url.scheme() == QLatin1String("qrc") || url.scheme() == QLatin1String("data"))
        return QNetworkAccessManager::createRequest(op, request, outgoingData);
    if (!hostAllowed(url, m_hosts)) {
        // Read by Katip from the log of the app.
        qWarning("konsolos-app-runner: refused address %s", qPrintable(url.host()));
        return new RefusedReply(request, op, this);
    }
    return QNetworkAccessManager::createRequest(op, request, outgoingData);
}

QNetworkAccessManager *NetworkGate::create(QObject *parent)
{
    auto *nam = new GatedNetworkManager(m_hosts, parent);
    nam->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    return nam;
}

ImportGate::ImportGate(const QString &appDir, const QString &qtQmlDir)
    : m_appDir(QFileInfo(appDir).canonicalFilePath())
    , m_qtQmlDir(QFileInfo(qtQmlDir).canonicalFilePath())
{
}

bool ImportGate::allowed(const QUrl &url, DataType type) const
{
    const QString scheme = url.scheme();
    if (scheme == QLatin1String("qrc")) {
        // Built-in modules: QtQuick/QtQml parts and Konsolos.UI (plus what it uses).
        const QString path = url.path();
        if (type != QmldirFile && type != QmlFile && type != JavaScriptFile)
            return true;
        // The engine also probes versioned folders ("Konsolos/UI.1.0/qmldir").
        static const QRegularExpression ok(QStringLiteral(
            R"(^/(qt/qml/(Konsolos/(UI|Common)|QtQuick|QtQml)([./]|$)|qt-project\.org/|konsolos-runner/))"));
        return ok.match(path).hasMatch();
    }
    if (scheme == QLatin1String("data") || scheme == QLatin1String("image"))
        return true;
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
        return true;   // the network gate decides
    if (!url.isLocalFile())
        return false;

    const QString local = QFileInfo(url.toLocalFile()).absoluteFilePath();
    const QString canonical = QFileInfo(local).canonicalFilePath();
    const QString path = canonical.isEmpty() ? QDir::cleanPath(local) : canonical;
    if (path == m_appDir || path.startsWith(m_appDir + QLatin1Char('/')))
        return true;
    if (!m_qtQmlDir.isEmpty() && path.startsWith(m_qtQmlDir + QLatin1Char('/'))) {
        // Only the QtQuick and QtQml module trees of the Qt installation.
        static const QRegularExpression ok(QStringLiteral(R"(^(QtQuick|QtQml)([./]|$))"));
        return ok.match(path.mid(m_qtQmlDir.size() + 1)).hasMatch();
    }
    return false;
}

QUrl ImportGate::intercept(const QUrl &url, DataType type)
{
    if (allowed(url, type))
        return url;
    m_blocked << url.toString();
    qWarning("konsolos-app-runner: blocked %s", qPrintable(url.toString()));
    // A path that does not exist: the engine treats it as "not found" and
    // goes on probing (a data: URL would be parsed as a broken qmldir).
    return QUrl(QStringLiteral("qrc:/konsolos-runner/blocked/") + QString::number(m_blocked.size()));
}

} // namespace apps
