#pragma once
#include <QByteArray>
#include <QString>

// Wandelt ein regelmäßiges XYZ-Raster (Werte in den Pixelmitten) in ein GeoTIFF mit EPSG:25832 um.
// source ist ein GDAL-Pfad, auch innerhalb eines Archivs (/vsizip/...). Die Zieldatei entsteht erst nach
// erfolgreicher Umwandlung.
bool convertXyzToGeoTiff(const QByteArray& source, const QString& target, QString* error);

// Wie convertXyzToGeoTiff, aber für ein beliebiges GDAL-Rasterformat (driver, z. B. "GTiff").
// noData != nullptr setzt diesen Wert als NoData des Ziels.
bool convertRasterToGeoTiff(const QByteArray& source, const QString& target, const char* driver,
                            const double* noData, QString* error);

// Kopiert eine Datei aus einem GDAL-Pfad (z. B. /vsizip/archiv.zip/datei.gml) nach target.
bool copyVsiFile(const QByteArray& source, const QString& target, QString* error);
