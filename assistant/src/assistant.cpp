#include "assistant.h"

#include "httptransport.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <unistd.h>

namespace {

const char kUnit[] = "konsolos-assistant.service";

class SystemdUnitControl : public AssistantUnitControl
{
public:
    void start() override { run(QStringLiteral("start")); }
    void stop() override { run(QStringLiteral("stop")); }

private:
    static void run(const QString &verb)
    {
        // --no-block: the shell's UI thread never waits for systemd.
        QProcess::startDetached(QStringLiteral("systemctl"),
                                {QStringLiteral("--user"), QStringLiteral("--no-block"), verb,
                                 QString::fromLatin1(kUnit)});
    }
};

QString dataDir()
{
    const QByteArray env = qgetenv("KONSOLOS_ASSISTANT_DIR");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    return QDir::homePath() + QStringLiteral("/.local/share/konsolos/assistant");
}

} // namespace

Assistant::Assistant(QObject *parent)
    : QObject(parent)
    , m_unit(std::make_unique<SystemdUnitControl>())
    , m_http(new HttpTransport(this))
{
    m_http->setEndpoint(defaultEndpoint());
    connect(m_http, &HttpTransport::finished, this, &Assistant::onHttpFinished);
    connect(m_http, &HttpTransport::failed, this, &Assistant::onHttpFailed);

    m_idle.setSingleShot(true);
    m_idle.setInterval(m_idleMinutes * 60000);
    connect(&m_idle, &QTimer::timeout, this, &Assistant::sleep);

    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &Assistant::poll);

    m_hotTimer.setSingleShot(true);
    connect(&m_hotTimer, &QTimer::timeout, this, &Assistant::sendPending);

    refreshInstalled();
}

Assistant::~Assistant()
{
    // The process must not outlive the shell.
    if (m_unitRunning && m_unit)
        m_unit->stop();
}

void Assistant::setUnitControl(std::unique_ptr<AssistantUnitControl> control)
{
    m_unit = std::move(control);
}

void Assistant::setEndpoint(const QString &endpoint)
{
    m_http->setEndpoint(endpoint);
}

void Assistant::setInstalledOverride(bool installed)
{
    m_hasOverride = true;
    m_installedOverride = installed;
    refreshInstalled();
}

void Assistant::setIdleTimeout(int ms)
{
    m_idle.setInterval(ms);
}

QString Assistant::defaultEndpoint()
{
    const QByteArray env = qgetenv("KONSOLOS_ASSISTANT_ENDPOINT");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    // Must match --host in konsolos-assistant.service (%t = XDG_RUNTIME_DIR).
    QString runtime = QString::fromLocal8Bit(qgetenv("XDG_RUNTIME_DIR"));
    if (runtime.isEmpty())
        runtime = QStringLiteral("/run/user/%1").arg(::getuid());
    return QStringLiteral("unix:") + runtime + QStringLiteral("/konsolos/assistant.sock");
}

QString Assistant::serverPath()
{
    return dataDir() + QStringLiteral("/bin/llama-server");
}

QString Assistant::modelPath()
{
    return dataDir() + QStringLiteral("/models/default.gguf");
}

bool Assistant::isDangerous(const QString &command)
{
    return assistant::isDangerousCommand(command);
}

void Assistant::refreshInstalled()
{
    const bool now = m_hasOverride ? m_installedOverride
                                   : QFileInfo(serverPath()).isExecutable() && QFileInfo::exists(modelPath());
    if (now != m_installed) {
        m_installed = now;
        emit installedChanged();
    }
    if (!m_installed)
        setState(Unavailable);
    else if (m_state == Unavailable)
        setState(Sleeping);
    updateBlock();
}

void Assistant::setState(State s, const QString &reason)
{
    if (s == m_state && reason == m_blockReason)
        return;
    m_state = s;
    m_blockReason = reason;
    emit stateChanged();
}

void Assistant::setError(const QString &message)
{
    if (m_lastError == message)
        return;
    m_lastError = message;
    emit lastErrorChanged();
}

