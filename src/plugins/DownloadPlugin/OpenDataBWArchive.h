#pragma once
#include <QString>
#include <QStringList>

// Entpackt ein Archiv des LGL-Portals in das Rohdatenverzeichnis:
// DGM1-XYZ -> gtiff/<zelle>.tif (GeoTIFF, EPSG:25832), LoD2-GML -> glm/<zelle>.gml.
// Vorhandene Zieldateien bleiben unverändert. Liefert die Zellen, für die eine Datei geschrieben wurde
// oder schon vorlag; Fehler landen in errors.
QStringList extractBWArchive(const QString& zipPath, const QString& rawDir, QStringList* errors);
