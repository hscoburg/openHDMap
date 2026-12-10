#include "OpenDataBWArchive.h"
#include "OpenDataBWTiles.h"
#include "XyzToGeoTiff.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cpl_string.h>
#include <cpl_vsi.h>
#include <gdal_priv.h>

QStringList extractBWArchive(const QString& zipPath, const QString& rawDir, QStringList* errors)
{
    GDALAllRegister();
    QStringList cells;
    const QByteArray root = QByteArray("/vsizip/") + QFileInfo(zipPath).absoluteFilePath().toUtf8();
    char** entries = VSIReadDirRecursive(root.constData());
    if (!entries) {
        errors->append(QStringLiteral("Archiv nicht lesbar: %1").arg(zipPath));
        return cells;
    }
    QDir().mkpath(rawDir + "/gtiff");
    QDir().mkpath(rawDir + "/glm");
    for (int i = 0; entries[i] != nullptr; ++i) {
        const QString entry = QString::fromUtf8(entries[i]);
        const QString fileName = QFileInfo(entry).fileName();
        const QByteArray source = root + '/' + QByteArray(entries[i]);
        QString error;

        const QString dgmCell = OpenDataBW::cellFromDgmEntry(fileName);
        if (!dgmCell.isEmpty()) {
            const QString target = rawDir + "/gtiff/" + dgmCell + ".tif";
            if (QFile::exists(target) || convertXyzToGeoTiff(source, target, &error)) {
                cells << dgmCell;
            } else {
                errors->append(error);
            }
            continue;
        }

        const QString lod2Cell = OpenDataBW::cellFromLod2Entry(fileName);
        if (!lod2Cell.isEmpty()) {
            const QString target = rawDir + "/glm/" + lod2Cell + ".gml";
            if (QFile::exists(target) || copyVsiFile(source, target, &error)) {
                cells << lod2Cell;
            } else {
                errors->append(error);
            }
        }
    }
    CSLDestroy(entries);
    cells.removeDuplicates();
    return cells;
}
