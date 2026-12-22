#ifndef KONSOLOSTERM_TERMINALSETTINGS_H
#define KONSOLOSTERM_TERMINALSETTINGS_H

#include <QObject>
#include <QSettings>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class TerminalSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY fontSizeChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString cursorStyle READ cursorStyle WRITE setCursorStyle NOTIFY cursorStyleChanged)
    Q_PROPERTY(QString keybarMode READ keybarMode WRITE setKeybarMode NOTIFY keybarModeChanged)
    Q_PROPERTY(QStringList fontFamilies READ fontFamilies CONSTANT)
    Q_PROPERTY(QVariantList fontSizes READ fontSizes CONSTANT)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY themesChanged)

public:
    explicit TerminalSettings(QObject *parent = nullptr);

    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString &family);

    int fontSize() const { return m_fontSize; }
    void setFontSize(int size);

    QString theme() const { return m_theme; }
    void setTheme(const QString &theme);

    QString cursorStyle() const { return m_cursorStyle; }
    void setCursorStyle(const QString &style);

    QString keybarMode() const { return m_keybarMode; }
    void setKeybarMode(const QString &mode);

    QStringList fontFamilies() const { return m_fontFamilies; }
    QVariantList fontSizes() const { return m_fontSizes; }
    QVariantList themes() const { return m_themes; }

    Q_INVOKABLE bool fontAvailable(const QString &family) const;
    Q_INVOKABLE QString resolvedFamily(const QString &family) const;
    Q_INVOKABLE int lineHeightFor(int size) const;
    Q_INVOKABLE QSize gridFor(const QString &family, int size, int width, int height) const;
    Q_INVOKABLE QVariantMap themeInfo(const QString &id) const;

signals:
    void fontFamilyChanged();
    void fontSizeChanged();
    void themeChanged();
    void themesChanged();
    void cursorStyleChanged();
    void keybarModeChanged();

private:
    bool themeValid(const QString &id) const;
    QString themeName(const QString &id) const;
    QVariantList buildThemes() const;
    void writeValue(const QString &key, const QVariant &value);

    QSettings m_settings;
    QString m_fontFamily = QStringLiteral("JetBrains Mono");
    QString m_theme = QStringLiteral("system");
    QString m_cursorStyle = QStringLiteral("block");
    QString m_keybarMode = QStringLiteral("auto");
    QStringList m_fontFamilies;
    QVariantList m_fontSizes;
    QVariantList m_themes;
    int m_fontSize = 13;
};

#endif
