#pragma once
#include <QObject>
#include <QString>
#include <QWidget>
#include <QSet>
#include <QJsonObject>

class IDownloadPlugin : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual ~IDownloadPlugin() {}
    virtual QString pluginName() const = 0;
    virtual QWidget* settingsWidget(QWidget* parent = nullptr) = 0;
    virtual void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) = 0;
    virtual void cancelDownloads() = 0;
    // LAZ-Klassen der Vegetation in den Daten dieses Plugins (z. B. "1,20").
    // Leer: die Einstellung "vegetation/classification" gilt.
    virtual QString vegetationClassification() const { return QString(); }
    // Standardimplementierung für isCellCovered, nutzt coveredCells
    virtual bool isCellCovered(double lon, double lat) const ;
    // Generische Funktion zum Laden der coveredCells aus einer JSON-Datei
    void loadCoveredCellsFromJson(const QString& jsonFilePath);
    // coveredCells aus den eingebetteten Plugin-Metadaten (QPluginLoader::metaData()["MetaData"]).
    void loadCoveredCellsFromMetaData(const QJsonObject& metaData);
signals:
    void statusMessage(const QString& message);
    void downloadFinished(const QStringList& cellNames, bool success);

protected:
    QSet<QString> coveredCells;
};
Q_DECLARE_INTERFACE(IDownloadPlugin, "openHDMap.DownloadPlugin")
