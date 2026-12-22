#pragma once

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>

namespace assistant {

// What one of the read-only tools printed.
struct ToolResult
{
    int code = -1;    // -1: did not run or was stopped
    QString out;
    QString err;
};
using ToolResults = QHash<QString, ToolResult>;

// A command that is safe to offer. The model never writes commands for a screen: a small
// model invents options, so it only picks from this list.
struct Suggestion
{
    QString command;
    QString about;    // translated: what the command does
};

struct Report
{
    QString finding;    // translated: what is wrong, or that nothing is
    QString facts;      // English: the values behind it, for the model
    QList<Suggestion> commands;
    bool problem = false;
};

// Turns the output of the tools into a diagnosis. No I/O here, so every rule is tested.
class ScreenReport
{
    Q_DECLARE_TR_FUNCTIONS(ScreenReport)

public:
    // top, memory (/proc/meminfo), temperature (millidegrees), throttled, failed, disk
    // ("<used percent> <free bytes>"); user is the name "top" shows for our processes.
    static Report system(const ToolResults &results, const QString &user);
    // show, log
    static Report service(const QString &unit, const ToolResults &results);
    // devices, radio, wifi, log, route; and when there is a route: gateway, internet, dns
    static Report network(const ToolResults &results);
    // config ("ssh -G"), test
    static Report ssh(const QString &alias, const ToolResults &results);

    // The gateway in "ip -4 route show default"; empty if there is none.
    static QString gateway(const QString &route);
    // Quoted for the shell if it has to be.
    static QString quoted(const QString &word);
    static bool isUnitName(const QString &unit);
};

} // namespace assistant
