#pragma once

#include <QColor>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>

// One resolved theme: every token the shell and the console need.
struct ThemeData {
    QString id;
    QString name;
    bool dark = true;
    QString terminal;
    QMap<QString, QColor> colors;
};

// Builds a complete theme. Missing core colours come from `base`, the rest is derived.
ThemeData themeFromJson(const QString &id, const QJsonObject &json, const QJsonObject &base,
                        QStringList *warnings = nullptr);

// a * (1 - t) + b * t per sRGB channel, rounded.
QColor mixColors(const QColor &a, const QColor &b, double t);

// WCAG 2.x contrast ratio, between 1 and 21.
double contrastRatio(const QColor &a, const QColor &b);
