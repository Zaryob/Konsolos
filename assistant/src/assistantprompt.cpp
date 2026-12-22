#include "assistantprompt.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace assistant {

namespace {

QString languageName(const QString &code)
{
    // The languages the interface comes in; English for everything else.
    if (code.startsWith(QLatin1String("tr")))
        return QStringLiteral("Turkish");
    return QStringLiteral("English");
}

QString systemPrompt(const QString &language)
{
    // Kept short: a 1.7B model follows a few clear rules better than many.
    // Tested on the device with Qwen3 1.7B (Turkish answers, sudo for apt).
    return QStringLiteral(
        "You are Katip, a small offline helper in a Linux terminal on a Raspberry Pi 5 "
        "with Debian. You suggest one shell command, explain the last error, or "
        "summarise a command's help. You never run commands. Reply with JSON: "
        "\"explanation\" (at most two short sentences, in %1), \"command\" (one "
        "command line or \"\"), \"basis\" (a few words: what you relied on). "
        "Commands that need root, like apt install, start with sudo. Do not invent "
        "options; if unsure, say so and leave command empty.")
        .arg(languageName(language));
}

// About a screen the model only explains: the diagnosis comes from ScreenReport and the
// commands from a fixed list. Left to itself the 1.7B model invents options, some of them
// harmful (seen on the device: ssh-keygen over the user's key).
QString screenPrompt(const Context &c)
{
    return QStringLiteral(
        "You are Katip, a small offline helper on a Raspberry Pi 5 handheld with Debian. "
        "The user is on the %1. The facts were read from the device just now and the finding "
        "is correct. Answer the question in %2, in one or two short sentences, in plain words. "
        "Use only the facts and the finding, add no other causes. If they do not answer the "
        "question, say that you cannot tell from this screen. Reply with JSON: \"explanation\" "
        "and \"command\" (one of the listed commands if it helps, otherwise \"\").")
        .arg(c.screen, languageName(c.language));
}

QString userPrompt(const Context &c)
{
    QString text;
    if (!c.screen.isEmpty()) {
        text = QStringLiteral("Finding: %1\nFacts:\n%2\n\n").arg(c.finding, trimOutput(c.facts));
        if (!c.commands.isEmpty())
            text += QStringLiteral("Commands:\n%1\n\n").arg(c.commands.join(QLatin1Char('\n')));
    }
    if (!c.lastCommand.isEmpty() || !c.output.isEmpty()) {
        text += QStringLiteral("Working directory: %1\n").arg(c.cwd.isEmpty() ? QStringLiteral("?") : c.cwd);
        text += QStringLiteral("Last command: %1\n").arg(c.lastCommand.isEmpty() ? QStringLiteral("?") : c.lastCommand);
        text += QStringLiteral("Exit code: %1\n").arg(c.exitCode);
        text += QStringLiteral("Output:\n%1\n\n").arg(trimOutput(c.output));
    }
    const QString q = c.question.trimmed();
    text += q.isEmpty() ? QStringLiteral("Explain the last error and how to fix it.") : q;
    // Repeated at the end: the small model otherwise drifts into English.
    text += QStringLiteral("\n\nAnswer in %1.").arg(languageName(c.language));
    // Said in the language itself as well, which holds the model to it more often.
    if (languageName(c.language) == QLatin1String("Turkish"))
        text += QStringLiteral(" Yanıtı Türkçe yaz.");
    return text;
}

} // namespace

QString trimOutput(const QString &output)
{
    QStringList lines = output.split(QLatin1Char('\n'));
    if (lines.size() > kMaxOutputLines)
        lines = lines.mid(lines.size() - kMaxOutputLines);
    for (QString &l : lines) {
        if (l.size() > kMaxLineChars)
            l = l.left(kMaxLineChars) + QStringLiteral("…");
    }
    QString out = lines.join(QLatin1Char('\n'));
    if (out.size() > kMaxOutputChars)
        out = out.right(kMaxOutputChars);
    return out;
}

