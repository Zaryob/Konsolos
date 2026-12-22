// "KApp" for community apps: who the app is, its own files, and
// notifications when the manifest allows them. The runner configures it
// from the manifest before any QML loads; a call that needs a missing
// permission fails and says why.
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

class KApp : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString accent READ accent CONSTANT)
    Q_PROPERTY(bool canNotify READ canNotify CONSTANT)
    Q_PROPERTY(QString filesScope READ filesScope CONSTANT)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    struct Config {
        QString id;
        QString name;
        QString accent;
        QString dataDir;        // the app's own folder
        QString documentsDir;   // set only with files = "documents"
        bool notifications = false;
    };
    // Called once by the runner (or a test) before the engine loads QML.
    static void configure(const Config &config);

    static KApp *instance();
    static KApp *create(QQmlEngine *, QJSEngine *);

    QString id() const;
    QString name() const;
    QString accent() const;
    bool canNotify() const;
    QString filesScope() const;
    QString lastError() const { return m_lastError; }

    // name: "notes.txt" or "lists/today.json" inside the app's folder, or
    // "documents/…" with the documents permission. Returns "" when missing.
    Q_INVOKABLE QString readText(const QString &name);
    Q_INVOKABLE bool writeText(const QString &name, const QString &text);
    Q_INVOKABLE bool exists(const QString &name);
    Q_INVOKABLE bool remove(const QString &name);
    // Shows a notification at the top of the shell (permission "notifications").
    Q_INVOKABLE bool notify(const QString &text, const QString &kind = QStringLiteral("info"));

    // Resolves a name to a path, or "" when it would leave the allowed folders.
    QString resolve(const QString &name) const;

signals:
    void lastErrorChanged();

private:
    KApp() = default;
    void setError(const QString &e);
    QString m_lastError;
};
