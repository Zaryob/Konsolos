#include "assistant.h"

#include "httptransport.h"
#include "intent.h"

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

void Assistant::remember(const QString &question)
{
    const QString q = question.trimmed();
    if (q.isEmpty())
        return;
    m_history.removeAll(q);
    m_history.prepend(q);
    while (m_history.size() > kMaxHistory)
        m_history.removeLast();
    emit historyChanged();
}

// The part of the answer that the model does not write.
void Assistant::complete(assistant::Answer *answer, const assistant::Context &context, const QVariantList &choices) const
{
    switch (context.task) {
    case assistant::Task::Choose:
        for (const QVariant &choice : choices) {
            const QVariantMap map = choice.toMap();
            if (map.value(QStringLiteral("name")).toString() == answer->command) {
                answer->command = map.value(QStringLiteral("id")).toString();
                answer->explanation = map.value(QStringLiteral("about")).toString();
                return;
            }
        }
        return;
    case assistant::Task::Search:
        answer->explanation = answer->command.isEmpty()
            ? tr("Buna uygun bir arama sözü bulamadım. Başka sözlerle yazın.")
            : tr("Paketlerin açıklamaları İngilizcedir. Şu sözle arayın:");
        return;
    case assistant::Task::Guide:
        return;
    case assistant::Task::Explain:
    case assistant::Task::Free:
    case assistant::Task::HowTo:
    case assistant::Task::Diagnose:
        return;
    }
}

bool Assistant::answerFromWords(const assistant::Context &context, const QVariantList &choices)
{
    assistant::Answer answer;
    // "hello" may still be the name of a package.
    if (context.task != assistant::Task::Search) {
        switch (assistant::talkIn(context.question)) {
        case assistant::Talk::Greeting:
            answer.explanation = tr("Merhaba! Bu ekranla ilgili bir şey sorun ya da merak ettiğiniz bir sözü yazın: \"DNS nedir\" gibi.");
            break;
        case assistant::Talk::Thanks:
            answer.explanation = tr("Rica ederim.");
            break;
        case assistant::Talk::Who:
            answer.explanation = tr("Ben Kâtip: bu cihazda, internetsiz çalışan küçük bir yardımcıyım. Ekrandaki sorunu açıklar, komut öneririm.");
            break;
        case assistant::Talk::Current:
            answer.explanation = tr("İnternete bağlanmıyorum; hava durumu ve haber gibi güncel şeyleri bilemem.");
            break;
        case assistant::Talk::None:
            break;
        }
    }
    const bool talk = !answer.explanation.isEmpty();
    if (talk) {
        // Answered already.
    } else if (context.task == assistant::Task::Search) {
        answer.command = assistant::searchWordsFor(context.question);
    } else if (context.task == assistant::Task::Choose) {
        const QString id = assistant::screenFor(context.question);
        for (const QVariant &choice : choices) {
            const QVariantMap map = choice.toMap();
            const QString name = map.value(QStringLiteral("name")).toString();
            const bool named = assistant::mentions(context.question, map.value(QStringLiteral("title")).toString());
            // The name of an app says more than any other word.
            if (named || (answer.command.isEmpty() && map.value(QStringLiteral("id")).toString() == id))
                answer.command = name;
            if (named)
                break;
        }
    }
    if (!talk && answer.command.isEmpty())
        return false;

    cancel();
    if (!talk)
        complete(&answer, context, choices);
    setAnswerAction(talk ? assistant::Task::Explain : context.task);
    m_answer = answer;
    m_dangerous = false;
    m_responseMs = 0;
    setError(QString());
    remember(context.question);
    emit answerChanged();
    return true;
}

void Assistant::ask(const QVariantMap &context)
{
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

    const QString task = context.value(QStringLiteral("task")).toString();
    const QVariantList choices = context.value(QStringLiteral("choices")).toList();
    if (task == QLatin1String("choose")) {
        c.task = assistant::Task::Choose;
        for (const QVariant &choice : choices) {
            const QVariantMap map = choice.toMap();
            c.choices.append({map.value(QStringLiteral("name")).toString(), map.value(QStringLiteral("hint")).toString()});
        }
    } else if (task == QLatin1String("search")) {
        c.task = assistant::Task::Search;
    } else if (task == QLatin1String("guide")) {
        c.task = assistant::Task::Guide;
        c.app = context.value(QStringLiteral("app")).toString();
        c.lines = context.value(QStringLiteral("lines")).toStringList();
    }
    if (answerFromWords(c, choices))
        return;
    c.language = assistant::languageOf(c.question, c.language);
    // Not about the screen: something to do on the computer, or anything else.
    const assistant::Task other = assistant::aboutDevice(c.question) ? assistant::Task::HowTo : assistant::Task::Free;
    if (c.task != assistant::Task::Search && assistant::asksMeaning(c.question))
        c.task = assistant::Task::Explain;
    else if (c.task == assistant::Task::Diagnose && c.screen.isEmpty() && assistant::asksHow(c.question, c.exitCode))
        c.task = other;

    // The words above know the screens; a question that none of them fits is not about one.
    if (c.task == assistant::Task::Choose && assistant::isQuestion(c.question))
        c.task = other;
    if (c.task == assistant::Task::Diagnose && !c.screen.isEmpty() && !c.question.trimmed().isEmpty()
        && !assistant::aboutDevice(c.question))
        c.task = other;
    if (c.task == assistant::Task::Diagnose && !c.screen.isEmpty() && assistant::asksToDo(c.question))
        c.task = assistant::Task::HowTo;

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

    m_pending = c;
    m_choices = choices;
    m_hasPending = true;
    setError(QString());
    m_askClock.restart();

    remember(c.question);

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

void Assistant::setAnswerAction(assistant::Task task)
{
    m_answerAction = task == assistant::Task::Choose ? QStringLiteral("open")
        : task == assistant::Task::Search ? QStringLiteral("search") : QStringLiteral("type");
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
        if (status != 200 || !a.ok) {
            setError(tr("Kâtip yanıtı okunamadı: %1").arg(a.error.isEmpty() ? QString::number(status) : a.error));
            setState(Ready);
            m_idle.start();
            return;
        }
        assistant::restrictAnswer(m_pending, &a);
        if (assistant::hasNoAnswer(m_pending, a)) {
            // Not about a screen: the question itself, without anything around it.
            m_pending.task = assistant::aboutDevice(m_pending.question) ? assistant::Task::HowTo : assistant::Task::Free;
            m_hasPending = true;
            sendPending();
            return;
        }
        complete(&a, m_pending, m_choices);
        setAnswerAction(m_pending.task);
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
