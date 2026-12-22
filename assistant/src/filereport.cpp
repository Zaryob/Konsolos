#include "screenreport.h"

#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

// The rules for the Files screen.
namespace assistant {

namespace {

constexpr int kFullDiskPercent = 95;

QString mountValue(const QString &line, const QString &key)
{
    const QRegularExpression re(key + QStringLiteral("=\"([^\"]*)\""));
    return re.match(line).captured(1);
}

QString readable(qint64 bytes, const QLocale &locale)
{
    return locale.formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat);
}

// The name without the archive suffix; empty if it is not an archive.
QString archiveStem(const QString &path)
{
    static const QRegularExpression archive(
        QStringLiteral("^(.*/[^/]+?)\\.(tar|tar\\.(gz|xz|bz2|zst)|tgz|txz|tbz2?|zip|7z|rar)$"),
        QRegularExpression::CaseInsensitiveOption);
    return archive.match(path).captured(1);
}

} // namespace

Report ScreenReport::files(const QString &path, const ToolResults &results, const QString &user, const QString &home)
{
    Report report;
    const QStringList stat = results.value(QStringLiteral("stat")).out.split(QLatin1Char('\n'));
    const QStringList access = results.value(QStringLiteral("access")).out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    const auto can = [&access](const char *what) { return access.contains(QLatin1String(what)); };
    const QString name = path == QLatin1String("/") ? path : path.section(QLatin1Char('/'), -1, -1, QString::SectionSkipEmpty);
    const QString file = quoted(path);
    const auto add = [&report](const QString &command, const QString &about) {
        report.commands.append({command, about});
    };

    if (results.value(QStringLiteral("stat")).code != 0 || stat.size() < 5) {
        report.problem = true;
        report.finding = tr("%1 okunamıyor: silinmiş ya da diski çıkarılmış olabilir.").arg(name);
        report.facts = QStringLiteral("%1 cannot be read. It may have been deleted, or its disk removed.").arg(path);
        return report;
    }

    const QString mode = stat.at(0);
    const QString owner = stat.at(1);
    const qint64 size = stat.at(3).toLongLong();
    const bool folder = can("folder");
    const bool ours = owner == user;

    if (mode.startsWith(QLatin1Char('l')) && can("missing")) {
        const QString target = results.value(QStringLiteral("link")).out.trimmed();
        report.problem = true;
        report.finding = tr("Bu bir bağ, ama gösterdiği yer yok: %1").arg(target);
        report.facts = QStringLiteral("%1 is a broken link. It points to %2, which does not exist.").arg(name, target);
        add(QStringLiteral("ls -l %1").arg(file), tr("bağın nereyi gösterdiğini yazar"));
        return report;
    }

    const QString mount = results.value(QStringLiteral("mount")).out.trimmed();
    const QString mountPoint = mountValue(mount, QStringLiteral("TARGET"));
    const bool readOnly = mountValue(mount, QStringLiteral("OPTIONS")).split(QLatin1Char(',')).contains(QLatin1String("ro"));
    static const QRegularExpression diskRow(QStringLiteral("(\\d+)%\\s+(\\d+)"));
    const auto disk = diskRow.match(results.value(QStringLiteral("disk")).out);
    const int used = disk.hasMatch() ? disk.captured(1).toInt() : -1;
    const qint64 available = disk.captured(2).toLongLong();
    // The folder that the commands about space look at.
    const QString around = folder ? path : path.section(QLatin1Char('/'), 0, -2);
    const QString place = quoted(around.isEmpty() ? QStringLiteral("/") : around);

    const auto yesNo = [](bool value) { return value ? QLatin1String("yes") : QLatin1String("no"); };
    QStringList facts;
    facts << QStringLiteral("Selected: %1, a %2.").arg(name, folder ? QStringLiteral("folder") : QStringLiteral("file"));
    if (!folder)
        facts << QStringLiteral("Size: %1.").arg(readable(size, QLocale::c()));
    facts << QStringLiteral("Owner: %1%2. Permissions: %3.").arg(owner, ours ? QStringLiteral(" (the user)") : QString(), mode)
          << QStringLiteral("The user can open it: %1. The user can change it: %2.")
                 .arg(yesNo(can("readable")), yesNo(can("writable")));
    if (used >= 0)
        facts << QStringLiteral("Disk: %1% full, %2 free (%3).").arg(used).arg(readable(available, QLocale::c()),
                     used >= kFullDiskPercent ? QStringLiteral("almost full") : QStringLiteral("enough"));
    if (readOnly)
        facts << QStringLiteral("The disk is mounted read-only: nothing on it can be changed.");
    report.facts = facts.join(QLatin1Char('\n'));

    const auto addSpaceCommands = [&] {
        add(QStringLiteral("du -xh --max-depth=1 %1 | sort -h").arg(place), tr("alt klasörleri büyüklüğe göre sıralar"));
        add(QStringLiteral("find %1 -xdev -type f -size +100M").arg(place), tr("100 MB'tan büyük dosyaları bulur"));
    };

    if (!can("readable") || (folder && !can("executable"))) {
        report.problem = true;
        if (ours) {
            report.finding = tr("%1 sizin, ama okuma izni kapalı.").arg(name);
            add(QStringLiteral("chmod u+rwX %1").arg(file), tr("izni yeniden açar"));
            return report;
        }
        report.finding = tr("%1 açılamıyor: %2 kullanıcısına ait ve size izin verilmemiş.").arg(name, owner);
        add(folder ? QStringLiteral("sudo ls -la %1").arg(file) : QStringLiteral("sudo less %1").arg(file),
            tr("yönetici olarak gösterir"));
        return report;
    }
    if (used >= kFullDiskPercent) {
        report.problem = true;
        report.finding = tr("Disk neredeyse dolu (%%1); %2 yer var.").arg(used).arg(readable(available, QLocale()));
        addSpaceCommands();
        return report;
    }
    if (readOnly) {
        report.problem = true;
        report.finding = tr("Bu disk salt okunur bağlı; üzerindeki hiçbir şey değiştirilemez.");
        add(QStringLiteral("findmnt %1").arg(quoted(mountPoint)), tr("diskin nasıl bağlandığını gösterir"));
        return report;
    }
    if (!can("writable")) {
        report.problem = true;
        report.finding = ours ? tr("%1 okunabiliyor ama değiştirilemiyor: yazma izni kapalı.").arg(name)
                              : tr("%1 okunabiliyor ama değiştirilemiyor: %2 kullanıcısına ait.").arg(name, owner);
        if (ours)
            add(QStringLiteral("chmod u+w %1").arg(file), tr("size yazma izni verir"));
        else if (path.startsWith(home + QLatin1Char('/')))
            add(QStringLiteral("sudo chown %1: %2").arg(user, file), tr("sahibini siz yapar"));
        else if (!folder)
            add(QStringLiteral("sudo nano %1").arg(file), tr("yönetici olarak düzenler"));
        if (folder)
            addSpaceCommands();
        return report;
    }

    if (folder) {
        report.finding = tr("Sorun görünmüyor: bu klasörü açabilir ve değiştirebilirsiniz. Diskte %1 yer var.")
                             .arg(readable(available, QLocale()));
        addSpaceCommands();
        return report;
    }
    if (const QString stem = archiveStem(path); !stem.isEmpty()) {
        const QString target = quoted(stem);
        report.finding = tr("Bu bir arşiv (%1). İçindekiler kendi adını taşıyan bir klasöre açılabilir.").arg(readable(size, QLocale()));
        report.facts += QStringLiteral("\nIt is an archive.");
        if (path.endsWith(QLatin1String(".zip"), Qt::CaseInsensitive)) {
            add(QStringLiteral("unzip %1 -d %2").arg(file, target), tr("yanındaki yeni bir klasöre açar"));
            add(QStringLiteral("unzip -l %1").arg(file), tr("içindekileri listeler"));
        } else if (path.endsWith(QLatin1String(".7z"), Qt::CaseInsensitive) || path.endsWith(QLatin1String(".rar"), Qt::CaseInsensitive)) {
            add(QStringLiteral("7z x %1 -o%2").arg(file, target), tr("yanındaki yeni bir klasöre açar"));
            add(QStringLiteral("7z l %1").arg(file), tr("içindekileri listeler"));
        } else {
            add(QStringLiteral("mkdir -p %1 && tar xf %2 -C %1").arg(target, file), tr("yanındaki yeni bir klasöre açar"));
            add(QStringLiteral("tar tf %1").arg(file), tr("içindekileri listeler"));
        }
        return report;
    }
    if (path.endsWith(QLatin1String(".deb"), Qt::CaseInsensitive)) {
        report.finding = tr("Bu bir Debian paketi. Yalnız güvendiğiniz bir yerden geldiyse kurun.");
        report.facts += QStringLiteral("\nIt is a Debian package. It should only be installed if its source is trusted.");
        add(QStringLiteral("dpkg -I %1").arg(file), tr("paketin ne olduğunu gösterir"));
        add(QStringLiteral("sudo apt install %1").arg(file), tr("paketi kurar"));
        return report;
    }
    if (can("script")) {
        report.facts += QStringLiteral("\nIt is a script. It can be run as a program: %1.").arg(yesNo(can("executable")));
        report.finding = can("executable") ? tr("Bu çalıştırılabilir bir betik.")
                                           : tr("Bu bir betik, ama çalıştırma izni yok.");
        if (!can("executable"))
            add(QStringLiteral("chmod u+x %1").arg(file), tr("çalıştırma izni verir"));
        add(QStringLiteral("less %1").arg(file), tr("çalıştırmadan önce içine bakar"));
        return report;
    }
    report.finding = tr("Sorun görünmüyor: bu dosyayı açabilir ve değiştirebilirsiniz.");
    add(QStringLiteral("file %1").arg(file), tr("ne tür bir dosya olduğunu söyler"));
    add(QStringLiteral("ls -l %1").arg(file), tr("sahibini, izinlerini ve boyutunu gösterir"));
    return report;
}

} // namespace assistant
