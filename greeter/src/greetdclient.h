#pragma once

#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// greetd IPC client (greetd-ipc(7)).
// Every message: 32-bit length in native byte order + UTF-8 JSON.
// Requests: create_session, post_auth_message_response, start_session, cancel_session.
// Responses: success, error, auth_message.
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

    // Tries to log in with a user name and password in one step.
    Q_INVOKABLE void login(const QString &username, const QString &password);
    // Sends the answer when PAM asks a visible question (a one-time code, for example).
    Q_INVOKABLE void respond(const QString &answer);
    Q_INVOKABLE void cancel();

signals:
    void busyChanged();
    void sessionCommandChanged();
    // PAM's "visible" question: the interface asks the user for an answer.
    void questionAsked(const QString &text);
    // A PAM information or error text, or a greetd error.
    void info(const QString &text);
    void loginFailed(const QString &reason);
    // greetd agreed to start the session; the login screen has to close.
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
