// Spectrum bars for the player: reads 44.1 kHz s16 stereo PCM from MPD's
// FIFO output and turns the latest 1024 frames into 32 log-spaced bands.
// Runs only while active (the app is on screen and playing).
#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include <complex>
#include <vector>

namespace spectrum {

constexpr int kFftSize = 1024;
constexpr int kBands = 32;

// In-place radix-2 FFT; size must be a power of two.
void fft(std::vector<std::complex<float>> &data);
// Levels 0..1 for kBands bands between 40 Hz and 16 kHz (dB scale, -60..0).
QVector<float> bands(const std::vector<float> &mono, double sampleRate);

} // namespace spectrum

class Spectrum : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QVariantList levels READ levels NOTIFY levelsChanged)
    Q_PROPERTY(QVariantList peaks READ peaks NOTIFY levelsChanged)

public:
    explicit Spectrum(QObject *parent = nullptr);
    ~Spectrum() override;

    bool active() const { return m_active; }
    void setActive(bool on);
    QString source() const { return m_source; }
    void setSource(const QString &path);
    QVariantList levels() const;
    QVariantList peaks() const;

signals:
    void activeChanged();
    void sourceChanged();
    void levelsChanged();

private:
    void tick();
    void openFifo();
    void closeFifo();

    bool m_active = false;
    QString m_source;
    int m_fd = -1;
    QTimer m_timer;
    std::vector<float> m_ring;     // latest kFftSize mono samples
    QVector<float> m_levels;
    QVector<float> m_peaks;
    QVector<int> m_peakHold;
};
