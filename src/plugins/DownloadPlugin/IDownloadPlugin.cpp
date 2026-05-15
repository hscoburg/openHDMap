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
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonObject obj = doc.object();
    QJsonArray arr = obj["coveredCells"].toArray();
    for (const QJsonValue& v : arr) {
        coveredCells.insert(v.toString());
    }
    qDebug() << "[IDownloadPlugin::loadCoveredCellsFromJson]" << jsonFilePath << "- coveredCells geladen:" << coveredCells.size();
}