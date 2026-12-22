#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QStringList>

// Which apps stand on the home screen, and in which order: [home] tiles in
// konsolos.conf. Everything else is listed on the Apps screen.
class HomeLayout : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QStringList chosen READ chosen NOTIFY chosenChanged)

public:
    static constexpr int kSlots = 6;

    explicit HomeLayout(QObject *parent = nullptr);

    QStringList chosen() const { return m_chosen; }

    // The ids to show, given every app there is. A chosen app that is not there (for
    // example removed) leaves its place to the first app that is not on the home screen;
    // the stored choice is not touched.
    Q_INVOKABLE QStringList resolve(const QStringList &available) const;

    // Puts an app in a place of the shown list and stores the result. An app that is
    // already shown changes places with the one there.
    Q_INVOKABLE void place(const QStringList &shown, int slot, const QString &id);

signals:
    void chosenChanged();

private:
    QStringList m_chosen;
};