QByteArray buildChatRequest(const Context &context)
{
    const bool aboutScreen = !context.screen.isEmpty();
    const QJsonObject text{{QStringLiteral("type"), QStringLiteral("string")}};
    QJsonArray allowed{QString()};
    for (const QString &command : context.commands)
        allowed.append(command);
    // The server can only produce what the schema allows.
    const QJsonObject screenSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("properties"), QJsonObject{
             {QStringLiteral("explanation"), text},
             {QStringLiteral("command"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                                                     {QStringLiteral("enum"), allowed}}},
         }},
        {QStringLiteral("required"), QJsonArray{QStringLiteral("explanation"), QStringLiteral("command")}},
        {QStringLiteral("additionalProperties"), false},
    };
    const QJsonObject terminalSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("properties"), QJsonObject{
             {QStringLiteral("explanation"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
             {QStringLiteral("command"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
             {QStringLiteral("basis"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}},
         }},
        {QStringLiteral("required"), QJsonArray{QStringLiteral("explanation"), QStringLiteral("command"),
                                                QStringLiteral("basis")}},
        {QStringLiteral("additionalProperties"), false},
    };
    const QJsonObject body{
        {QStringLiteral("messages"), QJsonArray{
             QJsonObject{{QStringLiteral("role"), QStringLiteral("system")},
                         {QStringLiteral("content"), aboutScreen ? screenPrompt(context) : systemPrompt(context.language)}},
             QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                         {QStringLiteral("content"), userPrompt(context)}},
         }},
        {QStringLiteral("temperature"), 0.2},
        {QStringLiteral("max_tokens"), kMaxTokens},
        {QStringLiteral("cache_prompt"), true},
        {QStringLiteral("chat_template_kwargs"), QJsonObject{{QStringLiteral("enable_thinking"), false}}},
        {QStringLiteral("response_format"), QJsonObject{
             {QStringLiteral("type"), QStringLiteral("json_schema")},
             {QStringLiteral("json_schema"), QJsonObject{
                  {QStringLiteral("name"), QStringLiteral("answer")},
                  {QStringLiteral("schema"), aboutScreen ? screenSchema : terminalSchema},
              }},
         }},
    };
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

Answer parseChatResponse(const QByteArray &body)
{
    Answer a;
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        a.error = QStringLiteral("invalid response");
        return a;
    }
    const QJsonObject root = doc.object();
    if (root.contains(QStringLiteral("error"))) {
        a.error = root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
        if (a.error.isEmpty())
            a.error = QStringLiteral("server error");
        return a;
    }
    const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
    if (choices.isEmpty()) {
        a.error = QStringLiteral("empty response");
        return a;
    }
    QString content = choices.first().toObject().value(QStringLiteral("message")).toObject()
                          .value(QStringLiteral("content")).toString();
    // A model may still wrap the object in a code fence or leave thinking tags.
    content.remove(QRegularExpression(QStringLiteral("<think>.*</think>"),
                                      QRegularExpression::DotMatchesEverythingOption));
    const int open = content.indexOf(QLatin1Char('{'));
    const int close = content.lastIndexOf(QLatin1Char('}'));
    if (open < 0 || close <= open) {
        a.error = QStringLiteral("no JSON in answer");
        return a;
    }
    const QJsonDocument inner = QJsonDocument::fromJson(content.mid(open, close - open + 1).toUtf8());
    if (!inner.isObject()) {
        a.error = QStringLiteral("invalid JSON in answer");
        return a;
    }
    const QJsonObject o = inner.object();
    a.explanation = o.value(QStringLiteral("explanation")).toString().trimmed();
    a.command = o.value(QStringLiteral("command")).toString().trimmed();
    a.basis = o.value(QStringLiteral("basis")).toString().trimmed();
    // A suggestion is one line: anything after a newline is dropped.
    const int nl = a.command.indexOf(QLatin1Char('\n'));
    if (nl >= 0)
        a.command = a.command.left(nl).trimmed();
    a.ok = !a.explanation.isEmpty() || !a.command.isEmpty();
    if (!a.ok)
        a.error = QStringLiteral("empty answer");
    return a;
}

bool isDangerousCommand(const QString &command)
{
    static const QRegularExpression patterns[] = {
        QRegularExpression(QStringLiteral(R"((^|[;&|]\s*|\s)sudo\s)")),
        QRegularExpression(QStringLiteral(R"(\brm\s+(-[a-zA-Z]*r[a-zA-Z]*f|-[a-zA-Z]*f[a-zA-Z]*r|-r\s+-f|-f\s+-r|--recursive))")),
        QRegularExpression(QStringLiteral(R"(\bmkfs(\.\w+)?\b)")),
        QRegularExpression(QStringLiteral(R"(\bdd\b.*\bof=)")),
        QRegularExpression(QStringLiteral(R"(>\s*/dev/(sd|mmcblk|nvme))")),
        QRegularExpression(QStringLiteral(R"(\b(chmod|chown)\s+(-\w*R\w*|--recursive)\b.*\s/(\s|$))")),
        QRegularExpression(QStringLiteral(R"(:\(\)\s*\{)")),
        QRegularExpression(QStringLiteral(R"(\b(curl|wget)\b[^|]*\|\s*(sudo\s+)?(ba|z)?sh\b)")),
    };
    // Only lists the open ports; sudo is needed to see the names of the programs.
    static const QRegularExpression readOnly(QStringLiteral("^sudo ss -[altunp]+$"));
    if (readOnly.match(command).hasMatch())
        return false;
    const QString c = QStringLiteral(" ") + command + QStringLiteral(" ");
    for (const QRegularExpression &re : patterns) {
        if (re.match(c).hasMatch())
            return true;
    }
    return false;
}

} // namespace assistant
