#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

#include "screenreport.h"

// Looks at the device for the screen the user is on: runs read-only tools and turns their
// output into a finding, the facts for the model and the commands that may be offered.
class ScreenFacts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool problem READ problem NOTIFY changed)
    Q_PROPERTY(QString finding READ finding NOTIFY changed)
    Q_PROPERTY(QString facts READ facts NOTIFY changed)
    // About an app: what is known about it, line by line. Empty for the other kinds.
    Q_PROPERTY(QStringList lines READ lines NOTIFY changed)
    // {command, about}
    Q_PROPERTY(QVariantList commands READ commands NOTIFY changed)

public:
    explicit ScreenFacts(QObject *parent = nullptr);
    ~ScreenFacts() override;

    bool busy() const { return m_busy; }
    bool problem() const { return m_report.problem; }
    QString finding() const { return m_report.finding; }
    QString facts() const { return m_report.facts; }
    QStringList lines() const { return m_report.lines; }
    QVariantList commands() const;

    // kind: system, service (subject: the unit), network, ssh (subject: the alias),
    // files (subject: the full path), package (subject: its name or nothing), app (subject: its
    // folder; details: name, data, log, broken, network, files, notifications, language)
    Q_INVOKABLE void collect(const QString &kind, const QString &subject, const QVariantMap &details = {});

signals:
    void changed();

private:
    struct Tool
    {
        QString key;
        QString program;
        QStringList arguments;
    };

    void run(const QList<Tool> &tools, std::function<void()> done);
    void finish(const assistant::Report &report);

    assistant::ToolResults m_results;
    assistant::Report m_report;
    bool m_busy = false;
    int m_round = 0;    // results of an earlier question are dropped
};
