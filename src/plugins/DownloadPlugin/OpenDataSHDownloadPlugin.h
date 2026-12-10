#pragma once
#include <QHash>
#include <QPointer>
#include <QString>
#include "IDownloadPlugin.h"
#include "TileFileDownloader.h"

class QNetworkAccessManager;
class QNetworkReply;

// Download von DGM1 (XYZ, in GeoTIFF umgewandelt) und LoD2 (CityGML) aus dem Downloadportal Schleswig-Holstein.
// Laserpunktwolken sind dort keine frei herunterladbaren Open Data; Vegetation entfällt daher.
class OpenDataSHDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataSHDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataSHDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataSHDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;

private:
    void loadIndex(const QString& url, QHash<QString, QString>* target, const QString& workingDir, const QStringList& cellNames);
    void startDownloads(const QString& workingDir, const QStringList& cellNames);
    void convertAndFinish(const QString& rawDir, const QStringList& cellNames, bool downloadOk);

    QNetworkAccessManager* manager;
    QPointer<TileFileDownloader> downloader;
    QList<QPointer<QNetworkReply>> indexReplies;
    QHash<QString, QString> dgmLinks;  // Kachelname -> Link, aus dem GeoJSON-Index
    QHash<QString, QString> lod2Links;
    QStringList indexCells; // Zellen des laufenden Index-Abrufs
    int pendingIndexes = 0;
    int generation = 0; // verwirft Antworten abgebrochener Läufe
    bool indexFailed = false;
    bool cancelled = false;
};
