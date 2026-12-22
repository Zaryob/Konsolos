#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// The list of users, the last user, the keyboard layout, and shutting down or restarting.
class GreeterBackend : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList users READ users CONSTANT)
    Q_PROPERTY(QString lastUser READ lastUser WRITE setLastUser NOTIFY lastUserChanged)
    Q_PROPERTY(QString layout READ layout CONSTANT)
    Q_PROPERTY(QStringList layouts READ layouts CONSTANT)

public:
    explicit GreeterBackend(QObject *parent = nullptr);

    // [{ name, fullName, initials }]: UID 1000..59999 with a login shell.
    QVariantList users() const { return m_users; }
    QString lastUser() const { return m_lastUser; }
    void setLastUser(const QString &name);

    // The active XKB layout in lower case; "us" without XKB_DEFAULT_LAYOUT.
    QString layout() const { return m_layout; }
    // Layouts to choose from: KONSOLOS_GREETER_LAYOUTS, or the system's layout + tr/us/gb.
    QStringList layouts() const { return m_layouts; }

    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();
    // Writes the next layout to disk and exits with code 10 (the wrapper restarts the process).
    Q_INVOKABLE void switchLayout();

signals:
    void lastUserChanged();

private:
    void loadUsers();
    QString stateFile() const;

    QVariantList m_users;
    QString m_lastUser;
    QString m_layout;
    QStringList m_layouts;
};
