#include "screenreport.h"

#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

// The rules for the Store.
namespace assistant {

namespace {

constexpr int kFullDiskPercent = 95;
constexpr int kDescriptionChars = 700;

QString field(const QString &text, const QString &name)
{
    const QRegularExpression re(QStringLiteral("^\\s*%1: *(.*)$").arg(name), QRegularExpression::MultilineOption);
    return re.match(text).captured(1).trimmed();
}

// The long description in "apt-cache show", as one paragraph.
QString description(const QString &show)
{
    static const QRegularExpression block(QStringLiteral("^Description(?:-en)?: *(.*(?:\\n .*)*)"),
                                          QRegularExpression::MultilineOption);
    return block.match(show).captured(1).simplified().left(kDescriptionChars);
}

} // namespace

bool ScreenReport::isPackageName(const QString &name)
{
    static const QRegularExpression valid(QStringLiteral("^[a-z0-9][a-z0-9+.-]+$"));
    return valid.match(name).hasMatch();
}

Report ScreenReport::package(const QString &name, const ToolResults &results)
{
    Report report;
    const auto add = [&report](const QString &command, const QString &about) {
        report.commands.append({command, about});
    };
    const auto size = [](qint64 bytes, const QLocale &locale) {
        return locale.formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat);
    };

    const QStringList status = results.value(QStringLiteral("status")).out.trimmed().split(QLatin1Char('|'));
    const bool installed = status.first() == QLatin1String("installed");
    const QString show = results.value(QStringLiteral("show")).out;
    const QString candidate = field(results.value(QStringLiteral("policy")).out, QStringLiteral("Candidate"));
    const bool available = !candidate.isEmpty() && candidate != QLatin1String("(none)");
    const qint64 bytes = (installed && status.size() > 2 ? status.at(2) : field(show, QStringLiteral("Installed-Size")))
                             .toLongLong() * 1024;
    static const QRegularExpression diskRow(QStringLiteral("(\\d+)%\\s+(\\d+)"));
    const auto disk = diskRow.match(results.value(QStringLiteral("disk")).out);
    const int used = disk.hasMatch() ? disk.captured(1).toInt() : -1;
    const qint64 room = disk.captured(2).toLongLong();

    QStringList facts;
    if (!name.isEmpty()) {
        facts << QStringLiteral("Package: %1. Installed: %2.").arg(name, installed ? QStringLiteral("yes, version ") + status.value(1)
                                                                                   : QStringLiteral("no"));
        if (const QString about = description(show); !about.isEmpty())
            facts << QStringLiteral("Description: %1").arg(about);
        if (bytes > 0)
            facts << QStringLiteral("Size when installed: %1.").arg(size(bytes, QLocale::c()));
    }
    if (used >= 0)
        facts << QStringLiteral("Disk: %1% full, %2 free.").arg(used).arg(size(room, QLocale::c()));

    const bool interrupted = !results.value(QStringLiteral("audit")).out.trimmed().isEmpty();
    if (interrupted) {
        report.problem = true;
        facts << QStringLiteral("An earlier installation was interrupted. No package can be installed until it is finished.");
        report.finding = tr("Önceki bir kurulum yarım kalmış. Tamamlanmadan başka paket kurulamaz.");
        add(QStringLiteral("sudo dpkg --configure -a"), tr("yarım kalan kurulumu tamamlar"));
        add(QStringLiteral("dpkg --audit"), tr("hangi paketlerin yarım kaldığını gösterir"));
    } else if (used >= kFullDiskPercent || (!installed && bytes > 0 && used >= 0 && bytes > room)) {
        report.problem = true;
        report.finding = tr("Diskte yeni paketlere yer yok: %1 boş.").arg(size(room, QLocale()));
        add(QStringLiteral("sudo apt clean"), tr("indirilmiş paket dosyalarını siler"));
        add(QStringLiteral("sudo apt autoremove"), tr("artık kullanılmayan paketleri kaldırır"));
    } else if (name.isEmpty()) {
        report.finding = tr("Paketlerde sorun görünmüyor. Diskte %1 yer var.").arg(size(room, QLocale()));
        add(QStringLiteral("apt list --upgradable"), tr("güncellenebilecek paketleri listeler"));
        add(QStringLiteral("sudo apt update"), tr("paket listesini yeniler"));
    } else if (installed && available && candidate != status.value(1)) {
        facts << QStringLiteral("A newer version is available: %1.").arg(candidate);
        report.finding = tr("%1 kurulu, ama yeni bir sürümü var: %2").arg(name, candidate);
        add(QStringLiteral("sudo apt install --only-upgrade %1").arg(name), tr("yalnız bu paketi günceller"));
        add(QStringLiteral("apt changelog %1").arg(name), tr("neyin değiştiğini gösterir"));
    } else if (installed) {
        report.finding = tr("%1 kurulu ve güncel.").arg(name);
        add(QStringLiteral("dpkg -L %1 | grep bin/").arg(name), tr("getirdiği komutları listeler"));
        add(QStringLiteral("dpkg -L %1").arg(name), tr("kurduğu bütün dosyaları listeler"));
    } else if (!available) {
        report.problem = true;
        facts << QStringLiteral("The package list does not know this package.");
        report.finding = tr("%1 paket listesinde yok. Liste eski olabilir.").arg(name);
        add(QStringLiteral("sudo apt update"), tr("paket listesini yeniler"));
    } else {
        report.finding = bytes > 0 ? tr("%1 kurulu değil; kurulunca %2 yer tutar.").arg(name, size(bytes, QLocale()))
                                   : tr("%1 kurulu değil.").arg(name);
        add(QStringLiteral("apt show %1").arg(name), tr("paketi anlatır"));
        add(QStringLiteral("apt install --simulate %1").arg(name), tr("kurmadan, yanında nelerin geleceğini gösterir"));
    }
    report.facts = facts.join(QLatin1Char('\n'));
    return report;
}

} // namespace assistant
