#include "spectrum.h"

#include <QByteArray>
#include <QFile>

#include <algorithm>

#include <cerrno>
#include <cmath>
#include <fcntl.h>
#include <unistd.h>

namespace spectrum {

void fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const float ang = -2.0f * float(M_PI) / float(len);
        const std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

QVector<float> bands(const std::vector<float> &mono, double sampleRate)
{
    QVector<float> out(kBands, 0.0f);
    if (int(mono.size()) < kFftSize || sampleRate <= 0)
        return out;
    std::vector<std::complex<float>> buf(kFftSize);
    for (int i = 0; i < kFftSize; ++i) {
        // Hann window against leakage between bands.
        const float w = 0.5f * (1.0f - std::cos(2.0f * float(M_PI) * float(i) / float(kFftSize - 1)));
        buf[size_t(i)] = {mono[mono.size() - kFftSize + size_t(i)] * w, 0.0f};
    }
    fft(buf);

    const double lo = 40.0, hi = 16000.0;
    const double binHz = sampleRate / kFftSize;
    for (int b = 0; b < kBands; ++b) {
        const double f0 = lo * std::pow(hi / lo, double(b) / kBands);
        const double f1 = lo * std::pow(hi / lo, double(b + 1) / kBands);
        int i0 = int(std::floor(f0 / binHz));
        int i1 = int(std::ceil(f1 / binHz));
        i0 = std::max(1, i0);
        i1 = std::min(kFftSize / 2, std::max(i1, i0 + 1));
        float peak = 0.0f;
        for (int i = i0; i < i1; ++i)
            peak = std::max(peak, std::abs(buf[size_t(i)]));
        // Full-scale sine with a Hann window peaks near N/4.
        const float norm = peak / (kFftSize / 4.0f);
        const float db = 20.0f * std::log10(std::max(norm, 1e-6f));
        out[b] = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    }
    return out;
}

} // namespace spectrum

Spectrum::Spectrum(QObject *parent)
    : QObject(parent)
    , m_ring(spectrum::kFftSize, 0.0f)
    , m_levels(spectrum::kBands, 0.0f)
    , m_peaks(spectrum::kBands, 0.0f)
    , m_peakHold(spectrum::kBands, 0)
{
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &Spectrum::tick);
}

Spectrum::~Spectrum()
{
    closeFifo();
}

void Spectrum::setActive(bool on)
{
    if (m_active == on)
        return;
    m_active = on;
    if (on) {
        openFifo();
        m_timer.start();
    } else {
        m_timer.stop();
        closeFifo();
        m_levels.fill(0.0f);
        m_peaks.fill(0.0f);
        emit levelsChanged();
    }
    emit activeChanged();
}

void Spectrum::setSource(const QString &path)
{
    if (m_source == path)
        return;
    m_source = path;
    if (m_active) {
        closeFifo();
        openFifo();
    }
    emit sourceChanged();
}

void Spectrum::openFifo()
{
    if (m_fd >= 0 || m_source.isEmpty())
        return;
    m_fd = ::open(QFile::encodeName(m_source).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

void Spectrum::closeFifo()
{
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
}

void Spectrum::tick()
{
    if (m_fd < 0)
        openFifo();   // the FIFO appears once MPD starts

    bool fresh = false;
    if (m_fd >= 0) {
        // Drain everything; only the newest frames matter.
        char buf[16384];
        QByteArray data;
        for (;;) {
            const ssize_t n = ::read(m_fd, buf, sizeof buf);
            if (n > 0) {
                data.append(buf, int(n));
                if (data.size() > 256 * 1024)
                    data.remove(0, data.size() - 64 * 1024);
                continue;
            }
            if (n < 0 && errno == EINTR)
                continue;
            break;
        }
        const int frames = int(data.size() / 4);
        if (frames > 0) {
            const auto *s = reinterpret_cast<const int16_t *>(data.constData() + (data.size() - frames * 4));
            const int take = std::min(frames, spectrum::kFftSize);
            std::rotate(m_ring.begin(), m_ring.begin() + take, m_ring.end());
            for (int i = 0; i < take; ++i) {
                const int f = frames - take + i;
                m_ring[size_t(spectrum::kFftSize - take + i)] = (s[2 * f] + s[2 * f + 1]) / 65536.0f;
            }
            fresh = true;
        }
    }

    const QVector<float> target = fresh ? spectrum::bands(m_ring, 44100.0) : QVector<float>(spectrum::kBands, 0.0f);
    for (int b = 0; b < spectrum::kBands; ++b) {
        // Fast attack, slow fall, like a meter.
        m_levels[b] = target[b] > m_levels[b] ? target[b] : m_levels[b] * 0.82f;
        if (m_levels[b] >= m_peaks[b]) {
            m_peaks[b] = m_levels[b];
            m_peakHold[b] = 18;
        } else if (m_peakHold[b] > 0) {
            --m_peakHold[b];
        } else {
            m_peaks[b] = std::max(0.0f, m_peaks[b] - 0.02f);
        }
    }
    emit levelsChanged();
}

QVariantList Spectrum::levels() const
{
    QVariantList out;
    out.reserve(m_levels.size());
    for (float v : m_levels)
        out.append(double(v));
    return out;
}

QVariantList Spectrum::peaks() const
{
    QVariantList out;
    out.reserve(m_peaks.size());
    for (float v : m_peaks)
        out.append(double(v));
    return out;
}
