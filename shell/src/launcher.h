#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Uygulama listesini (apps.json) yükler ve uygulamaları kabuğun Wayland
// soketine bağlı olarak başlatır.
//
// apps.json arama sırası:
//   $KONSOLOS_APPS, ~/.config/konsolos/apps.json, /etc/konsolos/apps.json, /usr/share/konsolos/apps.json,
//   en son derlemeye gömülü varsayılan liste.
class Launcher : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString socketName READ socketName WRITE setSocketName NOTIFY socketNameChanged)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QString appsSource READ appsSource NOTIFY appsChanged)

public:
    explicit Launcher(QObject *parent = nullptr);

    QString socketName() const { return m_socketName; }
    void setSocketName(const QString &name);
    QVariantList apps() const { return m_apps; }
    QString appsSource() const { return m_appsSource; }

    // Komutu "sh -c 'exec ...'" ile başlatır; istemci WAYLAND_DISPLAY olarak kabuğu görür.
    // Dönen süreç kimliği (pid), açılan pencereyi hangi kutunun açtığını bulmak için
    // WaylandClient.processId ile eşleştirilir. Başlatılamazsa -1 döner.
    Q_INVOKABLE qint64 launch(const QString &command, const QString &title = QString());
    Q_INVOKABLE void reloadApps();
    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();

signals:
    void socketNameChanged();
    void appsChanged();
    void launchFailed(const QString &title, const QString &reason);
    // Süreç bittiğinde yayılır. crashed: çökme ya da 128 ve üstü çıkış kodu.
    void appExited(qint64 pid, int exitCode, bool crashed);

private:
    QString m_socketName;
    QVariantList m_apps;
    QString m_appsSource;
};
