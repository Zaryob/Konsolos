#include "networkconfig.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QHostAddress>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>

namespace konsolosnet {

namespace {

QString errorText(const QString &output)
{
    if (output.contains(QLatin1String("not authorized"), Qt::CaseInsensitive)
        || output.contains(QLatin1String("Insufficient privileges"), Qt::CaseInsensitive))
        return QCoreApplication::translate("NetworkConfig", "Bu ayarı değiştirme yetkiniz yok");
    // "Error: Failed to modify connection 'x': …"
    QString line = output.trimmed().section(QLatin1Char('\n'), 0, 0);
    line.remove(QRegularExpression(QStringLiteral("^Error: ")));
    return line.isEmpty() ? QCoreApplication::translate("NetworkConfig", "Ayar yapılamadı") : line;
}

} // namespace

QHash<QString, QStringList> parseNmcli(const QString &output)
{
    static const QRegularExpression index(QStringLiteral("\\[[0-9]+\\]$"));
    QHash<QString, QStringList> fields;
    for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon <= 0)
            continue;
        const QString value = line.mid(colon + 1).trimmed();
        if (!value.isEmpty())
            fields[line.left(colon).remove(index)].append(value);
    }
    return fields;
}

bool isIpv4(const QString &text)
{
    static const QRegularExpression dotted(QStringLiteral("^[0-9]{1,3}(\\.[0-9]{1,3}){3}$"));
    QHostAddress address;
    return dotted.match(text).hasMatch() && address.setAddress(text)
        && address.protocol() == QAbstractSocket::IPv4Protocol;
}

QString normalAddress(const QString &text)
{
    const QStringList parts = text.trimmed().split(QLatin1Char('/'));
    if (parts.size() > 2 || !isIpv4(parts.at(0)))
        return {};
    bool ok = true;
    const int prefix = parts.size() == 2 ? parts.at(1).toInt(&ok) : 24;
    if (!ok || prefix < 1 || prefix > 32)
        return {};
    return parts.at(0) + QLatin1Char('/') + QString::number(prefix);
}

QString normalServers(const QString &text, bool *ok)
{
    static const QRegularExpression separator(QStringLiteral("[\\s,;]+"));
    const QStringList servers = text.split(separator, Qt::SkipEmptyParts);
    *ok = true;
    for (const QString &server : servers)
        *ok = *ok && isIpv4(server);
    return servers.join(QLatin1Char(','));
}

NetworkConfig::NetworkConfig(QObject *parent) : QObject(parent) {}

void NetworkConfig::run(const QStringList &arguments, const Reply &reply)
{
    if (++m_running == 1)
        emit busyChanged();
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    // The output is parsed, so it must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));
    process->setProcessEnvironment(environment);
    const auto done = [this, process, reply](bool ok) {
        const QString output = QString::fromUtf8(process->readAll());
        process->deleteLater();
        reply(ok, output);
        if (--m_running == 0)
            emit busyChanged();
    };
    connect(process, &QProcess::finished, this,
            [done](int code, QProcess::ExitStatus status) { done(status == QProcess::NormalExit && code == 0); });
    connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(false);
    });
    process->start(QStringLiteral("nmcli"), arguments);
}

