// Internet radio: finds stations in the Radio Browser directory (radio-browser.info) and keeps
// the favourites in ~/.config/konsolos/radio.json. The sound itself is played by MPD.
#pragma once

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrlQuery>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

class RadioBrowser : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // A station: { id, name, url, tags, country, codec, bitrate }
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY favoritesChanged)
    Q_PROPERTY(QVariantList popular READ popular NOTIFY popularChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    // The words of the results; empty when nothing is searched.
    Q_PROPERTY(QString query READ query NOTIFY resultsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Where the popular stations are from; empty for the whole world.
    Q_PROPERTY(QString countryName READ countryName CONSTANT)

public:
    explicit RadioBrowser(QObject *parent = nullptr);

    QVariantList favorites() const { return m_favorites; }
    QVariantList popular() const { return m_popular; }
    QVariantList results() const { return m_results; }
    QString query() const { return m_query; }
    bool loading() const { return !m_reply.isNull(); }
    QString error() const { return m_error; }
    QString countryName() const;

    // Asks the directory once; later calls do nothing until the list is lost to an error.
    Q_INVOKABLE void loadPopular();
    Q_INVOKABLE void search(const QString &words);
    Q_INVOKABLE void clearSearch();

    Q_INVOKABLE bool isFavorite(const QString &id) const;
    Q_INVOKABLE void toggleFavorite(const QVariantMap &station);

    // Stations from the directory's JSON. Entries without a usable address are left out.
    static QVariantList parseStations(const QByteArray &json);

signals:
    void favoritesChanged();
    void popularChanged();
    void resultsChanged();
    void loadingChanged();
    void errorChanged();

private:
    void ask(QUrlQuery query, const std::function<void(const QVariantList &)> &done);
    void drop();
    void setError(const QString &error);
    void load();
    void save();

    QNetworkAccessManager m_net;
    QPointer<QNetworkReply> m_reply;
    QString m_server;
    QString m_path;
    QString m_country;
    QVariantList m_favorites;
    QVariantList m_popular;
    QVariantList m_results;
    QString m_query;
    QString m_error;
};
