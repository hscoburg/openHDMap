#include "OpenDataSTDownloadPlugin.h"
#include "OpenDataSTTiles.h"
#include "XyzToGeoTiff.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QUuid>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>
#include <cpl_string.h>
#include <cpl_vsi.h>
#include <gdal_priv.h>
#include <vector>

namespace {

constexpr int kCellPixels = 1000; // 1 km bei 1 m Rasterweite

// WCS-Antwort (multipart) -> gtiff/<zelle>.tif mit EPSG:25832 und NoData 0.
// Außerhalb der Landesfläche liefert der Dienst 0; *outside meldet eine Zelle ganz ohne Daten.
bool writeWcsGeoTiff(const QString& responsePath, const QString& target, bool* outside, QString* error)
{
    *outside = false;
    QFile file(responsePath);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("WCS-Antwort nicht lesbar: %1").arg(responsePath);
        return false;
    }
    const QByteArray response = file.readAll();
    file.close();
    QByteArray tiff = OpenDataST::extractTiff(response);
    if (tiff.isEmpty()) {
        *error = QStringLiteral("WCS lieferte kein GeoTIFF (%1): %2")
                     .arg(responsePath, QString::fromUtf8(response.left(300)).simplified());
        return false;
    }

    GDALAllRegister();
    const QByteArray memPath = QStringLiteral("/vsimem/openhdmap_st_%1.tif")
                                   .arg(QUuid::createUuid().toString(QUuid::Id128)).toUtf8();
    VSILFILE* mem = VSIFileFromMemBuffer(memPath.constData(), reinterpret_cast<GByte*>(tiff.data()),
                                         static_cast<vsi_l_offset>(tiff.size()), FALSE);
    if (!mem) {
        *error = QStringLiteral("GeoTIFF nicht im Speicher ablegbar: %1").arg(responsePath);
        return false;
    }
    VSIFCloseL(mem);

    bool ok = false;
    const char* const allowedDrivers[] = {"GTiff", nullptr};
    GDALDataset* src = static_cast<GDALDataset*>(
        GDALOpenEx(memPath.constData(), GDAL_OF_RASTER | GDAL_OF_READONLY, allowedDrivers, nullptr, nullptr));
    if (!src) {
        *error = QStringLiteral("GeoTIFF der WCS-Antwort nicht lesbar: %1").arg(responsePath);
    } else if (src->GetRasterXSize() != kCellPixels || src->GetRasterYSize() != kCellPixels) {
        *error = QStringLiteral("Unerwartete Rastergröße %1x%2: %3")
                     .arg(src->GetRasterXSize()).arg(src->GetRasterYSize()).arg(responsePath);
    } else {
        std::vector<float> values(static_cast<size_t>(kCellPixels) * kCellPixels);
        const CPLErr status = src->GetRasterBand(1)->RasterIO(GF_Read, 0, 0, kCellPixels, kCellPixels, values.data(),
                                                              kCellPixels, kCellPixels, GDT_Float32, 0, 0);
        bool hasData = false;
        for (float v : values) {
            if (v != 0.0f) {
                hasData = true;
                break;
            }
        }
        if (status != CE_None) {
            *error = QStringLiteral("GeoTIFF der WCS-Antwort nicht lesbar: %1").arg(responsePath);
        } else if (!hasData) {
            *outside = true;
        } else {
            ok = true;
        }
    }
    if (src) {
        GDALClose(src);
    }
    if (ok) {
        const double noData = 0.0;
        ok = convertRasterToGeoTiff(memPath, target, "GTiff", &noData, error);
    }
    VSIUnlink(memPath.constData());
    return ok;
}

