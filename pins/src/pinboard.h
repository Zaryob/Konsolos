// Live state of the 40-pin header through the GPIO character device (uAPI v2).
// The chip is found by its label (pinctrl-rp1), not by its number, which
// changes between kernels. Watched inputs use edge events, not polling.
// Pins the device uses are locked and never requested.
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class PinBoard : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString chipName READ chipName NOTIFY changed)
    Q_PROPERTY(QVariantList pins READ pins NOTIFY changed)
    Q_PROPERTY(int selectedGpio READ selectedGpio WRITE setSelectedGpio NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList trace READ trace NOTIFY traceChanged)
    Q_PROPERTY(int watchedCount READ watchedCount NOTIFY changed)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    static constexpr int kTraceMs = 2000;

    explicit PinBoard(QObject *parent = nullptr);
    ~PinBoard() override;

    bool available() const { return m_chipFd >= 0; }
    QString chipName() const { return m_chipName; }
    QVariantList pins() const;
    int selectedGpio() const { return m_selected; }
    void setSelectedGpio(int gpio);
    QVariantMap selected() const;
    QVariantList trace() const;
    int watchedCount() const { return int(m_lines.size()); }
    bool active() const { return m_active; }
    void setActive(bool on);
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void refresh();
    // Starts or stops watching an input; locked pins are refused.
    Q_INVOKABLE bool watch(int gpio, bool on);
    // Output with an initial low level; locked pins are refused.
    Q_INVOKABLE bool setOutput(int gpio, bool output);
    Q_INVOKABLE bool setValue(int gpio, bool high);
    // "up", "down" or "none"; applies to a watched input.
    Q_INVOKABLE bool setBias(int gpio, const QString &bias);
    // Gives every requested line back (inputs again).
    Q_INVOKABLE void releaseAll();
    Q_INVOKABLE bool isLocked(int gpio) const;

    // Chip directory for tests (default /dev).
    void setDeviceDir(const QString &dir) { m_devDir = dir; }

signals:
    void changed();
    void selectionChanged();
    void traceChanged();
    void activeChanged();
    void lastErrorChanged();

private:
    struct Line {
        int fd = -1;
        bool output = false;
        QString bias = QStringLiteral("none");
        bool value = false;
        int edges = 0;
        QSocketNotifier *notifier = nullptr;
        QList<QPair<qint64, bool>> history;   // ms since start, level
    };

    bool openChip();
    bool request(int gpio, bool output, const QString &bias, bool initialHigh);
    void release(int gpio);
    void readEvents(int gpio);
    void setError(const QString &e);
    bool readValue(int gpio, bool *high) const;

    QString m_devDir = QStringLiteral("/dev");
    int m_chipFd = -1;
    QString m_chipName;
    QHash<int, Line> m_lines;
    QHash<int, QVariantMap> m_info;     // per GPIO: consumer, used, input, func, high, pull
    int m_selected = 17;
    bool m_active = false;
    QElapsedTimer m_clock;
    QTimer m_tick;
    QString m_lastError;
};
