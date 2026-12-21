#include "displaypower.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QStringList>
#include <QTimer>

#ifdef KONSOLOS_HAVE_LIBDRM
#include <cstring>
#include <xf86drm.h>
#include <xf86drmMode.h>
#endif

namespace {
constexpr int kRetryIntervalMs = 500;
constexpr int kMaxRetries = 5;
} // namespace

DisplayPower::DisplayPower(QObject *parent)
    : QObject(parent)
{
    if (QGuiApplication::platformName() != QStringLiteral("eglfs"))
        return;

    m_available = init();
    if (!m_available)
        return;

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    m_retryTimer->setInterval(kRetryIntervalMs);
    connect(m_retryTimer, &QTimer::timeout, this, [this] {
        if (!apply(m_off))
            scheduleRetry();
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { turnOnNow(); });
}

DisplayPower::~DisplayPower()
{
    turnOnNow();
}

bool DisplayPower::init()
{
#ifdef KONSOLOS_HAVE_LIBDRM
    m_fd = findMasterFd();
    if (m_fd < 0)
        return false;

    drmModeRes *res = drmModeGetResources(m_fd);
    if (!res) {
        m_fd = -1;
        return false;
    }

    bool found = false;
    for (int i = 0; i < res->count_connectors; ++i) {
        drmModeConnector *conn = drmModeGetConnector(m_fd, res->connectors[i]);
        if (!conn)
            continue;

        if (conn->connection == DRM_MODE_CONNECTED) {
            quint32 propId = 0;
            drmModeObjectProperties *props =
                drmModeObjectGetProperties(m_fd, conn->connector_id, DRM_MODE_OBJECT_CONNECTOR);
            if (props) {
                for (int p = 0; p < props->count_props && propId == 0; ++p) {
                    drmModePropertyRes *prop = drmModeGetProperty(m_fd, props->props[p]);
                    if (!prop)
                        continue;
                    if (std::strcmp(prop->name, "DPMS") == 0)
                        propId = prop->prop_id;
                    drmModeFreeProperty(prop);
                }
                drmModeFreeObjectProperties(props);
            }
            if (propId != 0) {
                m_connectors.append(Connector{conn->connector_id, propId});
                found = true;
            }
        }
        drmModeFreeConnector(conn);
    }
    drmModeFreeResources(res);

    if (!found) {
        m_fd = -1;
        m_connectors.clear();
        return false;
    }
    return true;
#else
    return false;
#endif
}

int DisplayPower::findMasterFd()
{
#ifdef KONSOLOS_HAVE_LIBDRM
    const QDir fdDir(QStringLiteral("/proc/self/fd"));
    const QStringList entries =
        fdDir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System);
    for (const QString &name : entries) {
        bool ok = false;
        const int fd = name.toInt(&ok);
        if (!ok || fd < 0)
            continue;
        const QString target = QFile::symLinkTarget(fdDir.filePath(name));
        if (!target.startsWith(QStringLiteral("/dev/dri/card")))
            continue;
        if (drmIsMaster(fd))
            return fd;
    }
#endif
    return -1;
}

bool DisplayPower::apply(bool off)
{
#ifdef KONSOLOS_HAVE_LIBDRM
    if (m_fd < 0 || m_connectors.isEmpty())
        return false;
    const quint32 value = off ? DRM_MODE_DPMS_OFF : DRM_MODE_DPMS_ON;
    bool ok = true;
    for (const Connector &c : m_connectors) {
        if (drmModeConnectorSetProperty(m_fd, c.id, c.dpmsProperty, value) != 0)
            ok = false;
    }
    return ok;
#else
    Q_UNUSED(off)
    return false;
#endif
}

void DisplayPower::setOff(bool off)
{
    const bool changed = (m_off != off);
    m_off = off;
    if (changed)
        emit offChanged();

    if (!m_available)
        return;

    m_retries = 0;
    if (m_retryTimer)
        m_retryTimer->stop();

    if (!apply(off))
        scheduleRetry();
}

void DisplayPower::scheduleRetry()
{
    if (!m_retryTimer)
        return;
    if (m_retries >= kMaxRetries)
        return;
    ++m_retries;
    m_retryTimer->start();
}

void DisplayPower::turnOnNow()
{
    if (!m_available)
        return;
    if (m_retryTimer)
        m_retryTimer->stop();
    apply(false);
}
