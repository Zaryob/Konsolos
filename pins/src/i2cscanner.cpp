#include "i2cscanner.h"

#include "pinheader.h"

#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

// Same probes as i2cdetect, through I2C_SMBUS directly (no libi2c needed).
bool smbusQuickWrite(int fd)
{
    i2c_smbus_ioctl_data args{};
    args.read_write = I2C_SMBUS_WRITE;
    args.command = 0;
    args.size = I2C_SMBUS_QUICK;
    args.data = nullptr;
    return ::ioctl(fd, I2C_SMBUS, &args) >= 0;
}

bool smbusReadByte(int fd)
{
    i2c_smbus_data data{};
    i2c_smbus_ioctl_data args{};
    args.read_write = I2C_SMBUS_READ;
    args.command = 0;
    args.size = I2C_SMBUS_BYTE;
    args.data = &data;
    return ::ioctl(fd, I2C_SMBUS, &args) >= 0;
}

} // namespace

I2cScanner::I2cScanner(QObject *parent)
    : QObject(parent)
{
    for (int i = 0; i < 128; ++i)
        m_cells << QString();
}

I2cScanner::~I2cScanner()
{
    m_quit = true;
    if (m_worker.joinable())
        m_worker.join();
}

void I2cScanner::setBus(int bus)
{
    if (m_bus == bus || m_scanning)
        return;
    m_bus = bus;
    emit busChanged();
}

void I2cScanner::scan()
{
    if (m_scanning)
        return;
    if (m_worker.joinable())
        m_worker.join();
    m_scanning = true;
    emit scanningChanged();

    const QString dev = QStringLiteral("%1/i2c-%2").arg(m_devDir).arg(m_bus);
    const QString sys = m_sysDir;
    const int bus = m_bus;
    QPointer<I2cScanner> self(this);
    m_worker = std::thread([this, self, dev, sys, bus] {
        QVariantList cells;
        QString error;
        const int fd = ::open(QFile::encodeName(dev).constData(), O_RDWR | O_CLOEXEC);
        if (fd < 0) {
            error = QString::fromLocal8Bit(std::strerror(errno));
            for (int i = 0; i < 128; ++i)
                cells << QString();
        } else {
            for (int a = 0; a < 128; ++a) {
                if (m_quit)
                    break;
                // Reserved addresses are skipped, as in i2cdetect.
                if (a < 0x03 || a > 0x77) {
                    cells << QString();
                    continue;
                }
                const QString node = QStringLiteral("%1/%2-%3").arg(sys).arg(bus).arg(a, 4, 16, QLatin1Char('0'));
                if (QFileInfo::exists(node)) {
                    cells << QStringLiteral("busy");
                    continue;
                }
                if (::ioctl(fd, I2C_SLAVE, a) < 0) {
                    cells << (errno == EBUSY ? QStringLiteral("busy") : QString());
                    continue;
                }
                const bool ok = pins::probeWithRead(a) ? smbusReadByte(fd) : smbusQuickWrite(fd);
                cells << (ok ? QStringLiteral("dev") : QString());
            }
            ::close(fd);
        }
        QMetaObject::invokeMethod(self, [self, cells, error] {
            if (self)
                self->finish(cells, error);
        }, Qt::QueuedConnection);
    });
}

void I2cScanner::finish(const QVariantList &cells, const QString &error)
{
    m_cells = cells;
    m_found.clear();
    for (int a = 0; a < cells.size(); ++a) {
        if (cells.at(a).toString() != QLatin1String("dev"))
            continue;
        m_found << QVariantMap{{QStringLiteral("address"), a},
                               {QStringLiteral("hex"), QStringLiteral("0x%1").arg(a, 2, 16, QLatin1Char('0')).toUpper().replace(QLatin1String("0X"), QLatin1String("0x"))},
                               {QStringLiteral("guess"), pins::guessI2cDevice(a)}};
    }
    m_lastError = error;
    m_scanned = error.isEmpty();
    m_scanning = false;
    emit resultsChanged();
    emit scanningChanged();
}
