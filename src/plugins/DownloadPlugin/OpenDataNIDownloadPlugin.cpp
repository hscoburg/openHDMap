#include "OpenDataNIDownloadPlugin.h"
#include "OpenDataNITiles.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVBoxLayout>

OpenDataNIDownloadPlugin::OpenDataNIDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent), manager(new QNetworkAccessManager(this))
{
    const QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataNIDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataNIDownloadPlugin::~OpenDataNIDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataNIDownloadPlugin::pluginName() const {
    return "OpenDataNIDownloader";
}

QWidget* OpenDataNIDownloadPlugin::settingsWidget(QWidget* parent) {
    auto* widget = new QWidget(parent);
    auto* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM1 and CityGML LoD2 from OpenGeoData Niedersachsen (LGLN). "
                                 "No point clouds are available, so no vegetation can be created."));
    return widget;
}

void OpenDataNIDownloadPlugin::downloadData(QWidget*, const QString& workingDir, const QStringList& cellNames) {
    if (workingDir.isEmpty()) {
        emit statusMessage("Error: working directory is not set.");
        emit downloadFinished(cellNames, false);
        return;
    }
    cancelDownloads();
    searchReplies.clear();
    pendingJobs.clear();
    searchFailed = false;
    pendingSearches = 0;

    const QString saveDir = workingDir + "/MapData_raw/";
    QStringList dgmCells;
    for (const QString& cell : cellNames) {
        // Kacheln ohne Gebäude haben keine LoD2-Datei.
        pendingJobs.append({OpenDataNI::lod2Url(cell), saveDir + "glm/" + cell + ".gml", "GML", cell, true});
        const QString tif = saveDir + "gtiff/" + cell + ".tif";
        if (!QFile::exists(tif)) {
            dgmCells << cell;
        }
    }
    if (dgmCells.isEmpty()) {
        startDownloads(cellNames);
        return;
    }

    // Speicherort und Jahr des DGM1 je Zelle über die STAC-Suche bestimmen.
    emit statusMessage("Searching DGM1 tiles (LGLN STAC)");
    pendingSearches = dgmCells.size();
    searchCells = cellNames;
    const int gen = generation;
    for (const QString& cell : dgmCells) {
        QNetworkRequest request{QUrl(OpenDataNI::dgmSearchUrl(cell))};
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply* reply = manager->get(request);
        searchReplies.append(reply);
        connect(reply, &QNetworkReply::finished, this, [this, reply, cell, saveDir, cellNames, gen]() {
            reply->deleteLater();
            if (gen != generation) {
                return; // Suchlauf wurde abgebrochen
            }
            const QString href = reply->error() == QNetworkReply::NoError
                ? OpenDataNI::latestDgmHref(reply->readAll())
                : QString();
            if (href.isEmpty()) {
                qWarning() << "[OpenDataNIDownloadPlugin] Kein DGM1 gefunden für" << cell << reply->errorString();
                searchFailed = true;
            } else {
                pendingJobs.prepend({href, saveDir + "gtiff/" + cell + ".tif", "GeoTIFF", cell});
            }
            if (--pendingSearches == 0) {
                searchCells.clear();
                startDownloads(cellNames);
            }
        });
    }
}

void OpenDataNIDownloadPlugin::startDownloads(const QStringList& cellNames) {
    downloader = new TileFileDownloader(manager, this);
    connect(downloader, &TileFileDownloader::statusMessage, this, &OpenDataNIDownloadPlugin::statusMessage);
    connect(downloader, &TileFileDownloader::finished, this, [this, cellNames](bool success) {
        emit downloadFinished(cellNames, success && !searchFailed);
        if (downloader) {
            downloader->deleteLater();
            downloader = nullptr;
        }
    });
    downloader->start(pendingJobs);
}

void OpenDataNIDownloadPlugin::cancelDownloads() {
    ++generation;
    for (const auto& reply : searchReplies) {
        if (reply) {
            reply->abort();
        }
    }
    searchReplies.clear();
    if (!searchCells.isEmpty()) {
        // Abbruch während der Suche: der Download startet nicht mehr.
        const QStringList cells = searchCells;
        searchCells.clear();
        pendingSearches = 0;
        emit downloadFinished(cells, false);
    }
    if (downloader) {
        downloader->cancel();
    }
}
