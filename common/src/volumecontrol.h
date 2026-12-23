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
    Q_INVOKABLE void toggleMute();

    // "Volume: 0.35 [MUTED]"; false when the text is something else.
    static bool parse(const QString &text, int *percent, bool *muted);

signals:
    void changed();

private:
    void run(const QStringList &arguments);
    void apply();

    bool m_available = false;
    int m_percent = 0;
    bool m_muted = false;
    int m_wanted = -1;     // set while an earlier change is still being applied
    bool m_applying = false;
};
