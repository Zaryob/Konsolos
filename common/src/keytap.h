// Alt çubuktaki tuş ipucuna dokununca o tuşu basılmış gibi gönderir.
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

    // Tek bir tuşa karşılık gelmeyen ipuçlarında ("L/R", "1–6") false.
    Q_INVOKABLE static bool canSend(const QString &key);
    Q_INVOKABLE static bool send(const QString &key);
};
