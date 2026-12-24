#pragma once

#include <QObject>
#include <qqmlintegration.h>

// The volume of the sound output in use, read and set with wpctl (WirePlumber).
class VolumeControl : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)

public:
    explicit VolumeControl(QObject *parent = nullptr);

    bool available() const { return m_available; }
    int percent() const { return m_percent; }
    bool muted() const { return m_muted; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPercent(int percent);
    // From where the sound server is now; for the volume keys.
    Q_INVOKABLE void step(int percent);
    Q_INVOKABLE void toggleMute();

    // "Volume: 0.35 [MUTED]"; false when the text is something else.
    static bool parse(const QString &text, int *percent, bool *muted);

signals:
    void changed();

private:
    void run(const QStringList &arguments);
    void apply();
    void applyStep();

    bool m_available = false;
    int m_percent = 0;
    bool m_muted = false;
    int m_wanted = -1;     // set while an earlier change is still being applied
    int m_step = 0;            // still to be added
    bool m_applying = false;
};
