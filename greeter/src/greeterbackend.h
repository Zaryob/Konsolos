#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Kullanıcı listesi, son giriş yapan kullanıcı ve kapatma/yeniden başlatma.
class GreeterBackend : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList users READ users CONSTANT)
    Q_PROPERTY(QString lastUser READ lastUser WRITE setLastUser NOTIFY lastUserChanged)

public:
    explicit GreeterBackend(QObject *parent = nullptr);

    // [{ name, fullName, initials }] — UID 1000..59999, girişe açık kabuğu olanlar.
    QVariantList users() const { return m_users; }
    QString lastUser() const { return m_lastUser; }
    void setLastUser(const QString &name);

    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();

signals:
    void lastUserChanged();

private:
    void loadUsers();
    QString stateFile() const;

    QVariantList m_users;
    QString m_lastUser;
};
