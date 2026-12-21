#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Kullanıcı listesi, son giriş yapan kullanıcı, klavye düzeni ve kapatma/yeniden başlatma.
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

    // [{ name, fullName, initials }] — UID 1000..59999, girişe açık kabuğu olanlar.
    QVariantList users() const { return m_users; }
    QString lastUser() const { return m_lastUser; }
    void setLastUser(const QString &name);

    // Etkin XKB düzeni (küçük harf); XKB_DEFAULT_LAYOUT yoksa "us".
    QString layout() const { return m_layout; }
    // Seçilebilir düzenler: KONSOLOS_GREETER_LAYOUTS ya da sistem düzeni + tr/us/gb.
    QStringList layouts() const { return m_layouts; }

    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();
    // Sıradaki düzeni diske yazar ve süreci 10 koduyla bitirir (sarmalayıcı yeniden başlatır).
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
