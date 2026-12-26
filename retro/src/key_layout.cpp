#include "key_layout.h"
#include "input_mapper.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

#include <cstdio>

namespace konsolos {

namespace {

// Our X, A, B and Y sit where libretro has them, so most systems need nothing here.
struct Preset {
    const char *system;
    const char *key;
    const char *button;
};
const Preset kPresets[] = {
    // Z is under a finger on the real controller. C left and right are used most; all four
    // are also on T, F, G and H.
    {"n64", "KEY_L", "L2"},
    {"n64", "KEY_1", "L"},
    {"n64", "KEY_X", "RSTICK_LEFT"},
    {"n64", "KEY_A", "RSTICK_RIGHT"},
    // The two triggers.
    {"dreamcast", "KEY_L", "L2"},
    {"dreamcast", "KEY_R", "R2"},
    {"dreamcast", "KEY_1", "L"},
    {"dreamcast", "KEY_2", "R"},
    // The second set of arrows, Y1 to Y4.
    {"wswan", "KEY_T", "R2"},
    {"wswan", "KEY_G", "L2"},
    {"wswan", "KEY_F", "L"},
    {"wswan", "KEY_H", "R"},
};

QJsonObject readStore(const QString &path, bool *damaged = nullptr)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (damaged)
        *damaged = !document.isObject();
    return document.object();
}

const char *section(KeyLayout::Scope scope)
{
    return scope == KeyLayout::System ? "systems" : "games";
}

std::string buttonOf(const KeyLayout::Map &map, uint32_t key)
{
    const auto it = map.find(key);
    return it == map.end() ? std::string() : it->second;
}

void lay(KeyLayout::Map &map, const KeyLayout::Map &over)
{
    for (const auto &[key, button] : over)
        map[key] = button;
}

} // namespace

bool KeyLayout::canBeAssigned(uint32_t key)
{
    for (const char *name : {"KEY_PAUSE", "KEY_SYSRQ", "KEY_PRINT", "KEY_ESC", "KEY_UP", "KEY_DOWN", "KEY_LEFT",
                             "KEY_RIGHT", "KEY_LEFTMETA", "KEY_RIGHTMETA"}) {
        uint32_t code = 0;
        if (evdevCodeFromName(name, &code) && code == key)
            return false;
    }
    return !evdevNameFromCode(key).empty();
}

void KeyLayout::setBase(Map base, bool usersOwn)
{
    m_base = std::move(base);
    m_usersOwn = usersOwn;
}

KeyLayout::Layer KeyLayout::layerFrom(const QJsonObject &object)
{
    Layer layer;
    const QJsonObject keys = object.value(QLatin1String("keys")).toObject();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        uint32_t key = 0;
        const std::string button = it.value().toString().toStdString();
        if (evdevCodeFromName(it.key().toStdString(), &key) && canBeAssigned(key)
            && (button.empty() || isButtonName(button)))
            layer.keys[key] = button;
    }
    const QString arrows = object.value(QLatin1String("arrows")).toString();
    if (arrows == QLatin1String("stick") || arrows == QLatin1String("dir") || arrows == QLatin1String("both"))
        layer.arrows = arrows;
    return layer;
}

void KeyLayout::open(const QString &path, const QString &system, const QString &game)
{
    m_path = path;
    m_system = system;
    m_game = game;
    const QJsonObject store = readStore(path);
    for (const Scope scope : {System, Game})
        m_layers[scope] = layerFrom(store.value(QLatin1String(section(scope))).toObject().value(id(scope)).toObject());
}

KeyLayout::Map KeyLayout::map(Scope scope) const
{
    Map map = m_base;
    if (!m_usersOwn) {
        for (const Preset &preset : kPresets) {
            uint32_t key = 0;
            if (m_system == QLatin1String(preset.system) && evdevCodeFromName(preset.key, &key))
                map[key] = preset.button;
        }
    }
    lay(map, m_layers[System].keys);
    if (scope == Game)
        lay(map, m_layers[Game].keys);
    return map;
}

bool KeyLayout::changed(Scope scope) const
{
    return !m_layers[scope].empty();
}

KeyLayout::Assigned KeyLayout::assign(Scope scope, const std::string &button, uint32_t key)
{
    if (!canBeAssigned(key) || !isButtonName(button))
        return {};
    Assigned result;
    result.ok = true;

    Map now = map(scope);
    const std::string before = buttonOf(now, key);
    if (before == button)
        return result;
    for (auto &[other, its] : now) {
        if (its != button || !canBeAssigned(other))
            continue;
        its.clear();
        if (!result.otherKey && !before.empty()) {
            // Only one key takes over; the rest would otherwise all press the same button.
            its = before;
            result.otherKey = other;
            result.otherButton = before;
        }
    }
    now[key] = button;

    m_layers[scope].keys.clear();
    const Map below = map(scope);
    for (const auto &[k, b] : now) {
        if (buttonOf(below, k) != b)
            m_layers[scope].keys[k] = b;
    }
    save(scope);
    return result;
}

void KeyLayout::reset(Scope scope)
{
    m_layers[scope] = {};
    if (scope == System)
        m_arrowsBefore.clear();
    save(scope);
}

QString KeyLayout::arrows(Scope scope) const
{
    if (scope == Game && !m_layers[Game].arrows.isEmpty())
        return m_layers[Game].arrows;
    if (!m_layers[System].arrows.isEmpty())
        return m_layers[System].arrows;
    if (!m_arrowsBefore.isEmpty())
        return m_arrowsBefore;
    // The PSP's own windows, such as the one for typing a name, listen to the arrows only.
    return m_system == QLatin1String("psp") ? QStringLiteral("both") : QStringLiteral("stick");
}

void KeyLayout::setArrows(Scope scope, const QString &mode)
{
    m_layers[scope].arrows = mode;
    save(scope);
}

void KeyLayout::save(Scope scope) const
{
    if (m_path.isEmpty() || m_system.isEmpty() || (scope == Game && m_game.isEmpty()))
        return;
    bool damaged = false;
    QJsonObject store = readStore(m_path, &damaged);
    if (damaged) {
        QFile::remove(m_path + QStringLiteral(".damaged"));
        QFile::rename(m_path, m_path + QStringLiteral(".damaged"));
    }

    const QString part = QLatin1String(section(scope));
    QJsonObject entries = store.value(part).toObject();
    const Layer &layer = m_layers[scope];
    if (layer.empty()) {
        entries.remove(id(scope));
    } else {
        QJsonObject keys;
        for (const auto &[key, button] : layer.keys)
            keys.insert(QString::fromStdString(evdevNameFromCode(key)), QString::fromStdString(button));
        QJsonObject entry;
        if (!keys.isEmpty())
            entry.insert(QStringLiteral("keys"), keys);
        if (!layer.arrows.isEmpty())
            entry.insert(QStringLiteral("arrows"), layer.arrows);
        entries.insert(id(scope), entry);
    }
    store.insert(part, entries);

    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(store).toJson()) < 0 || !file.commit())
        std::fprintf(stderr, "konsolos-retro: could not write %s\n", qPrintable(m_path));
}

} // namespace konsolos