void Assistant::updateBlock()
{
    QString reason;
    if (m_gameMode)
        reason = QStringLiteral("game");
    else if (m_videoMode)
        reason = QStringLiteral("video");
    else if (m_battery >= 0 && m_battery < kLowBattery && !m_charging)
        reason = QStringLiteral("battery");

    if (!reason.isEmpty()) {
        if (!m_installed)
            return;
        // A game or a low battery wins over everything: the process goes away.
        m_http->abort();
        m_requestInFlight = false;
        m_hasPending = false;
        m_pollTimer.stop();
        m_hotTimer.stop();
        m_idle.stop();
        if (m_unitRunning) {
            m_unit->stop();
            m_unitRunning = false;
        }
        setState(Blocked, reason);
        return;
    }
    if (m_state == Blocked && m_blockReason != QLatin1String("hot")) {
        // It does not start again by itself: the next question starts it.
        setState(m_installed ? Sleeping : Unavailable);
    }
}

void Assistant::setGameMode(bool on)
{
    if (m_gameMode == on)
        return;
    m_gameMode = on;
    emit inputsChanged();
    updateBlock();
}

void Assistant::setVideoMode(bool on)
{
    if (m_videoMode == on)
        return;
    m_videoMode = on;
    emit inputsChanged();
    updateBlock();
}

void Assistant::setBatteryPercent(int p)
{
    if (m_battery == p)
        return;
    m_battery = p;
    emit inputsChanged();
    updateBlock();
}

void Assistant::setCharging(bool c)
{
    if (m_charging == c)
        return;
    m_charging = c;
    emit inputsChanged();
    updateBlock();
}

void Assistant::setCpuTemp(double t)
{
    if (qFuzzyCompare(m_cpuTemp, t))
        return;
    m_cpuTemp = t;
    emit inputsChanged();
}

void Assistant::setIdleMinutes(int m)
{
    m = qBound(1, m, 60);
    if (m_idleMinutes == m)
        return;
    m_idleMinutes = m;
    m_idle.setInterval(m * 60000);
    emit inputsChanged();
}

void Assistant::ask(const QVariantMap &context)
{
    if (!m_installed) {
        setError(tr("Kâtip kurulu değil: konsolos-assistant install"));
        return;
    }
    if (m_state == Blocked && m_blockReason == QLatin1String("game")) {
        setError(tr("Kâtip oyun bitince açılır"));
        return;
    }
    if (m_state == Blocked && m_blockReason == QLatin1String("battery")) {
        setError(tr("Pil azken Kâtip kapalı"));
        return;
    }
    if (m_state == Blocked && m_blockReason == QLatin1String("video")) {
        setError(tr("Video oynarken Kâtip kapalı"));
        return;
    }

    assistant::Context c;
    c.question = context.value(QStringLiteral("question")).toString();
    c.lastCommand = context.value(QStringLiteral("lastCommand")).toString();
    c.exitCode = context.value(QStringLiteral("exitCode")).toInt();
    c.output = context.value(QStringLiteral("output")).toString();
    c.cwd = context.value(QStringLiteral("cwd")).toString();
    c.screen = context.value(QStringLiteral("screen")).toString();
    c.finding = context.value(QStringLiteral("finding")).toString();
    c.facts = context.value(QStringLiteral("facts")).toString();
    c.commands = context.value(QStringLiteral("commands")).toStringList();
    const QString lang = context.value(QStringLiteral("language")).toString();
    if (!lang.isEmpty())
        c.language = lang;

    m_pending = c;
    m_hasPending = true;
    setError(QString());
    m_askClock.restart();

    const QString q = c.question.trimmed();
    if (!q.isEmpty()) {
        m_history.removeAll(q);
        m_history.prepend(q);
        while (m_history.size() > kMaxHistory)
            m_history.removeLast();
        emit historyChanged();
    }

    if (!m_unitRunning) {
        startServer();
        return;
    }
    if (m_state == Loading)
        return;   // sent once /health says ready
    if (m_requestInFlight)
        m_http->abort();
    m_requestInFlight = false;
    sendPending();
}

