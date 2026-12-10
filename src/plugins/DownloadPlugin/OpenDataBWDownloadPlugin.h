#pragma once
#include <QPointer>
#include <QString>
#include "IDownloadPlugin.h"
#include "TileFileDownloader.h"

class QNetworkAccessManager;

// Download von DGM1 und LoD2 aus dem LGL Open GeoData Portal Baden-Württemberg.
// Laserpunktwolken sind dort keine frei herunterladbaren Open Data; Vegetation entfällt daher.
class OpenDataBWDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataBWDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataBWDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataBWDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;

private:
    void extractAndFinish(const QString& rawDir, const QStringList& archives, const QStringList& cellNames, bool downloadOk);

    QNetworkAccessManager* manager;
    QPointer<TileFileDownloader> downloader;
    bool cancelled = false;
};
