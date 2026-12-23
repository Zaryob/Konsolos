// The offline assistant ("Kâtip" in the UI): owns the llama-server lifecycle
// and turns terminal context into a suggestion.
//
// States: Unavailable (not installed) → Sleeping (no process) → Loading
// (unit started, waiting for /health) → Ready → Thinking → Ready … and back to
// Sleeping after the idle timeout. While a game runs, the battery is low or
// (temporarily) the CPU is hot, it is Blocked and the process is stopped.
#pragma once

#include "assistantprompt.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

class HttpTransport;

// Starts and stops the server process; systemd in production, a fake in tests.
class AssistantUnitControl
{
public:
    virtual ~AssistantUnitControl() = default;
    virtual void start() = 0;
    virtual void stop() = 0;
};

class Assistant : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString blockReason READ blockReason NOTIFY stateChanged)
    Q_PROPERTY(bool installed READ installed NOTIFY installedChanged)
    Q_PROPERTY(QString explanation READ explanation NOTIFY answerChanged)
    Q_PROPERTY(QString command READ command NOTIFY answerChanged)
    Q_PROPERTY(QString answerAction READ answerAction NOTIFY answerChanged)
    Q_PROPERTY(QString basis READ basis NOTIFY answerChanged)
    Q_PROPERTY(bool dangerous READ dangerous NOTIFY answerChanged)
    Q_PROPERTY(int responseMs READ responseMs NOTIFY answerChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QStringList history READ history NOTIFY historyChanged)

    // Inputs bound from QML.
    Q_PROPERTY(bool gameMode READ gameMode WRITE setGameMode NOTIFY inputsChanged)
    Q_PROPERTY(bool videoMode READ videoMode WRITE setVideoMode NOTIFY inputsChanged)
    Q_PROPERTY(int batteryPercent READ batteryPercent WRITE setBatteryPercent NOTIFY inputsChanged)
    Q_PROPERTY(bool charging READ charging WRITE setCharging NOTIFY inputsChanged)
    Q_PROPERTY(double cpuTemp READ cpuTemp WRITE setCpuTemp NOTIFY inputsChanged)
    Q_PROPERTY(int idleMinutes READ idleMinutes WRITE setIdleMinutes NOTIFY inputsChanged)

public:
    enum State { Unavailable, Sleeping, Loading, Ready, Thinking, Blocked };
    Q_ENUM(State)

    static constexpr int kLowBattery = 20;
    static constexpr double kHotCelsius = 75.0;
    static constexpr int kLoadTimeoutMs = 90000;
    static constexpr int kHotWaitMs = 60000;
    static constexpr int kMaxHistory = 20;

    explicit Assistant(QObject *parent = nullptr);
    ~Assistant() override;

    // Tests: a fake unit control and endpoint, and no install check.
    void setUnitControl(std::unique_ptr<AssistantUnitControl> control);
    void setEndpoint(const QString &endpoint);
    void setInstalledOverride(bool installed);
    void setPollInterval(int ms) { m_pollMs = ms; }
    void setIdleTimeout(int ms);

    State state() const { return m_state; }
    QString blockReason() const { return m_blockReason; }
    bool installed() const { return m_installed; }
    QString explanation() const { return m_answer.explanation; }
    QString command() const { return m_answer.command; }
    QString basis() const { return m_answer.basis; }
    bool dangerous() const { return m_dangerous; }
    int responseMs() const { return m_responseMs; }
    QString lastError() const { return m_lastError; }
    QStringList history() const { return m_history; }

    // What the command of the answer is for: "type" in the terminal, "open" a screen or "search".
    QString answerAction() const { return m_answerAction; }
    bool gameMode() const { return m_gameMode; }
    void setGameMode(bool on);
    bool videoMode() const { return m_videoMode; }
    void setVideoMode(bool on);
    int batteryPercent() const { return m_battery; }
    void setBatteryPercent(int p);
    bool charging() const { return m_charging; }
    void setCharging(bool c);
    double cpuTemp() const { return m_cpuTemp; }
    void setCpuTemp(double t);
    int idleMinutes() const { return m_idleMinutes; }
    void setIdleMinutes(int m);

    // context: question, language and lastCommand, exitCode, output, cwd (terminal) or
    // screen, finding, facts, commands (any other screen). With a task:
    //   choose: choices [{id, name, hint, title, about}] (name and hint are
    //           English, for the model); the command of the answer is the id
    //   search: nothing else; the command is the words to search for
    //   guide: app, lines; the basis is the line that the explanation comes from
    // Choose and search know many everyday words and then answer without the model.
    Q_INVOKABLE void ask(const QVariantMap &context);
    Q_INVOKABLE void cancel();
    // Forgets the last answer, so that another screen does not show it.
    Q_INVOKABLE void clearAnswer();
    // Stops the server now (it starts again on the next question).
    Q_INVOKABLE void sleep();
    Q_INVOKABLE void refreshInstalled();
    Q_INVOKABLE static bool isDangerous(const QString &command);

    // Default paths (also used by the konsolos-assistant script).
    static QString defaultEndpoint();
    static QString serverPath();
    static QString modelPath();

signals:
    void stateChanged();
    void installedChanged();
    void answerChanged();
    void lastErrorChanged();
    void historyChanged();
    void inputsChanged();

private:
    void setState(State s, const QString &reason = {});
    void setError(const QString &message);
    void updateBlock();
    void startServer();
    void poll();
    void sendPending();
    void onHttpFinished(int status, const QByteArray &body);
    void onHttpFailed(const QString &reason);
    void remember(const QString &question);
    void complete(assistant::Answer *answer, const assistant::Context &context, const QVariantList &choices) const;
    bool answerFromWords(const assistant::Context &context, const QVariantList &choices);
    void finishAnswer(const assistant::Answer &a);
    void setAnswerAction(assistant::Task task);

    std::unique_ptr<AssistantUnitControl> m_unit;
    QString m_answerAction = QStringLiteral("type");
    HttpTransport *m_http = nullptr;
    QTimer m_idle;
    QTimer m_pollTimer;
    QTimer m_hotTimer;
    QElapsedTimer m_loadClock;
    QElapsedTimer m_askClock;

    State m_state = Unavailable;
    QString m_blockReason;
    bool m_installed = false;
    bool m_installedOverride = false;
    bool m_hasOverride = false;
    bool m_unitRunning = false;
    bool m_requestInFlight = false;   // a chat request (not a health poll) is out
    bool m_hasPending = false;
    assistant::Context m_pending;
    QVariantList m_choices;    // of the pending question
    assistant::Answer m_answer;
    bool m_dangerous = false;
    int m_responseMs = 0;
    QString m_lastError;
    QStringList m_history;
    int m_pollMs = 300;

    bool m_gameMode = false;
    bool m_videoMode = false;
    int m_battery = -1;
    bool m_charging = false;
    double m_cpuTemp = 0;
    int m_idleMinutes = 5;
};
