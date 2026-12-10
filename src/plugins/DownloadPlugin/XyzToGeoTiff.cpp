#include "XyzToGeoTiff.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <cpl_string.h>
#include <cpl_vsi.h>
#include <gdal_priv.h>
#include <ogr_spatialref.h>

bool convertXyzToGeoTiff(const QByteArray& source, const QString& target, QString* error)
{
    return convertRasterToGeoTiff(source, target, "XYZ", nullptr, error);
}

bool convertRasterToGeoTiff(const QByteArray& source, const QString& target, const char* driver,
                            const double* noData, QString* error)
{
    GDALAllRegister();
    const char* const allowedDrivers[] = {driver, nullptr};
    GDALDataset* src = static_cast<GDALDataset*>(
        GDALOpenEx(source.constData(), GDAL_OF_RASTER | GDAL_OF_READONLY, allowedDrivers, nullptr, nullptr));
    if (!src) {
        *error = QStringLiteral("Raster nicht lesbar: %1").arg(QString::fromUtf8(source));
        return false;
    }
    GDALDriver* gtiff = GetGDALDriverManager()->GetDriverByName("GTiff");
    QDir().mkpath(QFileInfo(target).absolutePath());
    const QString tmp = target + ".part";
    char** options = nullptr;
    options = CSLSetNameValue(options, "COMPRESS", "DEFLATE");
    options = CSLSetNameValue(options, "TILED", "YES");
    GDALDataset* dst = gtiff ? gtiff->CreateCopy(tmp.toUtf8().constData(), src, FALSE, options, nullptr, nullptr) : nullptr;
    CSLDestroy(options);
    GDALClose(src);
    if (!dst) {
        *error = QStringLiteral("GeoTIFF nicht schreibbar: %1").arg(target);
        QFile::remove(tmp);
        return false;
    }
    // Die Quellen tragen kein Koordinatensystem; die Landesdaten sind ETRS89/UTM32.
    OGRSpatialReference srs;
    srs.importFromEPSG(25832);
    dst->SetSpatialRef(&srs);
    if (noData) {
        dst->GetRasterBand(1)->SetNoDataValue(*noData);
    }
    GDALClose(dst);
    QFile::remove(target);
    if (!QFile::rename(tmp, target)) {
        *error = QStringLiteral("Umbenennen fehlgeschlagen: %1").arg(target);
        QFile::remove(tmp);
        return false;
    }
    return true;
}

bool copyVsiFile(const QByteArray& source, const QString& target, QString* error)
{
    VSILFILE* in = VSIFOpenL(source.constData(), "rb");
    if (!in) {
        *error = QStringLiteral("Archivdatei nicht lesbar: %1").arg(QString::fromUtf8(source));
        return false;
    }
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly)) {
        VSIFCloseL(in);
        *error = QStringLiteral("Datei nicht schreibbar: %1").arg(target);
        return false;
    }
    QByteArray buffer(1 << 20, Qt::Uninitialized);
    size_t n = 0;
    while ((n = VSIFReadL(buffer.data(), 1, static_cast<size_t>(buffer.size()), in)) > 0) {
        out.write(buffer.constData(), static_cast<qint64>(n));
    }
    VSIFCloseL(in);
    if (!out.commit()) {
        *error = QStringLiteral("Datei nicht schreibbar: %1").arg(target);
        return false;
    }
    return true;
}
