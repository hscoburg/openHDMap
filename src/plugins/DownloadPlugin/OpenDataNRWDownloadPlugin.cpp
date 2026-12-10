#include "OpenDataNRWDownloadPlugin.h"
#include "OpenDataNRWTiles.h"
#include <QCoreApplication>
#include <QDebug>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVBoxLayout>

OpenDataNRWDownloadPlugin::OpenDataNRWDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent), manager(new QNetworkAccessManager(this))
{
    const QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataNRWDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataNRWDownloadPlugin::~OpenDataNRWDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataNRWDownloadPlugin::pluginName() const {
    return "OpenDataNRWDownloader";
}

QWidget* OpenDataNRWDownloadPlugin::settingsWidget(QWidget* parent) {
    auto* widget = new QWidget(parent);
    auto* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM1, LAZ, and CityGML LoD2 from OpenGeodata.NRW for the selected cells."));
    return widget;
}

QString OpenDataNRWDownloadPlugin::vegetationClassification() const {
    return OpenDataNRW::kVegetationClassification;
}

void OpenDataNRWDownloadPlugin::downloadData(QWidget*, const QString& workingDir, const QStringList& cellNames) {
    if (workingDir.isEmpty()) {
        emit statusMessage("Error: working directory is not set.");
        emit downloadFinished(cellNames, false);
        return;
    }
    cancelDownloads();

    if (!dgmFiles.isEmpty()) {
        startDownloads(workingDir, cellNames);
        return;
    }

    // Die DGM1-Dateinamen enthalten das Befliegungsjahr; sie stehen im Index des Portals.
    emit statusMessage("Loading NRW DGM1 index");
    QNetworkRequest request{QUrl(OpenDataNRW::kDgmIndexUrl)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    indexReply = manager->get(request);
    QNetworkReply* reply = indexReply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, workingDir, cellNames]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qWarning() << "[OpenDataNRWDownloadPlugin] Index nicht ladbar:" << reply->errorString();
            emit statusMessage("Error: NRW DGM1 index could not be loaded.");
            emit downloadFinished(cellNames, false);
            return;
        }
        dgmFiles = OpenDataNRW::parseDgmIndex(reply->readAll());
        qDebug() << "[OpenDataNRWDownloadPlugin] DGM1-Index:" << dgmFiles.size() << "Kacheln";
        startDownloads(workingDir, cellNames);
    });
}

void OpenDataNRWDownloadPlugin::startDownloads(const QString& workingDir, const QStringList& cellNames) {
    const QString saveDir = workingDir + "/MapData_raw/";
    QList<TileFileDownloader::Job> jobs;
    bool missingDgm = false;
    for (const QString& cell : cellNames) {
        const QString dgmFile = dgmFiles.value(cell);
        if (dgmFile.isEmpty()) {
            qWarning() << "[OpenDataNRWDownloadPlugin] Keine DGM1-Kachel im Index für" << cell;
            missingDgm = true;
        } else {
            jobs.append({OpenDataNRW::kDgmDir + dgmFile, saveDir + "gtiff/" + cell + ".tif", "GeoTIFF", cell});
        }
        jobs.append({OpenDataNRW::lazUrl(cell), saveDir + "laz/" + cell + ".laz", "LAZ", cell});
        // Kacheln ohne Gebäude haben keine LoD2-Datei.
        jobs.append({OpenDataNRW::lod2Url(cell), saveDir + "glm/" + cell + ".gml", "GML", cell, true});
    }

    downloader = new TileFileDownloader(manager, this);
    connect(downloader, &TileFileDownloader::statusMessage, this, &OpenDataNRWDownloadPlugin::statusMessage);
    connect(downloader, &TileFileDownloader::finished, this, [this, cellNames, missingDgm](bool success) {
        emit downloadFinished(cellNames, success && !missingDgm);
        if (downloader) {
            downloader->deleteLater();
            downloader = nullptr;
        }
    });
    downloader->start(jobs);
}

void OpenDataNRWDownloadPlugin::cancelDownloads() {
    if (indexReply) {
        indexReply->abort();
    }
    if (downloader) {
        downloader->cancel();
    }
}
