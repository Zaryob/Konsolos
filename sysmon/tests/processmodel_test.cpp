#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QThread>
#include <cstdio>
#include <initializer_list>
#include <unistd.h>

#include "processmodel.h"

static int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                           \
        }                                                                         \
    } while (false)

static void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(data);
}

static QString procPath(const QString &root, int pid, const QString &name)
{
    return QStringLiteral("%1/proc/%2/%3").arg(root).arg(pid).arg(name);
}

static QByteArray nulList(std::initializer_list<const char *> parts)
{
    QByteArray result;
    for (const char *part : parts) {
        result.append(part);
        result.append('\0');
    }
    return result;
}

static void writeProc(const QString &root, int pid, const QString &name,
                      quint64 utime, quint64 stime, qint64 rss,
                      const QByteArray &cmdline, int uid)
{
    const QString stat =
        QStringLiteral("%1 (%2) R 1 %1 %1 0 -1 4194560 100 0 0 0 %3 %4 0 0 20 0 1 0 "
                       "12345 1000000 %5 18446744073709551615 0 0 0 0 0 0 0 0 0 0 0 0 "
                       "17 0 0 0 0 0 0")
            .arg(pid)
            .arg(name)
            .arg(utime)
            .arg(stime)
            .arg(rss);

    writeFile(procPath(root, pid, QStringLiteral("stat")), stat.toUtf8());
    writeFile(procPath(root, pid, QStringLiteral("status")),
              QStringLiteral("Name:\t%1\nUid:\t%2\t%2\t%2\t%2\n").arg(name).arg(uid).toUtf8());
    writeFile(procPath(root, pid, QStringLiteral("cmdline")), cmdline);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temporary;
    CHECK(temporary.isValid());
    const QString root = temporary.path();
    const int uid = int(getuid());

    writeProc(root, 100, QStringLiteral("alpha"), 1000, 0, 1000,
              nulList({"alpha", "--one"}), uid);
    writeProc(root, 200, QStringLiteral("beta"), 1000, 0, 50000,
              nulList({"beta", "--two"}), uid);
    writeProc(root, 300, QStringLiteral("gamma"), 1000, 0, 10,
              nulList({"gamma"}), uid);

    konsolossysmon::ProcessModel model(root);
    CHECK(model.rowCount() == 0);
    CHECK(model.count() == 0);

    model.refresh();
    CHECK(model.count() == 3);
    CHECK(model.rowCount() == 3);
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::PidRole).toInt() == 100);
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::OwnRole).toBool());

    model.setSortKey(QStringLiteral("memory"));
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::PidRole).toInt() == 200);

    model.setFilter(QStringLiteral("ALP"));
    CHECK(model.rowCount() == 1);
    CHECK(model.count() == 3);
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::NameRole).toString()
          == QStringLiteral("alpha"));

    model.setFilter(QString());
    CHECK(model.rowCount() == 3);

    model.setSortKey(QStringLiteral("cpu"));

    writeProc(root, 100, QStringLiteral("alpha"), 11000, 0, 1000,
              nulList({"alpha", "--one"}), uid);
    writeProc(root, 200, QStringLiteral("beta"), 1100, 0, 50000,
              nulList({"beta", "--two"}), uid);
    writeProc(root, 300, QStringLiteral("gamma"), 1000, 0, 10,
              nulList({"gamma"}), uid);

    QThread::msleep(220);
    model.refresh();

    CHECK(model.rowCount() == 3);
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::PidRole).toInt() == 100);
    CHECK(model.data(model.index(0, 0), konsolossysmon::ProcessModel::CpuRole).toDouble()
          > model.data(model.index(1, 0), konsolossysmon::ProcessModel::CpuRole).toDouble());
    CHECK(model.data(model.index(1, 0), konsolossysmon::ProcessModel::CpuRole).toDouble()
          > model.data(model.index(2, 0), konsolossysmon::ProcessModel::CpuRole).toDouble());

    CHECK(!model.terminate(999999));
    CHECK(!model.lastError().isEmpty());

    if (failures != 0)
        std::fprintf(stderr, "%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
