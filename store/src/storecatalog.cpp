#include "storecatalog.h"

#include <QDir>
#include <QFile>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QtConcurrentRun>

#include <algorithm>
#include <cstdlib>
#include <utility>

#ifdef __GLIBC__
#include <malloc.h>
#endif

#ifdef KONSOLOS_HAVE_APPSTREAM
#include <AppStreamQt/component-box.h>
#include <AppStreamQt/icon.h>
#include <AppStreamQt/launchable.h>
#include <AppStreamQt/pool.h>
#endif

namespace konsolosstore {

namespace {

constexpr int kMaxResults = 200;
constexpr int kToolTimeoutMs = 30000;

QProcessEnvironment plainEnvironment()
{
    // The output of the tools is parsed; it must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));
    return environment;
}

// Only for the worker thread.
QString outputOf(const QString &program, const QStringList &arguments)
{
    QProcess process;
    process.setProcessEnvironment(plainEnvironment());
    process.start(program, arguments, QIODevice::ReadOnly);
    if (!process.waitForFinished(kToolTimeoutMs))
        return {};
    return QString::fromUtf8(process.readAllStandardOutput());
}

QStringList installedQuery()
{
    return {QStringLiteral("-W"), QStringLiteral("-f=${db:Status-Abbrev}\\t${Package}\\n")};
}

QList<StoreItem> readCatalogue([[maybe_unused]] const QString &locale)
{
    QList<StoreItem> items;
#ifdef KONSOLOS_HAVE_APPSTREAM
    AppStream::Pool pool;
    pool.setFlags(AppStream::Pool::FlagLoadOsCatalog);
    pool.setLocale(locale);
    if (!pool.load())
        return items;
    for (const auto kind : {AppStream::Component::KindDesktopApp, AppStream::Component::KindConsoleApp}) {
        const auto components = pool.componentsByKind(kind).toList();
        for (const AppStream::Component &component : components) {
            const QStringList packages = component.packageNames();
            if (packages.isEmpty() || component.name().isEmpty())
                continue;
            StoreItem item;
            item.package = packages.first();
            item.name = component.name();
            item.summary = component.summary();
            item.description = component.description();
            item.category = categoryFor(component.categories());
            item.graphical = kind == AppStream::Component::KindDesktopApp;
            const QStringList desktopIds =
                component.launchable(AppStream::Launchable::KindDesktopId).entries();
            item.desktopId = desktopIds.isEmpty() ? component.id() : desktopIds.first();
            if (!item.desktopId.endsWith(QLatin1String(".desktop")))
                item.desktopId += QLatin1String(".desktop");
            const auto icons = component.icons();
            for (const AppStream::Icon &icon : icons) {
                const QString path = icon.url().toLocalFile();
                if (icon.kind() == AppStream::Icon::KindCached && QFile::exists(path)) {
                    item.iconPath = path;
                    if (icon.width() >= 64)
                        break;
                }
            }
            items.append(item);
        }
    }
#endif
    return items;
}

} // namespace

StoreCatalog::StoreCatalog(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(&m_watcher, &QFutureWatcher<Loaded>::finished, this, [this] {
        Loaded loaded = m_watcher.future().takeResult();
        m_items = std::move(loaded.items);
        m_installed = std::move(loaded.installed);
        m_complete = loaded.complete;
        m_byPackage.clear();
        m_byPackage.reserve(m_items.size());
        for (int i = 0; i < m_items.size(); ++i) {
            if (!m_byPackage.contains(m_items.at(i).package))
                m_byPackage.insert(m_items.at(i).package, i);
        }
        m_loading = false;
        m_loaded = true;
        rebuild();
        emit loadingChanged();
    });
}

StoreCatalog::~StoreCatalog()
{
    m_watcher.disconnect(this);
    m_watcher.waitForFinished();
}

StoreCatalog::Loaded StoreCatalog::readEverything(const QString &locale)
{
    Loaded loaded;
    const QHash<QString, QString> summaries =
        parseSearch(outputOf(QStringLiteral("apt-cache"), {QStringLiteral("search"), QStringLiteral(".")}));
    loaded.installed = parseInstalled(outputOf(QStringLiteral("dpkg-query"), installedQuery()));

    QFile picks(QStringLiteral(":/store/picks.json"));
    if (picks.open(QIODevice::ReadOnly))
        loaded.items = parsePicks(picks.readAll(), summaries);

    // A pick keeps its command and takes the name, texts and icon of the catalogue.
    QHash<QString, int> known;
    for (int i = 0; i < loaded.items.size(); ++i)
        known.insert(loaded.items.at(i).package, i);
    QList<StoreItem> catalogue = readCatalogue(locale);
    loaded.complete = !catalogue.isEmpty();
    std::sort(catalogue.begin(), catalogue.end(), [](const StoreItem &a, const StoreItem &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    for (const StoreItem &item : std::as_const(catalogue)) {
        const auto pick = known.constFind(item.package);
        if (pick == known.cend()) {
            known.insert(item.package, int(loaded.items.size()));
            loaded.items.append(item);
        } else if (StoreItem &target = loaded.items[*pick];
                   target.pick && (target.description.isEmpty()
                                   || item.desktopId == item.package + QLatin1String(".desktop"))) {
            // A package can hold several apps: mc has the file manager and its editor.
            target.name = item.name;
            target.summary = item.summary;
            target.description = item.description;
            target.iconPath = item.iconPath;
        }
    }

    // Everything else can be found by searching.
    QStringList names = summaries.keys();
    names.sort();
    for (const QString &package : std::as_const(names)) {
        if (known.contains(package))
            continue;
        StoreItem item;
        item.package = package;
        item.name = package;
        item.summary = summaries.value(package);
        loaded.items.append(item);
    }
#ifdef __GLIBC__
    malloc_trim(0);    // reading the catalogue leaves a lot of freed memory behind
#endif
    return loaded;
}

void StoreCatalog::startLoading()
{
    if (m_loading)
        return;
    m_loading = true;
    emit loadingChanged();
    m_watcher.setFuture(QtConcurrent::run(&StoreCatalog::readEverything, QLocale().name()));
}

void StoreCatalog::load()
{
    if (!m_loaded)
        startLoading();
}

void StoreCatalog::reload()
{
    startLoading();
}

void StoreCatalog::runTool(const QString &program, const QStringList &arguments,
                           std::function<void(const QString &)> done)
{
    auto *process = new QProcess(this);
    process->setProcessEnvironment(plainEnvironment());
    connect(process, &QProcess::finished, this, [process, done](int) {
        process->deleteLater();
        done(QString::fromUtf8(process->readAllStandardOutput()));
    });
    connect(process, &QProcess::errorOccurred, this, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    process->start(program, arguments, QIODevice::ReadOnly);
}

void StoreCatalog::refreshInstalled()
{
    runTool(QStringLiteral("dpkg-query"), installedQuery(), [this](const QString &output) {
        const QSet<QString> installed = parseInstalled(output);
        if (installed.isEmpty() || installed == m_installed)
            return;
        m_installed = installed;
        if (m_view == QLatin1String("installed"))
            rebuild();
        else if (!m_rows.isEmpty())
            emit dataChanged(index(0), index(count() - 1), {InstalledRole});
        if (!m_details.isEmpty())
            openDetails(m_details.value(QStringLiteral("package")).toString());
    });
}

void StoreCatalog::setView(const QString &view)
{
    if (m_view == view)
        return;
    m_view = view;
    rebuild();
    emit viewChanged();
}

void StoreCatalog::setQuery(const QString &query)
{
    const QString trimmed = query.trimmed();
    if (m_query == trimmed)
        return;
    m_query = trimmed;
    if (m_view == QLatin1String("search"))
        rebuild();
    emit viewChanged();
}

void StoreCatalog::rebuild()
{
    beginResetModel();
    m_rows.clear();
    if (m_view == QLatin1String("search")) {
        if (m_query.size() >= 2) {
            const QString term = m_query.toLower();
            QList<std::pair<int, int>> found;    // score, row
            for (int i = 0; i < m_items.size(); ++i) {
                if (const int score = searchScore(m_items.at(i), term); score > 0)
                    found.append({score, i});
            }
            std::stable_sort(found.begin(), found.end(),
                             [](const auto &a, const auto &b) { return a.first > b.first; });
            for (const auto &entry : std::as_const(found)) {
                if (m_rows.size() == kMaxResults)
                    break;
                m_rows.append(entry.second);
            }
        }
    } else {
        for (int i = 0; i < m_items.size(); ++i) {
            const StoreItem &item = m_items.at(i);
            const bool shown = m_view == QLatin1String("picks") ? item.pick
                : m_view == QLatin1String("installed")
                    ? !item.category.isEmpty() && m_installed.contains(item.package)
                    : item.category == m_view;
            if (shown)
                m_rows.append(i);
        }
    }
    endResetModel();
    emit countChanged();
}

int StoreCatalog::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant StoreCatalog::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const StoreItem &item = m_items.at(m_rows.at(index.row()));
    switch (role) {
    case PackageRole: return item.package;
    case Qt::DisplayRole:
    case NameRole: return item.name;
    case SummaryRole: return item.summary;
    case CategoryRole: return item.category;
    case IconPathRole: return item.iconPath;
    case GraphicalRole: return item.graphical;
    case InstalledRole: return m_installed.contains(item.package);
    }
    return {};
}

QHash<int, QByteArray> StoreCatalog::roleNames() const
{
    return {{PackageRole, "packageName"},   {NameRole, "name"},
            {SummaryRole, "summary"},   {CategoryRole, "category"},
            {IconPathRole, "iconPath"}, {GraphicalRole, "graphical"},
            {InstalledRole, "installed"}};
}

int StoreCatalog::indexOf(const QString &package) const
{
    return m_byPackage.value(package, -1);
}

void StoreCatalog::openDetails(const QString &package)
{
    const int i = indexOf(package);
    if (i < 0)
        return;
    const StoreItem &item = m_items.at(i);
    const bool installed = m_installed.contains(package);
    m_details = {{QStringLiteral("package"), package},
                 {QStringLiteral("name"), item.name},
                 {QStringLiteral("summary"), item.summary},
                 {QStringLiteral("description"), item.description},
                 {QStringLiteral("rich"), !item.description.isEmpty()},
                 {QStringLiteral("category"), item.category},
                 {QStringLiteral("iconPath"), item.iconPath},
                 {QStringLiteral("graphical"), item.graphical},
                 {QStringLiteral("installed"), installed},
                 {QStringLiteral("canOpen"), installed && !launchInfo(package).isEmpty()}};
    emit detailsChanged();

    runTool(QStringLiteral("apt-cache"), {QStringLiteral("show"), QStringLiteral("--"), package},
            [this, package](const QString &output) {
        const PackageDetails show = parseShow(output);
        QVariantMap more{{QStringLiteral("version"), show.version},
                         {QStringLiteral("installedSize"), show.installedSize}};
        if (!m_details.value(QStringLiteral("rich")).toBool())
            more.insert(QStringLiteral("description"), show.description);
        addDetails(package, more);
    });
    if (!installed) {
        runTool(QStringLiteral("apt-get"),
                {QStringLiteral("-qq"), QStringLiteral("--print-uris"), QStringLiteral("install"),
                 QStringLiteral("--"), package},
                [this, package](const QString &output) {
            const DownloadSize size = parseUris(output);
            addDetails(package, {{QStringLiteral("downloadSize"), size.bytes},
                                 {QStringLiteral("downloadCount"), size.packages}});
        });
        return;
    }

    QFile file(QStringLiteral("/usr/lib/konsolos/protected-packages"));
    if (file.open(QIODevice::ReadOnly) && file.readAll().split('\n').contains(package.toUtf8())) {
        addDetails(package, {{QStringLiteral("protected"), true}, {QStringLiteral("removable"), false}});
        return;
    }
    runTool(QStringLiteral("apt-get"),
            {QStringLiteral("-s"), QStringLiteral("remove"), QStringLiteral("--"), package},
            [this, package](const QString &output) {
        const QStringList others = parseAlsoRemoved(output, package);
        addDetails(package, {{QStringLiteral("neededBy"), others},
                             {QStringLiteral("removable"), others.isEmpty()}});
    });
}

void StoreCatalog::addDetails(const QString &package, const QVariantMap &more)
{
    if (m_details.value(QStringLiteral("package")).toString() != package)
        return;    // another page was opened meanwhile
    m_details.insert(more);
    emit detailsChanged();
}

void StoreCatalog::closeDetails()
{
    if (m_details.isEmpty())
        return;
    m_details.clear();
    emit detailsChanged();
}

QVariantMap StoreCatalog::about(const QString &package) const
{
    const int i = indexOf(package);
    if (i < 0)
        return {{QStringLiteral("name"), package}};
    const StoreItem &item = m_items.at(i);
    return {{QStringLiteral("name"), item.name},
            {QStringLiteral("summary"), item.summary},
            {QStringLiteral("iconPath"), item.iconPath}};
}

QVariantMap StoreCatalog::launchInfo(const QString &package) const
{
    const int i = indexOf(package);
    if (i < 0 || !m_items.at(i).launchable)
        return {};
    const StoreItem &item = m_items.at(i);
    const auto info = [](const QString &command, bool terminal) {
        return QVariantMap{{QStringLiteral("command"), command}, {QStringLiteral("terminal"), terminal}};
    };
    if (!item.command.isEmpty())
        return info(item.command, true);
    if (!item.desktopId.isEmpty()) {
        QFile file(QStringLiteral("/usr/share/applications/") + item.desktopId);
        if (file.open(QIODevice::ReadOnly)) {
            const DesktopEntry entry = parseDesktopEntry(QString::fromUtf8(file.readAll()));
            if (!entry.exec.isEmpty())
                return info(entry.exec, entry.terminal);
        }
        if (item.graphical)
            return {};
    }
    // dpkg -L is only a list of files kept on the disk.
    QFile files(QStringLiteral("/var/lib/dpkg/info/%1.list").arg(package));
    if (files.open(QIODevice::ReadOnly)) {
        const QString program = programFrom(QString::fromUtf8(files.readAll()), package);
        if (!program.isEmpty())
            return info(program, true);
    }
    return {};
}

} // namespace konsolosstore
