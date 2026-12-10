#pragma once
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

// Geodatenportal des LVermGeo Sachsen-Anhalt, ETRS89/UTM32, Kachelname "<x>_<y>" in km.
// DGM1: WCS 2.0.1, kachelgenau je 1-km-Zelle (Raster auf ganzen Metern, keine Neuabtastung).
// LoD2: CityGML in 2-km-Kacheln (gerade x und y) über den Kartendownloader: Kachel-ID aus der
// Downloadseite, "prepare" erzeugt ein ZIP und liefert dessen Download-Link.
namespace OpenDataST {

inline const QString kWcsUrl = QStringLiteral("https://www.geodatenportal.sachsen-anhalt.de/ows_WCS_ST_DGM1");
inline const QString kSite = QStringLiteral("https://www.lvermgeo.sachsen-anhalt.de/");
inline const QString kLod2PageUrl = kSite + QStringLiteral("de/gdp-download-lod2.html");
inline const QString kLod2PrepareUrl = kSite + QStringLiteral("de/mod/4,1965,501/ajax/1/prepare/");

inline bool parseCell(const QString& cell, int* x, int* y)
{
    const QStringList parts = cell.split('_');
    if (parts.size() != 2) {
        return false;
    }
    bool okX = false;
    bool okY = false;
    *x = parts[0].toInt(&okX);
    *y = parts[1].toInt(&okY);
    return okX && okY;
}

// GetCoverage für genau eine 1-km-Zelle.
inline QString dgmUrl(const QString& cell)
{
    int x = 0;
    int y = 0;
    if (!parseCell(cell, &x, &y)) {
        return QString();
    }
    return kWcsUrl + QStringLiteral("?SERVICE=WCS&VERSION=2.0.1&REQUEST=GetCoverage&COVERAGEID=Coverage1"
                                    "&FORMAT=image/tiff&SUBSET=x(%1,%2)&SUBSET=y(%3,%4)")
                         .arg(x * 1000).arg((x + 1) * 1000).arg(y * 1000).arg((y + 1) * 1000);
}

// 2-km-LoD2-Kachel (gerade Koordinaten), die die Zelle enthält.
inline QString archiveKey(const QString& cell)
{
    int x = 0;
    int y = 0;
    if (!parseCell(cell, &x, &y)) {
        return QString();
    }
    return QStringLiteral("%1_%2").arg(x - (x % 2)).arg(y - (y % 2));
}

inline QString lod2FileName(const QString& key) { return QStringLiteral("LoD2_32_%1_2_ST.gml").arg(key); }

inline QString prepareUrl(const QString& id)
{
    return kLod2PrepareUrl + QStringLiteral("?items=%1&format=zip").arg(id);
}

// Kachelindex des Kartendownloaders: 2-km-Kachel "<x>_<y>" -> Kachel-ID.
// Die Downloadseite übergibt ihn als GeoJSON-Text an MapDownloadSelector(...); "label" ist "32<xxx><yyyy>".
inline QHash<QString, QString> parseTileIndex(const QByteArray& html)
{
    QHash<QString, QString> ids;
    const int call = html.indexOf("MapDownloadSelector(");
    if (call < 0) {
        return ids;
    }
    const int begin = html.indexOf("'{", call);
    const int end = begin < 0 ? -1 : html.indexOf("}'", begin);
    if (begin < 0 || end < 0) {
        return ids;
    }
    const QJsonArray features =
        QJsonDocument::fromJson(html.mid(begin + 1, end - begin)).object().value("features").toArray();
    for (const QJsonValue& value : features) {
        const QJsonObject props = value.toObject().value("properties").toObject();
        const QString label = props.value("label").toString();
        const QString id = props.value("id").toString();
        if (label.size() != 9 || !label.startsWith("32") || id.isEmpty()) {
            continue;
        }
        bool okX = false;
        bool okY = false;
        const int x = label.mid(2, 3).toInt(&okX);
        const int y = label.mid(5, 4).toInt(&okY);
        if (okX && okY) {
            ids.insert(QStringLiteral("%1_%2").arg(x).arg(y), id);
        }
    }
    return ids;
}

// Die Antwort von "prepare" ist der Download-Link als Text. Nur Links auf dieselbe Website werden übernommen.
inline QUrl downloadLinkFromPrepare(const QByteArray& body)
{
    const QUrl url(QString::fromUtf8(body).trimmed());
    const QUrl site(kSite);
    if (!url.isValid() || url.scheme() != "https" || url.host() != site.host() || !url.path().contains("/download/")) {
        return QUrl();
    }
    return url;
}

// Der WCS antwortet mit multipart/related (GML-Beschreibung + GeoTIFF). Liefert das GeoTIFF;
// eine Antwort, die bereits ein TIFF ist, kommt unverändert zurück. Sonst leer (z. B. Fehlermeldung).
inline QByteArray extractTiff(const QByteArray& response)
{
    auto isTiff = [](const QByteArray& data) {
        return data.startsWith(QByteArray("II*\0", 4)) || data.startsWith(QByteArray("MM\0*", 4));
    };
    if (isTiff(response)) {
        return response;
    }
    if (!response.startsWith("--")) {
        return QByteArray();
    }
    const int lineEnd = response.indexOf('\n');
    if (lineEnd < 0) {
        return QByteArray();
    }
    const QByteArray boundary = "\n" + response.left(lineEnd).trimmed();
    int pos = lineEnd + 1;
    while (pos < response.size()) {
        const int next = response.indexOf(boundary, pos);
        QByteArray part = response.mid(pos, next < 0 ? -1 : next - pos);
        int headerEnd = part.indexOf("\r\n\r\n");
        int separator = 4;
        if (headerEnd < 0) {
            headerEnd = part.indexOf("\n\n");
            separator = 2;
        }
        if (headerEnd >= 0 && part.left(headerEnd).toLower().contains("content-type: image/tiff")) {
            // Binärdaten: Ende ist die letzte Grenze, nicht eine zufällig gleiche Bytefolge im TIFF.
            const int bodyStart = pos + headerEnd + separator;
            const int bodyEnd = response.lastIndexOf(boundary);
            QByteArray body = response.mid(bodyStart, bodyEnd > bodyStart ? bodyEnd - bodyStart : -1);
            if (body.endsWith('\r')) {
                body.chop(1);
            }
            return isTiff(body) ? body : QByteArray();
        }
        if (next < 0) {
            break;
        }
        pos = next + boundary.size();
        const int partStart = response.indexOf('\n', pos);
        if (partStart < 0) {
            break;
        }
        pos = partStart + 1;
    }
    return QByteArray();
}

} // namespace OpenDataST