void NetworkConfig::load(const QString &interface)
{
    if (interface != m_interface) {
        m_interface = interface;
        m_uuid.clear();
        m_details.clear();
        m_vlans.clear();
        emit changed();
    }
    if (interface.isEmpty())
        return;
    m_details.remove(QStringLiteral("known"));      // until the profile has been read again
    run({QStringLiteral("-t"), QStringLiteral("-e"), QStringLiteral("no"), QStringLiteral("-f"),
         QStringLiteral("GENERAL,IP4,IP6,DHCP4"), QStringLiteral("device"), QStringLiteral("show"), interface},
        [this, interface](bool ok, const QString &output) {
            if (!ok || interface != m_interface)
                return;
            const auto fields = parseNmcli(output);
            const auto first = [&fields](const char *name) { return fields.value(QLatin1String(name)).value(0); };
            m_uuid = first("GENERAL.CON-UUID");
            QVariantMap details = m_details;
            details[QStringLiteral("interface")] = interface;
            details[QStringLiteral("profile")] = first("GENERAL.CONNECTION");
            details[QStringLiteral("mac")] = first("GENERAL.HWADDR");
            details[QStringLiteral("mtu")] = first("GENERAL.MTU");
            details[QStringLiteral("driver")] = first("GENERAL.DRIVER");
            details[QStringLiteral("addresses")] = fields.value(QStringLiteral("IP4.ADDRESS"));
            details[QStringLiteral("gateway")] = first("IP4.GATEWAY");
            details[QStringLiteral("dns")] = fields.value(QStringLiteral("IP4.DNS"));
            details[QStringLiteral("addresses6")] = fields.value(QStringLiteral("IP6.ADDRESS"));
            details[QStringLiteral("gateway6")] = first("IP6.GATEWAY");
            details[QStringLiteral("lease")] = QString();
            details[QStringLiteral("server")] = QString();
            for (const QString &option : fields.value(QStringLiteral("DHCP4.OPTION"))) {
                const QString value = option.section(QStringLiteral(" = "), 1);
                if (option.startsWith(QLatin1String("dhcp_server_identifier = ")))
                    details[QStringLiteral("server")] = value;
                else if (option.startsWith(QLatin1String("expiry = ")))
                    details[QStringLiteral("lease")] = QLocale().toString(
                        QDateTime::fromSecsSinceEpoch(value.toLongLong()), QStringLiteral("d MMM HH:mm"));
            }
            m_details = details;
            emit changed();
            loadProfile();
            loadVlans();
        });
}

void NetworkConfig::loadProfile()
{
    if (m_uuid.isEmpty())
        return;
    run({QStringLiteral("-t"), QStringLiteral("-e"), QStringLiteral("no"), QStringLiteral("-f"),
         QStringLiteral("ipv4.method,ipv4.addresses,ipv4.gateway,ipv4.dns"), QStringLiteral("connection"),
         QStringLiteral("show"), m_uuid},
        [this](bool ok, const QString &output) {
            if (!ok)
                return;
            const auto fields = parseNmcli(output);
            m_details[QStringLiteral("manual")] =
                fields.value(QStringLiteral("ipv4.method")).value(0) == QLatin1String("manual");
            m_details[QStringLiteral("known")] = true;
            emit changed();
        });
}

void NetworkConfig::loadVlans()
{
    const QString interface = m_interface;
    run({QStringLiteral("-t"), QStringLiteral("-e"), QStringLiteral("no"), QStringLiteral("-f"),
         QStringLiteral("UUID,TYPE,DEVICE"), QStringLiteral("connection"), QStringLiteral("show")},
        [this, interface](bool ok, const QString &output) {
            if (!ok || interface != m_interface)
                return;
            QStringList uuids;
            QHash<QString, bool> up;
            for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
                const QStringList parts = line.split(QLatin1Char(':'));
                if (parts.value(1) != QLatin1String("vlan"))
                    continue;
                uuids.append(parts.at(0));
                up.insert(parts.at(0), !parts.value(2).isEmpty());
            }
            if (uuids.isEmpty()) {
                m_vlans.clear();
                emit changed();
                return;
            }
            run(QStringList{QStringLiteral("-t"), QStringLiteral("-e"), QStringLiteral("no"), QStringLiteral("-f"),
                            QStringLiteral("connection.uuid,vlan.id,vlan.parent,ipv4.method,ipv4.addresses"),
                            QStringLiteral("connection"), QStringLiteral("show")} + uuids,
                [this, interface, up](bool ok, const QString &output) {
                    if (!ok || interface != m_interface)
                        return;
                    QVariantList vlans;
                    for (const QString &part : output.split(QStringLiteral("connection.uuid:"), Qt::SkipEmptyParts)) {
                        const QString uuid = part.section(QLatin1Char('\n'), 0, 0).trimmed();
                        const auto fields = parseNmcli(part.section(QLatin1Char('\n'), 1));
                        if (fields.value(QStringLiteral("vlan.parent")).value(0) != interface)
                            continue;
                        const QString address = fields.value(QStringLiteral("ipv4.addresses")).value(0);
                        vlans.append(QVariantMap{{QStringLiteral("uuid"), uuid},
                                                 {QStringLiteral("id"), fields.value(QStringLiteral("vlan.id")).value(0).toInt()},
                                                 {QStringLiteral("address"), address},
                                                 {QStringLiteral("up"), up.value(uuid)}});
                    }
                    m_vlans = vlans;
                    emit changed();
                });
        });
}

