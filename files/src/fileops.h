#pragma once

#include <QObject>
#include <QStringList>

class QThread;

namespace konsolosfiles {

class FileOps : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString jobText READ jobText NOTIFY jobTextChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(qint64 bytesPerSecond READ bytesPerSecond NOTIFY speedChanged)
    Q_PROPERTY(QString speedText READ speedText NOTIFY speedChanged)
    Q_PROPERTY(int clipboardCount READ clipboardCount NOTIFY clipboardChanged)
    Q_PROPERTY(bool clipboardCut READ clipboardCut NOTIFY clipboardChanged)
    // What will be moved by the next paste; the list shows these dimmed.
    Q_PROPERTY(QStringList cutPaths READ cutPaths NOTIFY clipboardChanged)

public:
    explicit FileOps(QObject *parent = nullptr);
    ~FileOps() override;

    bool busy() const { return m_busy; }
    QString jobText() const { return m_jobText; }
    double progress() const { return m_progress; }
    qint64 bytesPerSecond() const { return m_bytesPerSecond; }
    QString speedText() const;
    int clipboardCount() const { return int(m_clipboard.size()); }
    bool clipboardCut() const { return m_clipboardCut; }
    QStringList cutPaths() const { return m_clipboardCut ? m_clipboard : QStringList(); }

    Q_INVOKABLE void copy(const QStringList &sources, const QString &destDir);
    Q_INVOKABLE void move(const QStringList &sources, const QString &destDir);
    Q_INVOKABLE bool rename(const QString &path, const QString &newName);
    Q_INVOKABLE bool mkdir(const QString &parent, const QString &name);
    Q_INVOKABLE void trash(const QStringList &paths);
    Q_INVOKABLE void removePermanently(const QStringList &paths);
    Q_INVOKABLE void compress(const QStringList &paths, const QString &archivePath);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void setClipboard(const QStringList &paths, bool cut);
    Q_INVOKABLE void paste(const QString &destDir);

    // For tests: forces the copy path when moving (simulates another device).
    static void setForceCopyPathForTests(bool on);
    // For tests: simulates a write error while closing.
    static void setSimulateCloseFailureForTests(bool on);

signals:
    void busyChanged();
    void jobTextChanged();
    void progressChanged();
    void speedChanged();
    void clipboardChanged();
    void finished(bool ok, const QString &message);

private:
    void onWorkerProgress(double fraction, qint64 bytes, qint64 elapsedMs, const QString &text);
    void onWorkerFinished(bool ok, const QString &message);
    bool beginJob(const QString &text);

    QThread *m_thread = nullptr;
    QObject *m_worker = nullptr;
    bool m_busy = false;
    QString m_jobText;
    double m_progress = 0.0;
    qint64 m_bytesPerSecond = 0;
    QStringList m_clipboard;
    bool m_clipboardCut = false;
};

} // namespace konsolosfiles
