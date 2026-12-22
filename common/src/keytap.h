// Tapping a key hint in the bottom bar sends that key as if it had been pressed.
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class KeyTap : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
public:
    using QObject::QObject;

    // False for hints that do not stand for a single key ("L/R", "1–6").
    Q_INVOKABLE static bool canSend(const QString &key);
    Q_INVOKABLE static bool send(const QString &key);
};
