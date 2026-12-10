#pragma once
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QString>

// Dateinamen und URLs von OpenGeodata.NRW (1-km-Kacheln, ETRS89/UTM32, Kachelname "<x>_<y>" in km).
namespace OpenDataNRW {

inline const QString kBaseUrl = QStringLiteral("https://www.opengeodata.nrw.de/produkte/geobasis");
inline const QString kDgmDir = kBaseUrl + QStringLiteral("/hm/dgm1_tiff/dgm1_tiff/");
inline const QString kLazDir = kBaseUrl + QStringLiteral("/hm/3dm_l_las/3dm_l_las/");
inline const QString kLod2Dir = kBaseUrl + QStringLiteral("/3dg/lod2_gml/lod2_gml/");
inline const QString kDgmIndexUrl = kDgmDir + QStringLiteral("index.json");

// Die LAZ-Klassen 1 (unklassifiziert, u. a. Zwischenreflexionen der Vegetation) und
// 20 (Last Return nicht Boden) enthalten die Vegetation; NRW führt keine eigene Vegetationsklasse.
inline const QString kVegetationClassification = QStringLiteral("1,20");

inline QString lazUrl(const QString& cell)
{
    return kLazDir + QStringLiteral("3dm_32_%1_1_nw.laz").arg(cell);
}

inline QString lod2Url(const QString& cell)
{
    return kLod2Dir + QStringLiteral("LoD2_32_%1_1_NW.gml").arg(cell);
}

// DGM1-Dateinamen tragen das Befliegungsjahr (dgm1_32_<x>_<y>_1_nw_<jahr>.tif) und
// werden deshalb aus dem Index des Portals ermittelt: Kachelname -> Dateiname.
inline QHash<QString, QString> parseDgmIndex(const QByteArray& indexJson)
{
    static const QRegularExpression re(QStringLiteral(R"(^dgm1_32_(\d+_\d+)_1_nw_\d{4}\.tif$)"));
    QHash<QString, QString> files;
    const QJsonArray datasets = QJsonDocument::fromJson(indexJson).object().value("datasets").toArray();
    for (const QJsonValue& dataset : datasets) {
        const QJsonArray entries = dataset.toObject().value("files").toArray();
        for (const QJsonValue& entry : entries) {
            const QString name = entry.toObject().value("name").toString();
            const QRegularExpressionMatch match = re.match(name);
            if (match.hasMatch()) {
                files.insert(match.captured(1), name);
            }
        }
    }
    return files;
}

} // namespace OpenDataNRW
