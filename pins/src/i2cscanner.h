// I2C bus scan like i2cdetect: addresses 0x30-0x37 and 0x50-0x5F are probed
// with a read, the rest with a quick write. Addresses that already have a
// kernel driver are shown as busy and never touched. Runs only on request,
// in a worker thread.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <thread>

class I2cScanner : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int bus READ bus WRITE setBus NOTIFY busChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool scanned READ scanned NOTIFY resultsChanged)
    // 128 entries: "" (nothing), "dev" (answered), "busy" (kernel driver)
    Q_PROPERTY(QVariantList cells READ cells NOTIFY resultsChanged)
    // Answering addresses with a name guess: {address, hex, guess}
    Q_PROPERTY(QVariantList found READ found NOTIFY resultsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY resultsChanged)

public:
    explicit I2cScanner(QObject *parent = nullptr);
    ~I2cScanner() override;

    int bus() const { return m_bus; }
    void setBus(int bus);
    bool scanning() const { return m_scanning; }
    bool scanned() const { return m_scanned; }
    QVariantList cells() const { return m_cells; }
    QVariantList found() const { return m_found; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void scan();

    // Directory of /sys/bus/i2c/devices for tests.
    void setSysDir(const QString &dir) { m_sysDir = dir; }
    void setDevDir(const QString &dir) { m_devDir = dir; }

signals:
    void busChanged();
    void scanningChanged();
    void resultsChanged();

private:
    void finish(const QVariantList &cells, const QString &error);

    int m_bus = 1;
    bool m_scanning = false;
    bool m_scanned = false;
    QVariantList m_cells;
    QVariantList m_found;
    QString m_lastError;
    QString m_sysDir = QStringLiteral("/sys/bus/i2c/devices");
    QString m_devDir = QStringLiteral("/dev");
    std::thread m_worker;
    std::atomic<bool> m_quit{false};
};
