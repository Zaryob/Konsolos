// The cheat codes of one game, in the .cht format of RetroArch, so that its files can be used.
#pragma once

#include <QList>
#include <QPair>
#include <QString>

namespace konsolos {

struct Cheat {
    QString name;
    QString code;                          // several parts are joined with +
    bool on = false;
    QList<QPair<QString, QString>> rest;   // what else the file says about it; kept as it is
};

class CheatList {
public:
    // The user's own file is <dataDir>/cheats/<system>/<title>.cht. Until there is one, the
    // file next to the game is read: <folder of the game>/cheats/<name of the game>.cht.
    void open(const QString &dataDir, const QString &system, const QString &title, const QString &gamePath);

    const QList<Cheat> &cheats() const { return m_cheats; }
    int active() const;

    // False if nothing was changed: an empty code, or it could not be written.
    bool add(const QString &name, const QString &code);
    bool remove(int index);
    bool set(int index, bool on);

    static QList<Cheat> parse(const QByteArray &text);
    static QByteArray print(const QList<Cheat> &cheats);

private:
    bool store(const QList<Cheat> &next);

    QString m_path;
    QList<Cheat> m_cheats;
};

} // namespace konsolos
