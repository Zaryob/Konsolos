// The shell's single notification queue: shown at the top, one at a time,
// a few seconds each. Exposed to QML as the "Notifier" singleton; the shell
// also feeds it with notifications that arrive over D-Bus.
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QJSEngine;
class QQmlEngine;

class Notifier : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool showing READ showing NOTIFY currentChanged)
    Q_PROPERTY(QString text READ text NOTIFY currentChanged)
    Q_PROPERTY(QString kind READ kind NOTIFY currentChanged)
    Q_PROPERTY(QString category READ category NOTIFY currentChanged)
    Q_PROPERTY(int pending READ pending NOTIFY pendingChanged)
    Q_PROPERTY(bool gameMode READ gameMode WRITE setGameMode NOTIFY gameModeChanged)
    Q_PROPERTY(int duration READ duration WRITE setDuration NOTIFY durationChanged)

public:
    static constexpr int kMaxQueue = 10;
    static constexpr int kMaxHeld = 5;

    // C++ (the D-Bus adaptor) and QML share one instance. The constructor is
    // private so the QML engine has to use create() instead of making its own.
    static Notifier *instance();
    static Notifier *create(QQmlEngine *, QJSEngine *);
    // A separate queue for unit tests.
    static std::unique_ptr<Notifier> createForTest();

    bool showing() const { return m_showing; }
    QString text() const { return m_current.text; }
    QString kind() const { return m_current.kind; }
    QString category() const { return m_current.category; }
    int pending() const { return int(m_queue.size()); }
    bool gameMode() const { return m_gameMode; }
    void setGameMode(bool on);
    int duration() const { return m_timer.interval(); }
    void setDuration(int ms);

    // kind: info, ok, warn, error. category: general, battery, temperature.
    // A text that is already queued or on screen is not added again.
    Q_INVOKABLE void post(const QString &text, const QString &kind = QStringLiteral("info"),
                          const QString &category = QStringLiteral("general"));
    // Closes the current notification and shows the next one.
    Q_INVOKABLE void dismiss();

    // The only categories shown while a game is running.
    static bool isCritical(const QString &category);

signals:
    void currentChanged();
    void pendingChanged();
    void gameModeChanged();
    void durationChanged();

private:
    explicit Notifier(QObject *parent = nullptr);

    struct Item {
        QString text;
        QString kind;
        QString category;
    };

    bool contains(const QString &text) const;
    void showNext();

    QList<Item> m_queue;
    QList<Item> m_held;   // ordinary notifications held back during a game
    Item m_current;
    bool m_showing = false;
    bool m_gameMode = false;
    QTimer m_timer;
};
