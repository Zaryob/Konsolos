#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QThread;

// Kilit ekranı parola doğrulaması. PAM çağrısı ayrı iş parçacığında yapılır;
// sonuç kuyruklu sinyalle ana iş parçacığına döner.
class PamAuth : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit PamAuth(QObject *parent = nullptr);
    ~PamAuth() override;

    bool busy() const { return m_busy; }

    Q_INVOKABLE void authenticate(const QString &password);

signals:
    void busyChanged();
    void succeeded();
    void failed(const QString &message);

private:
    void setBusy(bool busy);
    void handleResult(bool ok, const QString &message);

    QThread *m_thread = nullptr;
    QObject *m_worker = nullptr;
    bool m_busy = false;
};
