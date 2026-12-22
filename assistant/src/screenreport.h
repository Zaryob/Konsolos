#pragma once

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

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

// A community app, as its manifest describes it.
struct AppState
{
    QString name;
    QString dir;
    QString data;       // folder of its own files
    QString log;        // file with the messages of the last run
    QString broken;     // why it cannot be opened; empty if it can
    QStringList hosts;  // it may connect to
    bool documents = false;
    bool notifications = false;
};

struct Report
{
    QString finding;    // translated: what is wrong, or that nothing is
    QString facts;      // English: the values behind it, for the model
    QStringList lines;  // English or the language of the app's author: what is known about an app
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
    // stat (mode, owner, group, size, type), link, access (words such as "readable"),
    // mount ("findmnt -P"), disk ("df --output=pcent,avail"); user and home are ours.
    static Report files(const QString &path, const ToolResults &results, const QString &user, const QString &home);
    // status (dpkg-query), policy, show (apt-cache), audit (dpkg), disk ("df --output=pcent,avail /").
    // Without a name: the package system as a whole.
    static Report package(const QString &name, const ToolResults &results);
    // guide (agent.md), hints (the app's QML), log (its last run), data (whether it has files)
    static Report app(const AppState &app, const ToolResults &results);

    // The key hints and tabs in the QML of an app, as lines such as "To add one, press A."
    static QStringList keyLines(const QString &qml);
    // The lines of a guide without headings, list marks and empty lines.
    static QStringList guideLines(const QString &markdown);

    // The gateway in "ip -4 route show default"; empty if there is none.
    static QString gateway(const QString &route);
    // Quoted for the shell if it has to be.
    static QString quoted(const QString &word);
    static bool isUnitName(const QString &unit);
    static bool isPackageName(const QString &name);
};

} // namespace assistant
