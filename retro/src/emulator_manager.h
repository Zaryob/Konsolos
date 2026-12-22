// Installs and removes emulators from the console's own screen by running the
// konsolos-emulator tool in the background. The tool owns the catalogue and the files.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <memory>

class QProcess;

class EmulatorManager : public QObject {
    Q_OBJECT
    // One map per emulator: core, folders, name, sizeKb, state (installed, other,
    // available), fromSource, bios.
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool toolFound READ toolFound NOTIFY entriesChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY entriesChanged)
    Q_PROPERTY(bool basicMissing READ basicMissing NOTIFY entriesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QStringList activeCores READ activeCores NOTIFY busyChanged)
    Q_PROPERTY(QString activity READ activity NOTIFY activityChanged)
public:
    explicit EmulatorManager(QObject *parent = nullptr);
    ~EmulatorManager() override;

    QVariantList entries() const { return m_entries; }
    bool toolFound() const { return m_toolFound; }
    bool loaded() const { return m_loaded; }
    bool basicMissing() const { return !basicTargets().isEmpty(); }
    bool busy() const { return m_job != nullptr; }
    QStringList activeCores() const { return m_activeCores; }
    QString activity() const { return m_activity; }

    // Where the games go; only used in messages.
    void setGamesDir(const QString &dir) { m_gamesDir = dir; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool install(const QString &core);
    Q_INVOKABLE bool installBasic();
    Q_INVOKABLE bool remove(const QString &core);
    Q_INVOKABLE void cancel();

signals:
    void entriesChanged();
    void busyChanged();
    void activityChanged();
    // The installed cores changed; the library has to be scanned again.
    void coresChanged();
    void finished(bool ok, const QString &message);

private:
    QVariantMap entryFor(const QString &core) const;
    QStringList basicTargets() const;
    bool start(const QStringList &args, const QStringList &cores, const QString &doneText);
    void readOutput();
    void jobFinished(bool ok);
    void parseCatalogue(const QByteArray &text);
    QString failureText() const;

    QVariantList m_entries;
    std::unique_ptr<QProcess> m_list;
    std::unique_ptr<QProcess> m_job;
    QStringList m_activeCores;
    QString m_activity;
    QString m_doneText;
    QString m_gamesDir;
    QByteArray m_out;
    QByteArray m_err;
    bool m_toolFound = true;
    bool m_loaded = false;
    bool m_cancelled = false;
};
