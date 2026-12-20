#include "pamauth.h"

#include <QByteArray>
#include <QThread>

#include <pwd.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>

#if defined(PT35_HAVE_PAM)
#include <security/pam_appl.h>
#endif

namespace {

// Parola kopyasını bellekte sıfırlar; detach() paylaşılan tamponu korur.
void wipe(QByteArray &data)
{
    if (data.isEmpty())
        return;
    data.detach();
    std::memset(data.data(), 0, static_cast<size_t>(data.size()));
}

QByteArray currentUserName()
{
    const struct passwd *pw = ::getpwuid(::getuid());
    if (!pw || !pw->pw_name || !*pw->pw_name)
        return QByteArray();
    return QByteArray(pw->pw_name);
}

#if defined(PT35_HAVE_PAM)

constexpr char kPamService[] = "pt35-lock";

struct ConversationData {
    QByteArray user;
    QByteArray password;
};

void freeReplies(struct pam_response *replies, int count)
{
    if (!replies)
        return;
    for (int i = 0; i < count; ++i) {
        if (replies[i].resp) {
            std::memset(replies[i].resp, 0, std::strlen(replies[i].resp));
            std::free(replies[i].resp);
        }
    }
    std::free(replies);
}

char *copyString(const QByteArray &text)
{
    const size_t size = static_cast<size_t>(text.size());
    auto *copy = static_cast<char *>(std::malloc(size + 1));
    if (!copy)
        return nullptr;
    if (size > 0)
        std::memcpy(copy, text.constData(), size);
    copy[size] = '\0';
    return copy;
}

// pam_unix istemleri: ECHO_OFF parolayı, ECHO_ON kullanıcı adını ister.
int conversation(int numMsg, const struct pam_message **msg,
                 struct pam_response **resp, void *data)
{
    if (numMsg <= 0 || !msg || !resp || !data)
        return PAM_CONV_ERR;

    auto *ctx = static_cast<ConversationData *>(data);
    auto *replies = static_cast<struct pam_response *>(
        std::calloc(static_cast<size_t>(numMsg), sizeof(struct pam_response)));
    if (!replies)
        return PAM_BUF_ERR;

    for (int i = 0; i < numMsg; ++i) {
        const struct pam_message *m = msg[i];
        const QByteArray *answer = nullptr;
        if (m) {
            switch (m->msg_style) {
            case PAM_PROMPT_ECHO_OFF:
                answer = &ctx->password;
                break;
            case PAM_PROMPT_ECHO_ON:
                answer = &ctx->user;
                break;
            case PAM_ERROR_MSG:
            case PAM_TEXT_INFO:
                break;
            default:
                freeReplies(replies, numMsg);
                return PAM_CONV_ERR;
            }
        }
        if (answer) {
            replies[i].resp = copyString(*answer);
            if (!replies[i].resp) {
                freeReplies(replies, numMsg);
                return PAM_BUF_ERR;
            }
        }
    }

    *resp = replies;
    return PAM_SUCCESS;
}

#endif // PT35_HAVE_PAM

} // namespace

namespace pt35 {

class PamWorker : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

public slots:
    void run(QByteArray password);

private:
#if defined(PT35_HAVE_PAM)
    bool verifyWithPam(const QByteArray &user, const QByteArray &password, QString &error);
#endif

signals:
    void done(bool ok, const QString &message);
};

#if defined(PT35_HAVE_PAM)

bool PamWorker::verifyWithPam(const QByteArray &user, const QByteArray &password, QString &error)
{
    ConversationData ctx;
    ctx.user = user;
    ctx.password = password;

    struct pam_conv conv = { &conversation, &ctx };
    pam_handle_t *handle = nullptr;
    int rc = ::pam_start(kPamService, user.constData(), &conv, &handle);
    if (rc != PAM_SUCCESS) {
        //: %1 = PAM hata metni
        error = tr("PAM başlatılamadı: %1")
                    .arg(QString::fromLocal8Bit(::pam_strerror(handle, rc)));
        if (handle)
            ::pam_end(handle, rc);
        wipe(ctx.password);
        return false;
    }

    rc = ::pam_authenticate(handle, 0);
    if (rc == PAM_SUCCESS)
        rc = ::pam_acct_mgmt(handle, 0);

    const QString detail = QString::fromLocal8Bit(::pam_strerror(handle, rc));
    ::pam_end(handle, rc);
    wipe(ctx.password);

    if (rc == PAM_SUCCESS)
        return true;

    if (rc == PAM_AUTH_ERR || rc == PAM_PERM_DENIED || rc == PAM_MAXTRIES)
        error = tr("Parola yanlış");
    else
        //: %1 = PAM hata metni
        error = tr("Kimlik doğrulama başarısız: %1").arg(detail);
    return false;
}

#endif // PT35_HAVE_PAM

void PamWorker::run(QByteArray password)
{
    bool ok = false;
    QString message;

#if defined(KONSOLOS_SHELL_TESTING)
    QByteArray fake = qgetenv("PT35_LOCK_FAKE_PASSWORD");
    if (!fake.isEmpty()) {
        ok = (password == fake);
        if (!ok)
            message = tr("Parola yanlış");
        wipe(fake);
        wipe(password);
        emit done(ok, message);
        return;
    }
#endif

    const QByteArray user = currentUserName();
    if (user.isEmpty()) {
        message = tr("Kullanıcı adı bulunamadı");
    } else if (password.contains('\0')) {
        message = tr("Geçersiz parola");
    } else {
#if defined(PT35_HAVE_PAM)
        ok = verifyWithPam(user, password, message);
#else
        message = tr("PAM yok");
#endif
    }

    wipe(password);
    emit done(ok, ok ? QString() : message);
}

} // namespace pt35

PamAuth::PamAuth(QObject *parent)
    : QObject(parent)
{
    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("pt35-pam"));

    auto *worker = new pt35::PamWorker;
    worker->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(worker, &pt35::PamWorker::done, this, &PamAuth::handleResult);
    m_worker = worker;

    m_thread->start();
}

PamAuth::~PamAuth()
{
    if (!m_thread)
        return;
    m_thread->quit();
    m_thread->wait();
}

void PamAuth::authenticate(const QString &password)
{
    if (m_busy || !m_worker)
        return;

    QByteArray secret = password.toUtf8();
    if (secret.contains('\0')) {
        wipe(secret);
        emit failed(tr("Geçersiz parola"));
        return;
    }

    setBusy(true);
    QMetaObject::invokeMethod(m_worker, "run", Qt::QueuedConnection,
                              Q_ARG(QByteArray, secret));
    wipe(secret);
}

void PamAuth::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void PamAuth::handleResult(bool ok, const QString &message)
{
    setBusy(false);
    if (ok)
        emit succeeded();
    else
        emit failed(message);
}

#include "pamauth.moc"
