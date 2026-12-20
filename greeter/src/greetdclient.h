#pragma once

#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// greetd IPC istemcisi (greetd-ipc(7)).
// Her mesaj: yerel bayt sırasında 32 bit uzunluk + UTF-8 JSON.
// İstekler: create_session, post_auth_message_response, start_session, cancel_session.
// Yanıtlar: success, error, auth_message.
class GreetdClient : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QStringList sessionCommand READ sessionCommand WRITE setSessionCommand NOTIFY sessionCommandChanged)

public:
    explicit GreetdClient(QObject *parent = nullptr);

    bool busy() const { return m_state != State::Idle; }
    bool available() const;
    QStringList sessionCommand() const { return m_sessionCommand; }
    void setSessionCommand(const QStringList &cmd);

    // Kullanıcı adı + parola ile tek adımda giriş dener.
    Q_INVOKABLE void login(const QString &username, const QString &password);
    // PAM görünür bir soru sorarsa (ör. tek kullanımlık kod) yanıtı buradan gönderilir.
    Q_INVOKABLE void respond(const QString &answer);
    Q_INVOKABLE void cancel();

signals:
    void busyChanged();
    void sessionCommandChanged();
    // PAM'in "visible" sorusu: arayüz kullanıcıdan yanıt ister.
    void questionAsked(const QString &text);
    // PAM bilgi/hata metni ya da greetd hatası.
    void info(const QString &text);
    void loginFailed(const QString &reason);
    // greetd oturumu başlatmayı kabul etti; giriş ekranı kapanmalı.
    void sessionStarted();

private:
    enum class State { Idle, Creating, Authenticating, Starting, Cancelling };

    void setState(State s);
    bool ensureConnected();
    void send(const QJsonObject &msg);
    void onReadyRead();
    void handle(const QJsonObject &msg);
    void fail(const QString &reason);

    QLocalSocket m_socket;
    QByteArray m_buffer;
    State m_state = State::Idle;
    QString m_password;
    bool m_passwordUsed = false;
    QStringList m_sessionCommand;
};
