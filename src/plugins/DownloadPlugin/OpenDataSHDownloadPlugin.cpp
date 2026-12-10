#include "OpenDataSHDownloadPlugin.h"
#include "OpenDataSHTiles.h"
#include "XyzToGeoTiff.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFutureWatcher>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>

OpenDataSHDownloadPlugin::OpenDataSHDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent), manager(new QNetworkAccessManager(this))
{
    const QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataSHDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataSHDownloadPlugin::~OpenDataSHDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataSHDownloadPlugin::pluginName() const {
    return "OpenDataSHDownloader";
}

QWidget* OpenDataSHDownloadPlugin::settingsWidget(QWidget* parent) {
    auto* widget = new QWidget(parent);
    auto* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM1 and CityGML LoD2 from the Schleswig-Holstein download portal (LVermGeo SH). "
                                 "No point clouds are available, so no vegetation can be created."));
    return widget;
}

void OpenDataSHDownloadPlugin::downloadData(QWidget*, const QString& workingDir, const QStringList& cellNames) {
    if (workingDir.isEmpty()) {
        emit statusMessage("Error: working directory is not set.");
        emit downloadFinished(cellNames, false);
        return;
    }
    cancelDownloads();
    cancelled = false;
    indexFailed = false;
    indexReplies.clear();

    // Die Download-Links stehen in zwei GeoJSON-Indizes; sie werden einmal je Sitzung geladen.
    pendingIndexes = 0;
    if (dgmLinks.isEmpty()) {
        ++pendingIndexes;
    }
    if (lod2Links.isEmpty()) {
        ++pendingIndexes;
    }
    if (pendingIndexes == 0) {
        startDownloads(workingDir, cellNames);
        return;
    }
    indexCells = cellNames;
    emit statusMessage("Loading Schleswig-Holstein tile index");
    if (dgmLinks.isEmpty()) {
        loadIndex(OpenDataSH::kDgmIndexUrl, &dgmLinks, workingDir, cellNames);
    }
    if (lod2Links.isEmpty()) {
        loadIndex(OpenDataSH::kLod2IndexUrl, &lod2Links, workingDir, cellNames);
    }
}

void OpenDataSHDownloadPlugin::loadIndex(const QString& url, QHash<QString, QString>* target,
                                         const QString& workingDir, const QStringList& cellNames) {
    QNetworkRequest request{QUrl(url)};
    request.setSslConfiguration(OpenDataSH::sslConfiguration());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager->get(request);
    indexReplies.append(reply);
    const int gen = generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, target, workingDir, cellNames, gen]() {
        reply->deleteLater();
        if (gen != generation) {
            return;
        }
        if (reply->error() == QNetworkReply::NoError) {
            *target = OpenDataSH::parseIndex(reply->readAll());
        }
        if (target->isEmpty()) {
            qWarning() << "[OpenDataSHDownloadPlugin] Index nicht ladbar:" << reply->url() << reply->errorString();
            indexFailed = true;
        }
        if (--pendingIndexes > 0) {
            return;
        }
        indexCells.clear();
        if (indexFailed) {
            emit statusMessage("Error: Schleswig-Holstein tile index could not be loaded.");
            emit downloadFinished(cellNames, false);
            return;
        }
        startDownloads(workingDir, cellNames);
    });
}

void OpenDataSHDownloadPlugin::startDownloads(const QString& workingDir, const QStringList& cellNames) {
    const QString rawDir = workingDir + "/MapData_raw";
    QList<TileFileDownloader::Job> jobs;
    for (const QString& cell : cellNames) {
        if (!QFile::exists(rawDir + "/gtiff/" + cell + ".tif") && dgmLinks.contains(cell)) {
            jobs.append({dgmLinks.value(cell), rawDir + "/download/sh/" + cell + ".xyz", "DGM1", cell});
        }
        // Kacheln ohne Gebäude stehen nicht im LoD2-Index.
        if (lod2Links.contains(cell)) {
            jobs.append({lod2Links.value(cell), rawDir + "/glm/" + cell + ".gml", "GML", cell});
        }
    }
    downloader = new TileFileDownloader(manager, this);
    downloader->setSslConfiguration(OpenDataSH::sslConfiguration());
    connect(downloader, &TileFileDownloader::statusMessage, this, &OpenDataSHDownloadPlugin::statusMessage);
    connect(downloader, &TileFileDownloader::finished, this, [this, rawDir, cellNames](bool success) {
        if (downloader) {
            downloader->deleteLater();
            downloader = nullptr;
        }
        convertAndFinish(rawDir, cellNames, success);
    });
    downloader->start(jobs);
}

void OpenDataSHDownloadPlugin::convertAndFinish(const QString& rawDir, const QStringList& cellNames, bool downloadOk) {
    if (cancelled) {
        emit downloadFinished(cellNames, false);
        return;
    }
    emit statusMessage("Converting Schleswig-Holstein DGM1 tiles");
    auto* watcher = new QFutureWatcher<QStringList>(this);
    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, watcher, rawDir, cellNames, downloadOk]() {
        const QStringList errors = watcher->result();
        watcher->deleteLater();
        for (const QString& error : errors) {
            qWarning() << "[OpenDataSHDownloadPlugin]" << error;
        }
        bool complete = downloadOk && errors.isEmpty();
        for (const QString& cell : cellNames) {
            if (!QFile::exists(rawDir + "/gtiff/" + cell + ".tif")) {
                qWarning() << "[OpenDataSHDownloadPlugin] Kein DGM1 für" << cell;
                complete = false;
            }
        }
        emit downloadFinished(cellNames, complete);
    });
    watcher->setFuture(QtConcurrent::run([rawDir, cellNames]() {
        QStringList errors;
        for (const QString& cell : cellNames) {
            const QString xyz = rawDir + "/download/sh/" + cell + ".xyz";
            if (!QFile::exists(xyz)) {
                continue;
            }
            QString error;
            if (convertXyzToGeoTiff(xyz.toUtf8(), rawDir + "/gtiff/" + cell + ".tif", &error)) {
                QFile::remove(xyz);
            } else {
                errors << error; // XYZ bleibt für einen erneuten Versuch liegen
            }
        }
        return errors;
    }));
}

void OpenDataSHDownloadPlugin::cancelDownloads() {
    cancelled = true;
    ++generation;
    for (const auto& reply : indexReplies) {
        if (reply) {
            reply->abort();
        }
    }
    indexReplies.clear();
    if (!indexCells.isEmpty()) {
        // Abbruch während des Index-Abrufs: der Download startet nicht mehr.
        const QStringList cells = indexCells;
        indexCells.clear();
        pendingIndexes = 0;
        emit downloadFinished(cells, false);
    }
    if (downloader) {
        downloader->cancel();
    }
}
