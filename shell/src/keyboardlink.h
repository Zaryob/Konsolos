#pragma once

#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QSocketNotifier;

// The serial port of the PocketTerm35 keyboard. Its microcontroller drives the backlight
// and the speaker's amplifier; Linux has no device for either.
//
// The keyboard as sold only prints what its Fn keys changed. With Konsolos's addition
// (system/keyboard/konsolos_link.py) it also takes the brightness from here, and sends
// the volume keys as real keys for as long as it hears from us.
class KeyboardLink : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // Percent; -1 until the keyboard has said it.
    Q_PROPERTY(int brightness READ brightness NOTIFY brightnessChanged)
    Q_PROPERTY(bool canSet READ canSet NOTIFY canSetChanged)

public:
    explicit KeyboardLink(QObject *parent = nullptr);
    ~KeyboardLink() override;

    int brightness() const { return m_brightness; }
    bool canSet() const { return m_canSet; }

    // Never darker than this from here: nobody could find the way back.
    static constexpr int kDarkest = 10;
    Q_INVOKABLE void setBrightness(int percent);
    // The backlight as a whole; the brightness stays as it is.
    Q_INVOKABLE void setBacklight(bool on);

    // The keyboard's port, found by what it calls itself; empty when there is none.
    static QString findPort(const QString &sysTty = QStringLiteral("/sys/class/tty"));

signals:
    void brightnessChanged();
    void canSetChanged();
    // An Fn key changed it, in percent.
    void brightnessKeyUsed();
    // Fn+C, which leaves it to us to turn the screen off or on.
    void screenKeyUsed();

private:
    void open();
    void giveWay();
    void closePort();
    void readPort();
    void handleLine(const QByteArray &line);
    void leaveSafeMode();
    void send(const QByteArray &line);
    void setCanSet(bool on);
    void remember();

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QByteArray m_buffer;
    QTimer m_search;
    QTimer m_hello;
    QTimer m_save;
    int m_unanswered = 0;
    int m_restarts = 0;         // since it last answered
    bool m_promptSeen = false;  // since the port was opened
    int m_brightness = -1;
    bool m_canSet = false;
};
