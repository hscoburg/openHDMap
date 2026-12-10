#pragma once
#include <QHash>
#include <QPointer>
#include <QString>
#include "IDownloadPlugin.h"
#include "TileFileDownloader.h"

class QNetworkAccessManager;
class QNetworkReply;

// Download von DGM1 (GeoTIFF), 3D-Messdaten (LAZ) und LoD2 (CityGML) aus OpenGeodata.NRW.
class OpenDataNRWDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataNRWDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataNRWDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataNRWDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;
    QString vegetationClassification() const override;

private:
    void startDownloads(const QString& workingDir, const QStringList& cellNames);

    QNetworkAccessManager* manager;
    QPointer<TileFileDownloader> downloader;
    QPointer<QNetworkReply> indexReply;
    QHash<QString, QString> dgmFiles; // Kachelname -> DGM1-Dateiname, aus dem Index des Portals
};
