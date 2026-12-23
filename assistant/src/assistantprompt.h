// Pure helpers of the assistant: building the request for llama-server's
// OpenAI-compatible chat endpoint, parsing its answer and flagging risky
// commands. No I/O here, so everything is unit tested.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace assistant {

// A small model does one narrow thing well, so each kind of question has its own instructions
// and its own schema.
enum class Task {
    Diagnose,    // the terminal or a screen: explanation and command
    Choose,      // which of the screens does what the user wants; the command is its name
    Search,      // English search words for a program; the command is these words
    Free,        // general knowledge or talk, asked without anything about the screen
    HowTo,       // how something is done on the computer: explanation and command
    Explain,     // what a word means: explanation only, nothing about the device
    Guide,       // about an app: the basis is the line of its guide with the answer
};

// Something the user can choose: a screen of the device.
struct Choice {
    QString name;     // for the model, in English
    QString about;    // for the model, in English
};

struct Context {
    QString question;      // what the user typed; may be empty for "explain the last error"
    QString lastCommand;   // last command line in the terminal
    int exitCode = 0;      // its exit code
    QString output;        // its output (already cut to the last lines)
    QString cwd;           // working directory, shown to the model as-is
    QString language = QStringLiteral("en");   // answer language (ISO code)
    // For a question about a screen instead of the terminal:
    QString screen;        // "Network screen"; empty for the terminal
    QString finding;       // the diagnosis the panel already shows
    QString facts;         // the values behind it
    QStringList commands;  // the only commands the answer may contain
    Task task = Task::Diagnose;
    QList<Choice> choices; // Choose
    QString app;           // Guide: the name of the app
    QStringList lines;     // Guide: what is known about it
};

struct Answer {
    bool ok = false;
    QString explanation;
    QString command;
    QString basis;
    QString error;         // set when ok is false
};

// Limits applied to the terminal context before it is sent.
constexpr int kMaxOutputLines = 40;
constexpr int kMaxLineChars = 200;
constexpr int kMaxOutputChars = 4000;
constexpr int kMaxTokens = 160;
constexpr int kMaxSearchChars = 30;
constexpr int kMaxFreeChars = 240;

// Keeps the last kMaxOutputLines lines, each at most kMaxLineChars long,
// and at most kMaxOutputChars in total.
QString trimOutput(const QString &output);

// JSON body for POST /v1/chat/completions. The answer is forced into
// {explanation, command, basis} with a JSON schema; Qwen3's thinking mode is off.
QByteArray buildChatRequest(const Context &context);

// Reads choices[0].message.content and the object inside it.
Answer parseChatResponse(const QByteArray &body);

// Holds the answer to what the task allows, even if the server ignored the schema: a choice or
// a line that does not exist is emptied, and with it the explanation, which is then made up.
void restrictAnswer(const Context &context, Answer *answer);

// The screens, the guide or the facts of the screen have no answer to the question.
bool hasNoAnswer(const Context &context, const Answer &answer);

// Commands that get a red warning: sudo, rm -rf, mkfs, dd of=, writes to
// block devices, recursive chmod/chown on /, fork bombs, curl | sh.
bool isDangerousCommand(const QString &command);

} // namespace assistant
