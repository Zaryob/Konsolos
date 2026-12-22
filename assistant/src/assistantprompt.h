// Pure helpers of the assistant: building the request for llama-server's
// OpenAI-compatible chat endpoint, parsing its answer and flagging risky
// commands. No I/O here, so everything is unit tested.
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace assistant {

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

// Keeps the last kMaxOutputLines lines, each at most kMaxLineChars long,
// and at most kMaxOutputChars in total.
QString trimOutput(const QString &output);

// JSON body for POST /v1/chat/completions. The answer is forced into
// {explanation, command, basis} with a JSON schema; Qwen3's thinking mode is off.
QByteArray buildChatRequest(const Context &context);

// Reads choices[0].message.content and the object inside it.
Answer parseChatResponse(const QByteArray &body);

// Commands that get a red warning: sudo, rm -rf, mkfs, dd of=, writes to
// block devices, recursive chmod/chown on /, fork bombs, curl | sh.
bool isDangerousCommand(const QString &command);

} // namespace assistant
