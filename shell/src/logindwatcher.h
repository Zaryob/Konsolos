#pragma once

#include <QObject>
#include <QString>

// logind oturum sinyalleri: Lock -> kilit ekranı, Unlock -> kilidi aç.
class LogindWatcher : public QObject {
    Q_OBJECT

public:
    explicit LogindWatcher(QObject *parent = nullptr);

    // Bu sürecin oturum yolunu bulur ve sinyallere abone olur.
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
