// Video playback inside the shell's own scene: libmpv draws through its
// OpenGL render API into a framebuffer object, so no extra window or
// Wayland surface is needed. HEVC uses the Pi 5's hardware decoder
// (copied back), H.264 is decoded in software.
#pragma once

#include <QQuickFramebufferObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

struct mpv_handle;
struct mpv_render_context;

// Owns the mpv core; shared with the renderer, which must free its render
// context (on the render thread) before the core goes away.
struct MpvCore {
    mpv_handle *handle = nullptr;
    ~MpvCore();
};

class VideoView : public QQuickFramebufferObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY stateChanged)
    Q_PROPERTY(int volume READ volume NOTIFY stateChanged)
    Q_PROPERTY(QString codec READ codec NOTIFY stateChanged)
    Q_PROPERTY(bool hardware READ hardware NOTIFY stateChanged)
    Q_PROPERTY(QString resolution READ resolution NOTIFY stateChanged)
    Q_PROPERTY(QString chapterTitle READ chapterTitle NOTIFY chapterChanged)
    Q_PROPERTY(QVariantList chapterTimes READ chapterTimes NOTIFY chapterChanged)
    Q_PROPERTY(QString subtitleLabel READ subtitleLabel NOTIFY tracksChanged)
    Q_PROPERTY(QString audioLabel READ audioLabel NOTIFY tracksChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit VideoView(QQuickItem *parent = nullptr);
    ~VideoView() override;

    Renderer *createRenderer() const override;

    QString source() const { return m_source; }
    void setSource(const QString &path);
    bool paused() const { return m_paused; }
    bool playing() const { return !m_source.isEmpty() && !m_ended; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    int volume() const { return m_volume; }
    QString codec() const { return m_codec; }
    bool hardware() const { return m_hardware; }
    QString resolution() const { return m_resolution; }
    QString chapterTitle() const { return m_chapterTitle; }
    QVariantList chapterTimes() const { return m_chapterTimes; }
    QString subtitleLabel() const { return m_subLabel; }
    QString audioLabel() const { return m_audioLabel; }
    QString error() const { return m_error; }

    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void changeVolume(int delta);
    Q_INVOKABLE void cycleSubtitle();
    Q_INVOKABLE void cycleAudio();
    Q_INVOKABLE void chapter(int delta);
    Q_INVOKABLE void stop();

    // Used by the renderer (render thread).
    mpv_handle *handle() const { return m_mpv; }
    std::shared_ptr<MpvCore> core() const { return m_core; }
    // Drains mpv's event queue; called on the item's thread after a wakeup.
    void processEvents();
    // The renderer made its render context; a waiting file can load now.
    void renderReady();

signals:
    void sourceChanged();
    void stateChanged();
    void positionChanged();
    void chapterChanged();
    void tracksChanged();
    void errorChanged();
    void ended();
    void requestRedraw();

private:
    void updateStatus();
    void command(const QStringList &args);
    void readTracks();
    void readChapters();

    std::shared_ptr<MpvCore> m_core;
    mpv_handle *m_mpv = nullptr;
    QString m_source;
    bool m_renderReady = false;   // mpv cannot open its video output before this
    bool m_paused = false;
    bool m_ended = false;
    double m_position = 0;
    double m_duration = 0;
    int m_volume = 100;
    QString m_codec;
    bool m_hardware = false;
    QString m_resolution;
    QString m_chapterTitle;
    QVariantList m_chapterTimes;
    QVariantList m_chapterTitles;
    QString m_subLabel;
    QString m_audioLabel;
    QString m_error;
};
