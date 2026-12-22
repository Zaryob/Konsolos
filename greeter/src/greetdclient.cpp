#include "greetdclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <cstring>

GreetdClient::GreetdClient(QObject *parent)
    : QObject(parent)
{
    const QString cmd = qEnvironmentVariable("KONSOLOS_SESSION_CMD", QStringLiteral("/usr/bin/konsolos-session"));
    m_sessionCommand = cmd.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    connect(&m_socket, &QLocalSocket::readyRead, this, &GreetdClient::onReadyRead);
    connect(&m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
        if (m_state != State::Idle)
            fail(tr("greetd bağlantısı koptu: %1").arg(m_socket.errorString()));
    });
}

bool GreetdClient::available() const
{
    return qEnvironmentVariableIsSet("GREETD_SOCK");
}

void GreetdClient::setSessionCommand(const QStringList &cmd)
{
    if (cmd == m_sessionCommand)
        return;
    m_sessionCommand = cmd;
    emit sessionCommandChanged();
}

void GreetdClient::setState(State s)
{
    const bool wasBusy = busy();
    m_state = s;
    if (wasBusy != busy())
        emit busyChanged();
}

bool GreetdClient::ensureConnected()
{
    if (m_socket.state() == QLocalSocket::ConnectedState)
        return true;
    const QString path = qEnvironmentVariable("GREETD_SOCK");
    if (path.isEmpty()) {
        emit loginFailed(tr("GREETD_SOCK tanımlı değil; giriş ekranı greetd altında çalışmıyor."));
        return false;
    }
    m_socket.connectToServer(path);
    if (!m_socket.waitForConnected(2000)) {
        emit loginFailed(tr("greetd'ye bağlanılamadı: %1").arg(m_socket.errorString()));
        return false;
    }
    return true;
}

void GreetdClient::send(const QJsonObject &msg)
{
    const QByteArray payload = QJsonDocument(msg).toJson(QJsonDocument::Compact);
    const quint32 len = quint32(payload.size());
    char header[4];
    std::memcpy(header, &len, 4); // native byte order
    m_socket.write(header, 4);
    m_socket.write(payload);
    m_socket.flush();
}

void GreetdClient::login(const QString &username, const QString &password)
{
    if (busy() || username.isEmpty())
        return;
    if (!ensureConnected())
        return;
    m_password = password;
    m_passwordUsed = false;
    setState(State::Creating);
    send({{QStringLiteral("type"), QStringLiteral("create_session")},
          {QStringLiteral("username"), username}});
}

void GreetdClient::respond(const QString &answer)
{
    if (m_state != State::Authenticating)
        return;
    send({{QStringLiteral("type"), QStringLiteral("post_auth_message_response")},
          {QStringLiteral("response"), answer}});
}

void GreetdClient::cancel()
{
    if (m_state == State::Idle)
        return;
    setState(State::Cancelling);
    send({{QStringLiteral("type"), QStringLiteral("cancel_session")}});
}

void GreetdClient::onReadyRead()
{
    m_buffer += m_socket.readAll();
    while (m_buffer.size() >= 4) {
        quint32 len = 0;
        std::memcpy(&len, m_buffer.constData(), 4);
        if (quint32(m_buffer.size()) < 4 + len)
            return;
        const QByteArray payload = m_buffer.mid(4, int(len));
        m_buffer.remove(0, 4 + int(len));
        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        if (doc.isObject())
            handle(doc.object());
    }
}

void GreetdClient::handle(const QJsonObject &msg)
{
    const QString type = msg.value(QStringLiteral("type")).toString();

    if (type == QLatin1String("auth_message")) {
        setState(State::Authenticating);
        const QString kind = msg.value(QStringLiteral("auth_message_type")).toString();
        const QString text = msg.value(QStringLiteral("auth_message")).toString();
        if (kind == QLatin1String("secret") && !m_passwordUsed) {
            m_passwordUsed = true;
            respond(m_password);
            m_password.fill(QLatin1Char('\0'));
            m_password.clear();
        } else if (kind == QLatin1String("visible") || kind == QLatin1String("secret")) {
            emit questionAsked(text);
        } else {
            // info / error: needs no answer from the user, but greetd expects a response.
            emit info(text);
            send({{QStringLiteral("type"), QStringLiteral("post_auth_message_response")}});
        }
        return;
    }

    if (type == QLatin1String("success")) {
        switch (m_state) {
        case State::Creating:
        case State::Authenticating: {
            setState(State::Starting);
            QJsonArray cmd;
            for (const QString &part : m_sessionCommand)
                cmd.append(part);
            QJsonArray env;
            env.append(QStringLiteral("XDG_SESSION_TYPE=wayland"));
            env.append(QStringLiteral("XDG_CURRENT_DESKTOP=konsolos"));
            // The layout chosen on the login screen is handed over to the session (konsolos-session
            // only fills in undefined variables, so it is given explicitly here).
            const QString layout = qEnvironmentVariable("XKB_DEFAULT_LAYOUT").trimmed();
            if (!layout.isEmpty())
                env.append(QStringLiteral("XKB_DEFAULT_LAYOUT=") + layout);
            const QString variant = qEnvironmentVariable("XKB_DEFAULT_VARIANT").trimmed();
            if (!variant.isEmpty())
                env.append(QStringLiteral("XKB_DEFAULT_VARIANT=") + variant);
            send({{QStringLiteral("type"), QStringLiteral("start_session")},
                  {QStringLiteral("cmd"), cmd},
                  {QStringLiteral("env"), env}});
            break;
        }
        case State::Starting:
            setState(State::Idle);
            emit sessionStarted();
            break;
        case State::Cancelling:
        case State::Idle:
            setState(State::Idle);
            break;
        }
        return;
    }

    if (type == QLatin1String("error")) {
        const QString kind = msg.value(QStringLiteral("error_type")).toString();
        const QString desc = msg.value(QStringLiteral("description")).toString();
        const bool wasCancelling = m_state == State::Cancelling;
        // Clean up the unfinished session, then allow another attempt.
        if (!wasCancelling && m_state != State::Idle) {
            setState(State::Cancelling);
            send({{QStringLiteral("type"), QStringLiteral("cancel_session")}});
        }
        if (kind == QLatin1String("auth_error"))
            emit loginFailed(tr("Kullanıcı adı ya da parola yanlış."));
        else if (!wasCancelling)
            emit loginFailed(desc.isEmpty() ? tr("Giriş başarısız.") : desc);
        if (wasCancelling)
            setState(State::Idle);
        return;
    }
}

void GreetdClient::fail(const QString &reason)
{
    setState(State::Idle);
    m_buffer.clear();
    emit loginFailed(reason);
}