// LoD2-ZIP -> glm/LoD2_32_<x>_<y>_2_ST.gml
bool extractLod2Archive(const QString& zipPath, const QString& glmDir, QStringList* errors)
{
    GDALAllRegister();
    const QByteArray root = QByteArray("/vsizip/") + QFileInfo(zipPath).absoluteFilePath().toUtf8();
    char** entries = VSIReadDirRecursive(root.constData());
    if (!entries) {
        errors->append(QStringLiteral("Archiv nicht lesbar: %1").arg(zipPath));
        return false;
    }
    static const QRegularExpression re(QStringLiteral(R"(^LoD2_32_\d+_\d+_2_ST\.gml$)"));
    bool found = false;
    for (int i = 0; entries[i] != nullptr; ++i) {
        const QString fileName = QFileInfo(QString::fromUtf8(entries[i])).fileName();
        if (!re.match(fileName).hasMatch()) {
            continue;
        }
        QString error;
        const QByteArray source = root + '/' + QByteArray(entries[i]);
        if (copyVsiFile(source, glmDir + "/" + fileName, &error)) {
            found = true;
        } else {
            errors->append(error);
        }
    }
    CSLDestroy(entries);
    if (!found) {
        errors->append(QStringLiteral("Keine LoD2-Datei im Archiv: %1").arg(zipPath));
    }
    return found;
}

} // namespace

OpenDataSTDownloadPlugin::OpenDataSTDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent), manager(new QNetworkAccessManager(this))
{
    const QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataSTDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataSTDownloadPlugin::~OpenDataSTDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataSTDownloadPlugin::pluginName() const {
    return "OpenDataSTDownloader";
}

QWidget* OpenDataSTDownloadPlugin::settingsWidget(QWidget* parent) {
    auto* widget = new QWidget(parent);
    auto* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM1 (WCS) and CityGML LoD2 from the LVermGeo Sachsen-Anhalt geodata portal. "
                                 "No statewide point clouds are available, so no vegetation can be created."));
    return widget;
}

void OpenDataSTDownloadPlugin::downloadData(QWidget*, const QString& workingDir, const QStringList& cellNames) {
    if (workingDir.isEmpty()) {
        emit statusMessage("Error: working directory is not set.");
        emit downloadFinished(cellNames, false);
        return;
    }
    cancelDownloads();
    cancelled = false;
    lod2Failed = false;
    running = true;
    rawDir = workingDir + "/MapData_raw";
    cells = cellNames;
    jobs.clear();

    QSet<QString> keys;
    for (const QString& cell : cellNames) {
        if (!QFile::exists(rawDir + "/gtiff/" + cell + ".tif")) {
            jobs.append({OpenDataST::dgmUrl(cell), rawDir + "/download/st/" + cell + ".wcs", "DGM1", cell});
        }
        const QString key = OpenDataST::archiveKey(cell);
        if (!key.isEmpty() && !QFile::exists(rawDir + "/glm/" + OpenDataST::lod2FileName(key))
            && !QFile::exists(rawDir + "/glm/" + cell + ".gml")) {
            keys.insert(key);
        }
    }
    prepareKeys = QStringList(keys.begin(), keys.end());
    prepareKeys.sort();

    if (prepareKeys.isEmpty()) {
        startDownloads();
    } else if (tileIds.isEmpty()) {
        requestTileIndex();
    } else {
        prepareNext();
    }
}

void OpenDataSTDownloadPlugin::requestTileIndex() {
    emit statusMessage("Loading Sachsen-Anhalt LoD2 tile index");
    QNetworkRequest request{QUrl(OpenDataST::kLod2PageUrl)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager->get(request);
    pendingReply = reply;
    const int gen = generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        reply->deleteLater();
        if (gen != generation) {
            return;
        }
        pendingReply = nullptr;
        if (reply->error() == QNetworkReply::NoError) {
            tileIds = OpenDataST::parseTileIndex(reply->readAll());
        }
        if (tileIds.isEmpty()) {
            qWarning() << "[OpenDataSTDownloadPlugin] LoD2-Kachelindex nicht ladbar:" << reply->errorString();
            emit statusMessage("Warning: Sachsen-Anhalt LoD2 tile index could not be loaded; buildings are skipped.");
            lod2Failed = true;
            prepareKeys.clear();
        }
        prepareNext();
    });
}

