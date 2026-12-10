#pragma once
#include <QList>
#include <QPointer>
#include <QString>
#include "IDownloadPlugin.h"
#include "TileFileDownloader.h"

class QNetworkAccessManager;
class QNetworkReply;

// Download von DGM1 (COG) und LoD2 (CityGML) aus OpenGeoData Niedersachsen.
// Laserpunktwolken sind dort keine frei herunterladbaren Open Data; Vegetation entfällt daher.
class OpenDataNIDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataNIDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataNIDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataNIDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;

private:
    void startDownloads(const QStringList& cellNames);

    QNetworkAccessManager* manager;
    QPointer<TileFileDownloader> downloader;
    QList<QPointer<QNetworkReply>> searchReplies;
    QList<TileFileDownloader::Job> pendingJobs;
    QStringList searchCells;
    int pendingSearches = 0;
    int generation = 0; // verwirft Antworten abgebrochener Suchläufe
    bool searchFailed = false;
};
