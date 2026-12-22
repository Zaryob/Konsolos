#pragma once

#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "themecolors.h"

class QFileSystemWatcher;
class QJSEngine;
class QQmlEngine;
class QTimer;

// Loads themes from the resources and the user's config folder, applies the current one.
class ThemeStore : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QString terminal READ terminal NOTIFY changed)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY themesChanged)

public:
    explicit ThemeStore(QObject *parent = nullptr);

    static ThemeStore *instance();
    static ThemeStore *create(QQmlEngine *engine, QJSEngine *jsEngine);

    QVariantMap colors() const { return m_colors; }
    QString current() const { return m_current; }
    bool dark() const { return m_dark; }
    QString terminal() const { return m_terminal; }
    QVariantList themes() const { return m_themes; }

    Q_INVOKABLE bool select(const QString &id);
    Q_INVOKABLE void refresh();

signals:
    void changed();
    void themesChanged();

private:
    static QString builtinName(const QString &id);

    void loadBuiltins();
    void loadUserThemes();
    void report(const QString &problem);
    void apply(const QString &requested);
    void rebuildThemes();
    void updateWatchers();
    void scheduleRefresh();

    QString m_settingsPath;
    QJsonObject m_base;
    QMap<QString, ThemeData> m_builtins;
    QMap<QString, ThemeData> m_userThemes;
    QVariantMap m_colors;
    QVariantList m_themes;
    QString m_current;
    QString m_terminal = QStringLiteral("night");
    bool m_dark = true;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_timer = nullptr;
    QSet<QString> m_reported;
};