void OpenDataSTDownloadPlugin::prepareNext() {
    // Der Kartendownloader erzeugt je Anfrage ein ZIP auf dem Server; die Kacheln werden nacheinander angefordert.
    QString key;
    QString id;
    while (!prepareKeys.isEmpty() && id.isEmpty()) {
        key = prepareKeys.takeFirst();
        id = tileIds.value(key); // ohne ID: Kachel ohne Gebäude
    }
    if (id.isEmpty()) {
        startDownloads();
        return;
    }
    emit statusMessage(QStringLiteral("Preparing Sachsen-Anhalt LoD2 tile %1").arg(key));
    QNetworkRequest request{QUrl(OpenDataST::prepareUrl(id))};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager->get(request);
    pendingReply = reply;
    const int gen = generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, key, gen]() {
        reply->deleteLater();
        if (gen != generation) {
            return;
        }
        pendingReply = nullptr;
        const QUrl link = reply->error() == QNetworkReply::NoError
                              ? OpenDataST::downloadLinkFromPrepare(reply->readAll())
                              : QUrl();
        if (link.isValid()) {
            jobs.append({link.toString(), rawDir + "/download/st/LoD2_" + key + ".zip", "LoD2", key});
        } else {
            qWarning() << "[OpenDataSTDownloadPlugin] LoD2-Download nicht vorbereitet:" << key << reply->errorString();
            lod2Failed = true;
        }
        prepareNext();
    });
}

void OpenDataSTDownloadPlugin::startDownloads() {
    if (jobs.isEmpty()) {
        processAndFinish(true);
        return;
    }
    downloader = new TileFileDownloader(manager, this);
    connect(downloader, &TileFileDownloader::statusMessage, this, &OpenDataSTDownloadPlugin::statusMessage);
    connect(downloader, &TileFileDownloader::finished, this, [this](bool success) {
        if (downloader) {
            downloader->deleteLater();
            downloader = nullptr;
        }
        processAndFinish(success);
    });
    downloader->start(jobs);
}

void OpenDataSTDownloadPlugin::processAndFinish(bool downloadOk) {
    if (cancelled) {
        finish(false);
        return;
    }
    emit statusMessage("Processing Sachsen-Anhalt tiles");
    struct Result {
        QStringList errors;
        QStringList outside;
    };
    const QString dir = rawDir;
    const QStringList cellList = cells;
    const QList<TileFileDownloader::Job> jobList = jobs;
    auto* watcher = new QFutureWatcher<Result>(this);
    const int gen = generation;
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, dir, cellList, downloadOk, gen]() {
        const Result result = watcher->result();
        watcher->deleteLater();
        if (gen != generation) {
            return;
        }
        for (const QString& error : result.errors) {
            qWarning() << "[OpenDataSTDownloadPlugin]" << error;
        }
        for (const QString& cell : result.outside) {
            qWarning() << "[OpenDataSTDownloadPlugin] Keine Geländedaten (außerhalb Sachsen-Anhalts):" << cell;
        }
        bool complete = downloadOk && !lod2Failed && result.errors.isEmpty();
        for (const QString& cell : cellList) {
            if (!QFile::exists(dir + "/gtiff/" + cell + ".tif")) {
                complete = false;
            }
        }
        finish(complete);
    });
    watcher->setFuture(QtConcurrent::run([dir, jobList]() {
        Result result;
        for (const TileFileDownloader::Job& job : jobList) {
            if (!QFile::exists(job.localPath)) {
                continue; // fehlgeschlagener Download, bereits gemeldet
            }
            if (job.type == "DGM1") {
                QString error;
                bool outside = false;
                if (writeWcsGeoTiff(job.localPath, dir + "/gtiff/" + job.cellName + ".tif", &outside, &error)) {
                    QFile::remove(job.localPath);
                } else if (outside) {
                    result.outside << job.cellName;
                    QFile::remove(job.localPath);
                } else {
                    result.errors << error;
                    QFile::remove(job.localPath); // fehlerhafte Antwort beim nächsten Versuch neu holen
                }
            } else if (job.type == "LoD2") {
                extractLod2Archive(job.localPath, dir + "/glm", &result.errors);
                QFile::remove(job.localPath);
            }
        }
        return result;
    }));
}

void OpenDataSTDownloadPlugin::finish(bool success) {
    if (!running) {
        return;
    }
    running = false;
    const QStringList finished = cells;
    emit downloadFinished(finished, success);
}

void OpenDataSTDownloadPlugin::cancelDownloads() {
    cancelled = true;
    ++generation;
    if (pendingReply) {
        pendingReply->abort();
        pendingReply = nullptr;
    }
    if (downloader) {
        // Abgebrochene Läufe dürfen einen neuen Lauf nicht mehr beenden.
        disconnect(downloader, nullptr, this, nullptr);
        downloader->cancel();
        downloader->deleteLater();
        downloader = nullptr;
    }
    finish(false);
}
