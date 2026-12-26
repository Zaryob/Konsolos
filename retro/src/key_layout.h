// konsolos-retro: which key is which button, in layers (does not depend on the window).
#pragma once

#include <QJsonObject>
#include <QString>

#include <cstdint>
#include <map>
#include <string>

namespace konsolos {

// The layers, each on top of the one before:
//   input.json              the same for every game
//   what suits the system   built in; left out when the user has an input.json of their own
//   buttons.json, system    chosen in the menu for a system
//   buttons.json, game      chosen in the menu for one game
// A layer holds only the keys it changes.
class KeyLayout {
public:
    enum Scope { System, Game };

    // evdev code -> name of the button as in input.json; empty: the key does nothing.
    using Map = std::map<uint32_t, std::string>;

    struct Assigned {
        bool ok = false;
        // The key that had the button takes over what the new one did before, if anything.
        uint32_t otherKey = 0;
        std::string otherButton;
    };

    void setBase(Map base, bool usersOwn);
    void open(const QString &path, const QString &system, const QString &game);

    Map map(Scope scope) const;
    bool changed(Scope scope) const;
    Assigned assign(Scope scope, const std::string &button, uint32_t key);
    void reset(Scope scope);

    // What the arrow keys are in a system with an analogue stick: "stick", "dir" or "both".
    QString arrows(Scope scope) const;
    void setArrows(Scope scope, const QString &mode);
    void setArrowsBefore(const QString &mode) { m_arrowsBefore = mode; }   // from an older version

    // START, SELECT, the arrows and Esc stay what they are, or there is no way out of a game.
    static bool canBeAssigned(uint32_t key);

private:
    struct Layer {
        Map keys;
        QString arrows;
        bool empty() const { return keys.empty() && arrows.isEmpty(); }
    };

    static Layer layerFrom(const QJsonObject &object);
    QString id(Scope scope) const { return scope == System ? m_system : m_system + QLatin1Char('/') + m_game; }
    void save(Scope scope) const;

    Map m_base;
    bool m_usersOwn = false;
    QString m_path;
    QString m_system;
    QString m_game;
    QString m_arrowsBefore;
    Layer m_layers[2];
};

} // namespace konsolos