void Assistant::cancel()
{
    m_hasPending = false;
    m_hotTimer.stop();
    if (m_requestInFlight) {
        m_http->abort();
        m_requestInFlight = false;
        setState(Ready);
        m_idle.start();
    }
}

void Assistant::clearAnswer()
{
    m_answer = {};
    m_dangerous = false;
    setError(QString());
    emit answerChanged();
}

void Assistant::sleep()
{
    m_http->abort();
    m_requestInFlight = false;
    m_hasPending = false;
    m_pollTimer.stop();
    m_hotTimer.stop();
    m_idle.stop();
    if (m_unitRunning) {
        m_unit->stop();
        m_unitRunning = false;
    }
    if (m_state != Blocked && m_state != Unavailable)
        setState(Sleeping);
}

void Assistant::startServer()
{
    m_unit->start();
    m_unitRunning = true;
    m_loadClock.restart();
    setState(Loading);
    m_pollTimer.start(m_pollMs);
}

void Assistant::poll()
{
    if (m_state != Loading || m_requestInFlight)
        return;
    m_http->request("GET", "/health", {}, 2000);
}

void Assistant::sendPending()
{
    if (!m_hasPending || !m_unitRunning)
        return;
    // Hot CPU: wait a little instead of pushing it into throttling.
    if (m_cpuTemp >= kHotCelsius) {
        if (m_askClock.elapsed() > kHotWaitMs) {
            m_hasPending = false;
            setError(tr("İşlemci çok sıcak; Kâtip bekledi, yanıt vermedi"));
            setState(Ready);
            m_idle.start();
            return;
        }
        setState(Blocked, QStringLiteral("hot"));
        m_hotTimer.start(2000);
        return;
    }
    m_requestInFlight = true;
    m_idle.stop();
    setState(Thinking);
    m_http->request("POST", "/v1/chat/completions", assistant::buildChatRequest(m_pending), 120000);
}

void Assistant::onHttpFinished(int status, const QByteArray &body)
{
    if (m_requestInFlight) {
        m_requestInFlight = false;
        m_hasPending = false;
        assistant::Answer a = assistant::parseChatResponse(body);
        // The schema already limits the commands; this holds even if a server ignores it.
        if (!m_pending.screen.isEmpty() && !m_pending.commands.contains(a.command))
            a.command.clear();
        if (status != 200 || !a.ok) {
            setError(tr("Kâtip yanıtı okunamadı: %1").arg(a.error.isEmpty() ? QString::number(status) : a.error));
            setState(Ready);
            m_idle.start();
            return;
        }
        finishAnswer(a);
        return;
    }

    // Health poll while loading.
    if (m_state != Loading)
        return;
    if (status == 200) {
        setState(Ready);
        if (m_hasPending)
            sendPending();
        else
            m_idle.start();
        return;
    }
    onHttpFailed(QStringLiteral("loading"));
}

void Assistant::onHttpFailed(const QString &reason)
{
    if (m_requestInFlight) {
        m_requestInFlight = false;
        m_hasPending = false;
        setError(tr("Kâtip yanıt vermedi: %1").arg(reason));
        setState(Ready);
        m_idle.start();
        return;
    }
    if (m_state != Loading)
        return;
    if (m_loadClock.elapsed() > kLoadTimeoutMs) {
        m_hasPending = false;
        setError(tr("Kâtip açılamadı"));
        sleep();
        return;
    }
    m_pollTimer.start(m_pollMs);
}

void Assistant::finishAnswer(const assistant::Answer &a)
{
    m_answer = a;
    m_dangerous = assistant::isDangerousCommand(a.command);
    m_responseMs = int(m_askClock.elapsed());
    emit answerChanged();
    setState(Ready);
    m_idle.start();
}
