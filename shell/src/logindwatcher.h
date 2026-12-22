#pragma once

#include <QObject>
#include <QString>

// logind session signals: Lock -> lock screen, Unlock -> remove it.
class LogindWatcher : public QObject {
    Q_OBJECT

public:
    explicit LogindWatcher(QObject *parent = nullptr);

    // Finds the path of this process's session and subscribes to its signals.
    void start();

signals:
    void lockRequested();
    void unlockRequested();

private slots:
    void handleLock();
    void handleUnlock();

private:
    QString m_sessionPath;
};