void NetworkConfig::modify(const QStringList &settings, const QString &done)
{
    if (m_uuid.isEmpty()) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "Önce bir ağa bağlanın"));
        return;
    }
    const QString uuid = m_uuid;
    run(QStringList{QStringLiteral("connection"), QStringLiteral("modify"), uuid} + settings,
        [this, uuid, done](bool ok, const QString &output) {
            if (!ok) {
                emit finished(false, errorText(output));
                return;
            }
            // The new settings apply when the connection is made again.
            run({QStringLiteral("--wait"), QStringLiteral("20"), QStringLiteral("connection"), QStringLiteral("up"), uuid},
                [this, done](bool ok, const QString &output) {
                    emit finished(ok, ok ? done : errorText(output));
                    load(m_interface);
                });
        });
}

void NetworkConfig::setAutomatic()
{
    modify({QStringLiteral("ipv4.method"), QStringLiteral("auto"), QStringLiteral("ipv4.addresses"), QString(),
            QStringLiteral("ipv4.gateway"), QString(), QStringLiteral("ipv4.dns"), QString()},
           QCoreApplication::translate("NetworkConfig", "Adres ağdan alınıyor"));
}

void NetworkConfig::setManual(const QString &address, const QString &gateway, const QString &dns)
{
    const QString own = normalAddress(address);
    if (own.isEmpty()) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "Adres 192.168.1.50/24 gibi olmalı"));
        return;
    }
    const QString via = gateway.trimmed();
    if (!via.isEmpty() && !isIpv4(via)) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "Ağ geçidi 192.168.1.1 gibi olmalı"));
        return;
    }
    bool ok = true;
    const QString servers = normalServers(dns, &ok);
    if (!ok) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "DNS 1.1.1.1 gibi olmalı; birden çoksa virgülle ayırın"));
        return;
    }
    modify({QStringLiteral("ipv4.method"), QStringLiteral("manual"), QStringLiteral("ipv4.addresses"), own,
            QStringLiteral("ipv4.gateway"), via, QStringLiteral("ipv4.dns"), servers},
           QCoreApplication::translate("NetworkConfig", "Sabit adres kullanılıyor: %1").arg(own));
}

void NetworkConfig::addVlan(int id, const QString &address)
{
    if (id < 1 || id > 4094) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "VLAN numarası 1 ile 4094 arasında olmalı"));
        return;
    }
    const QString own = address.trimmed().isEmpty() ? QString() : normalAddress(address);
    if (!address.trimmed().isEmpty() && own.isEmpty()) {
        emit finished(false, QCoreApplication::translate("NetworkConfig", "Adres 192.168.1.50/24 gibi olmalı"));
        return;
    }
    for (const QVariant &vlan : std::as_const(m_vlans)) {
        if (vlan.toMap().value(QStringLiteral("id")).toInt() == id) {
            emit finished(false, QCoreApplication::translate("NetworkConfig", "VLAN %1 zaten var").arg(id));
            return;
        }
    }
    const QString name = m_interface + QLatin1Char('.') + QString::number(id);
    QStringList arguments{QStringLiteral("connection"), QStringLiteral("add"), QStringLiteral("type"),
                          QStringLiteral("vlan"), QStringLiteral("con-name"), name, QStringLiteral("ifname"), name,
                          QStringLiteral("dev"), m_interface, QStringLiteral("id"), QString::number(id)};
    if (own.isEmpty())
        arguments << QStringLiteral("ipv4.method") << QStringLiteral("auto");
    else
        arguments << QStringLiteral("ipv4.method") << QStringLiteral("manual") << QStringLiteral("ipv4.addresses") << own;
    // Not the way to the internet: the main connection keeps that.
    arguments << QStringLiteral("ipv4.never-default") << QStringLiteral("yes");
    run(arguments, [this, id](bool ok, const QString &output) {
        emit finished(ok, ok ? QCoreApplication::translate("NetworkConfig", "VLAN %1 eklendi").arg(id) : errorText(output));
        load(m_interface);
    });
}

void NetworkConfig::removeVlan(const QString &uuid)
{
    run({QStringLiteral("connection"), QStringLiteral("delete"), uuid}, [this](bool ok, const QString &output) {
        emit finished(ok, ok ? QCoreApplication::translate("NetworkConfig", "VLAN silindi") : errorText(output));
        load(m_interface);
    });
}

} // namespace konsolosnet
