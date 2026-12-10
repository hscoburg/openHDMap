#include "IDownloadPlugin.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>
#include <QDir>
#include <QPluginLoader>



bool IDownloadPlugin::isCellCovered(double lon, double lat) const {
        int x = static_cast<int>(lon); // ggf. anpassen
        int y = static_cast<int>(lat); // ggf. anpassen
        QString cellName = QString("%1_%2").arg(x).arg(y);
        return coveredCells.contains(cellName);
    }

void IDownloadPlugin::loadCoveredCellsFromJson(const QString& jsonFilePath) {
    QFile file(jsonFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "[IDownloadPlugin::loadCoveredCellsFromJson] Konnte Datei nicht öffnen:" << jsonFilePath;
        return;
    }
    loadCoveredCellsFromMetaData(QJsonDocument::fromJson(file.readAll()).object());
    qDebug() << "[IDownloadPlugin::loadCoveredCellsFromJson]" << jsonFilePath << "- coveredCells geladen:" << coveredCells.size();
}

void IDownloadPlugin::loadCoveredCellsFromMetaData(const QJsonObject& metaData) {
    const QJsonArray arr = metaData.value("coveredCells").toArray();
    for (const QJsonValue& v : arr) {
        coveredCells.insert(v.toString());
    }
}