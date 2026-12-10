#pragma once
#include <QByteArray>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// OpenGeoData Niedersachsen (LGLN): 1-km-Kacheln, ETRS89/UTM32, Kachelname "<x>_<y>" in km.
namespace OpenDataNI {

inline const QString kDgmSearchUrl = QStringLiteral("https://dgm.stac.lgln.niedersachsen.de/search");
inline const QString kLod2BaseUrl = QStringLiteral("https://lod2.s3.eu-de.cloud-object-storage.appdomain.cloud/");

inline QString lod2Url(const QString& cell)
{
    return kLod2BaseUrl + QStringLiteral("LoD2_32_%1_1_ni.gml").arg(cell);
}

// DGM1-Kennungen tragen das Befliegungsjahr (dgm1_32_<x>_<y>_1_ni_<jahr>) und der Speicherpfad den Lieferordner;
// beides wird über die STAC-Suche aufgelöst. Gefragt wird nach allen möglichen Jahren in einer Anfrage.
inline QString dgmSearchUrl(const QString& cell, int firstYear = 2008, int lastYear = QDate::currentDate().year() + 1)
{
    QStringList ids;
    for (int year = firstYear; year <= lastYear; ++year) {
        ids << QStringLiteral("dgm1_32_%1_1_ni_%2").arg(cell).arg(year);
    }
    return kDgmSearchUrl + QStringLiteral("?collections=dgm1&limit=100&ids=") + ids.join(',');
}

// Download-Adresse des neuesten DGM1-Stands aus einer STAC-Antwort, sonst leer.
inline QString latestDgmHref(const QByteArray& stacJson)
{
    QString bestHref;
    QString bestDate;
    const QJsonArray features = QJsonDocument::fromJson(stacJson).object().value("features").toArray();
    for (const QJsonValue& value : features) {
        const QJsonObject feature = value.toObject();
        const QString date = feature.value("properties").toObject().value("datetime").toString();
        const QString href = feature.value("assets").toObject().value("dgm1-tif").toObject().value("href").toString();
        if (!href.isEmpty() && (bestHref.isEmpty() || date > bestDate)) {
            bestHref = href;
            bestDate = date;
        }
    }
    return bestHref;
}

} // namespace OpenDataNI
