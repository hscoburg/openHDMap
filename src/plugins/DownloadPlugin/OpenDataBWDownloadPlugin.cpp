#include "OpenDataBWDownloadPlugin.h"
#include "OpenDataBWArchive.h"
#include "OpenDataBWTiles.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFutureWatcher>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QSet>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>

OpenDataBWDownloadPlugin::OpenDataBWDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent), manager(new QNetworkAccessManager(this))
{
    const QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataBWDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataBWDownloadPlugin::~OpenDataBWDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataBWDownloadPlugin::pluginName() const {
    return "OpenDataBWDownloader";
}

QWidget* OpenDataBWDownloadPlugin::settingsWidget(QWidget* parent) {
    auto* widget = new QWidget(parent);
    auto* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM1 and CityGML LoD2 from the LGL Open GeoData portal (Baden-Württemberg). "
                                 "No point clouds are available, so no vegetation can be created."));
    return widget;
}

void OpenDataBWDownloadPlugin::downloadData(QWidget*, const QString& workingDir, const QStringList& cellNames) {
    if (workingDir.isEmpty()) {
        emit statusMessage("Error: working directory is not set.");
        emit downloadFinished(cellNames, false);
        return;
    }
    cancelDownloads();
    cancelled = false;

    const QString rawDir = workingDir + "/MapData_raw";
    const QString archiveDir = rawDir + "/download/bw";

    // Je 2-km-Archiv nur laden, wenn eine angefragte Zelle ihre Datei noch nicht hat.
    QSet<QString> dgmKeys;
    QSet<QString> lod2Keys;
    for (const QString& cell : cellNames) {
        const QString key = OpenDataBW::archiveKey(cell);
        if (key.isEmpty()) {
            continue;
        }
        if (!QFile::exists(rawDir + "/gtiff/" + cell + ".tif")) {
            dgmKeys.insert(key);
        }
        if (!QFile::exists(rawDir + "/glm/" + cell + ".gml")) {
            lod2Keys.insert(key);
        }
    }

    QList<TileFileDownloader::Job> jobs;
    QStringList archives;
    for (const QString& key : dgmKeys) {
        const QString path = archiveDir + "/" + OpenDataBW::dgmArchiveName(key);
        jobs.append({OpenDataBW::dgmArchiveUrl(key), path, "DGM1", key});
        archives << path;
    }
    for (const QString& key : lod2Keys) {
        const QString path = archiveDir + "/" + OpenDataBW::lod2ArchiveName(key);
        // Kacheln ohne Gebäude haben kein LoD2-Archiv.
        jobs.append({OpenDataBW::lod2ArchiveUrl(key), path, "LoD2", key, true});
        archives << path;
    }

    downloader = new TileFileDownloader(manager, this);
    connect(downloader, &TileFileDownloader::statusMessage, this, &OpenDataBWDownloadPlugin::statusMessage);
    connect(downloader, &TileFileDownloader::finished, this, [this, rawDir, archives, cellNames](bool success) {
        if (downloader) {
            downloader->deleteLater();
            downloader = nullptr;
        }
        extractAndFinish(rawDir, archives, cellNames, success);
    });
    downloader->start(jobs);
}

void OpenDataBWDownloadPlugin::extractAndFinish(const QString& rawDir, const QStringList& archives,
                                                const QStringList& cellNames, bool downloadOk) {
    if (cancelled) {
        emit downloadFinished(cellNames, false);
        return;
    }
    emit statusMessage("Extracting Baden-Württemberg tiles");
    auto* watcher = new QFutureWatcher<QStringList>(this);
    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, watcher, rawDir, cellNames, downloadOk]() {
        const QStringList errors = watcher->result();
        watcher->deleteLater();
        for (const QString& error : errors) {
            qWarning() << "[OpenDataBWDownloadPlugin]" << error;
        }
        // Erfolg heißt: jede angefragte Zelle hat ihr Gelände.
        bool complete = downloadOk && errors.isEmpty();
        for (const QString& cell : cellNames) {
            if (!QFile::exists(rawDir + "/gtiff/" + cell + ".tif")) {
                qWarning() << "[OpenDataBWDownloadPlugin] Kein DGM1 für" << cell;
                complete = false;
            }
        }
        emit downloadFinished(cellNames, complete);
    });
    watcher->setFuture(QtConcurrent::run([rawDir, archives]() {
        QStringList errors;
        for (const QString& archive : archives) {
            if (!QFile::exists(archive)) {
                continue; // optionales Archiv ohne Daten oder fehlgeschlagener Download
            }
            extractBWArchive(archive, rawDir, &errors);
            QFile::remove(archive);
        }
        return errors;
    }));
}

void OpenDataBWDownloadPlugin::cancelDownloads() {
    cancelled = true;
    if (downloader) {
        downloader->cancel();
    }
}
