#pragma once
#include <QPair>
#include <QRegularExpression>
#include <QString>

// Dateinamen und URLs des LGL Open GeoData Portals Baden-Württemberg.
// Die Downloads sind 2-km-Kacheln (ZIP) mit ungerader x- und gerader y-Koordinate (km, ETRS89/UTM32);
// jede ZIP enthält die vier 1-km-Kacheln als eigene Dateien.
namespace OpenDataBW {

inline const QString kBaseUrl = QStringLiteral("https://opengeodata.lgl-bw.de/data/");

// 2-km-Kachel, die die 1-km-Zelle "<x>_<y>" enthält.
inline QPair<int, int> archiveTile(int x, int y)
{
    const int x0 = (x % 2 != 0) ? x : x - 1;
    const int y0 = (y % 2 == 0) ? y : y - 1;
    return {x0, y0};
}

inline QString archiveKey(const QString& cell)
{
    const QStringList parts = cell.split('_');
    if (parts.size() != 2) {
        return QString();
    }
    const auto tile = archiveTile(parts[0].toInt(), parts[1].toInt());
    return QStringLiteral("%1_%2").arg(tile.first).arg(tile.second);
}

inline QString dgmArchiveName(const QString& key) { return QStringLiteral("dgm1_32_%1_2_bw.zip").arg(key); }
inline QString lod2ArchiveName(const QString& key) { return QStringLiteral("LoD2_32_%1_2_bw.zip").arg(key); }
inline QString dgmArchiveUrl(const QString& key) { return kBaseUrl + QStringLiteral("dgm/") + dgmArchiveName(key); }
inline QString lod2ArchiveUrl(const QString& key) { return kBaseUrl + QStringLiteral("lod2/") + lod2ArchiveName(key); }

// 1-km-Dateien in den Archiven: Kachelname aus dem Dateinamen, sonst leer.
inline QString cellFromDgmEntry(const QString& fileName)
{
    static const QRegularExpression re(QStringLiteral(R"(^dgm1_32_(\d+_\d+)_1_bw_\d{4}\.xyz$)"));
    const auto match = re.match(fileName);
    return match.hasMatch() ? match.captured(1) : QString();
}

inline QString cellFromLod2Entry(const QString& fileName)
{
    static const QRegularExpression re(QStringLiteral(R"(^LoD2_32_(\d+_\d+)_1_BW\.gml$)"));
    const auto match = re.match(fileName);
    return match.hasMatch() ? match.captured(1) : QString();
}

} // namespace OpenDataBW
