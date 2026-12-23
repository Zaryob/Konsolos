// The sound outputs PipeWire knows, and which one is in use. Read with pw-dump, chosen with
// wpctl; WirePlumber remembers the choice.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QProcess;

class AudioOutputs : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // While true the list is read again every two seconds.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    // { id, name, label, bluetooth, address, codec, profile, rate, delay, current }
    // delay: milliseconds PipeWire expects between a sample and its sound, 0 when unknown.
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)

public:
    explicit AudioOutputs(QObject *parent = nullptr);

    bool active() const { return m_active; }
    void setActive(bool active);
    QVariantList outputs() const { return m_outputs; }
    QVariantMap current() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void select(int id);
    // The first output that is not a Bluetooth device; false when there is none.
    Q_INVOKABLE bool selectSpeaker();

    // The sinks in the JSON that pw-dump prints.
    static QVariantList parse(const QByteArray &json);
    static QString codecName(const QString &codec);

signals:
    void activeChanged();
    void changed();
    void selectFailed();

private:
    void apply(const QVariantList &outputs);

    bool m_active = false;
    bool m_again = false;
    QVariantList m_outputs;
    QProcess *m_dump = nullptr;
    QTimer m_timer;
};
