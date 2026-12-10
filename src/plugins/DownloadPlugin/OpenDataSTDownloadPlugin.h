#pragma once
#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include "IDownloadPlugin.h"
#include "TileFileDownloader.h"

class QNetworkAccessManager;
class QNetworkReply;

// Download von DGM1 (WCS, kachelgenau) und LoD2 (CityGML, 2-km-Kacheln) aus dem Geodatenportal Sachsen-Anhalt.
// Laserpunktwolken gibt es dort nur für einzelne Gebiete als Großpakete; Vegetation entfällt daher.
class OpenDataSTDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataSTDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataSTDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataSTDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;

private:
    void requestTileIndex();
    void prepareNext();
    void startDownloads();
    void processAndFinish(bool downloadOk);
    void finish(bool success);

    QNetworkAccessManager* manager;
    QPointer<TileFileDownloader> downloader;
    QPointer<QNetworkReply> pendingReply;
    QHash<QString, QString> tileIds; // 2-km-LoD2-Kachel -> ID des Kartendownloaders, einmal je Sitzung geladen

    // Laufender Download
    QString rawDir;
    QStringList cells;
    QStringList prepareKeys;
    QList<TileFileDownloader::Job> jobs;
    bool running = false;
    bool lod2Failed = false;
    bool cancelled = false;
    int generation = 0; // verwirft Antworten abgebrochener Läufe
};
