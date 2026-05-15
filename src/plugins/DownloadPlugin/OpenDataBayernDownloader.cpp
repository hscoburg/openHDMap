#include "OpenDataBayernDownloader.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QFile>
#include <QDir>
#include <QMessageBox>
#include <QDebug>
#include <QRegularExpression>
#include <memory>
#include <atomic>
#include <QMutexLocker>
#include <cmath>
#include <algorithm>

OpenDataBayernDownloader::OpenDataBayernDownloader(QObject* parent)
    : QObject(parent)
{
    manager = new QNetworkAccessManager(this);
}

static QString gmlEvenCoord(const QString& cellName) {
    // cellName: "670_5491" → "670_5490"
    QRegularExpression re(R"((\d+)_(\d+))");
    auto match = re.match(cellName);
    if (!match.hasMatch()) return cellName;
    int x = match.captured(1).toInt();
    int y = match.captured(2).toInt();
    // Auf gerade Zahl abrunden (2x2km Raster)
    if (x % 2 != 0) x--;
    if (y % 2 != 0) y--;
    return QString("%1_%2").arg(x).arg(y);
}

void OpenDataBayernDownloader::downloadForCells(QWidget* parent, const QString& workingDir, const QStringList& cellNames)
{
    qDebug() << "[OpenDataBayernDownloader] downloadForCells aufgerufen mit workingDir:" << workingDir << ", cellNames:" << cellNames;
    // 1. Alle Jobs sammeln
    struct DownloadJob {
        QString url;
        QString localPath;
        QString type;
        QString cellName;
    };
    QList<DownloadJob> jobs;
    QString saveDir = workingDir + "/MapData_raw/";

    for (const QString& cellName : cellNames) {
        QString tifUrl = "https://download1.bayernwolke.de/a/dgm/dgm1/" + cellName + ".tif";
        QString lazUrl = "https://geodaten.bayern.de/odd_data/laser/" + cellName + ".laz";
        QString gmlCell = gmlEvenCoord(cellName);
        QString gmlUrl = "https://download1.bayernwolke.de/a/lod2/citygml/" + gmlCell + ".gml";
        qDebug() << "[DownloadJob] TIF:" << tifUrl << ", LAZ:" << lazUrl << ", GML:" << gmlUrl;
        emit statusMessage(QString("Starting download for %1").arg(cellName));
        jobs.append({tifUrl, saveDir + "gtiff/" + cellName + ".tif", "GeoTIFF", cellName});
        jobs.append({lazUrl, saveDir + "laz/" + cellName + ".laz", "LAZ", cellName});
        jobs.append({gmlUrl, saveDir + "glm/" + gmlCell + ".gml", "GML", cellName});
    }
    qDebug() << "[OpenDataBayernDownloader] Anzahl Download-Jobs:" << jobs.size();
    currentCells = cellNames;
    cancelled.store(false);
    hadError.store(false);
    const int jobCount = jobs.size();
    const auto makeProgressMessage = [jobCount](int current) -> QString {
        if (jobCount <= 0) {
            return QStringLiteral("Downloads completed");
        }
        const double ratio = std::max(0.0, std::min(1.0, static_cast<double>(current) / jobCount));
        const int percent = static_cast<int>(std::round(ratio * 100.0));
        return QStringLiteral("Downloads %1/%2 completed (%3%)")
            .arg(current)
            .arg(jobCount)
            .arg(percent);
    };
    pendingJobs.store(jobCount);
    {
        QMutexLocker locker(&stateMutex);
        activeReplies.clear();
    }
    if (jobs.isEmpty()) {
        qDebug() << "[OpenDataBayernDownloader] Keine Download-Jobs angelegt!";
        emit allDownloadsFinished(cellNames, true);
        return;
    }
    auto done = std::make_shared<std::atomic<int>>(0);

    for (const auto& job : jobs) {
        if (cancelled.load()) {
            qDebug() << "[Download] Abbruch erkannt, markiere Job als beendet:" << job.url;
            markJobFinished();
            continue;
        }

        if (QFile::exists(job.localPath)) {
            qDebug() << "[Download]" << job.type << "existiert bereits, überspringe:" << job.localPath;
            const int current = ++(*done);
            emit statusMessage(makeProgressMessage(current));
            markJobFinished();
            continue;
        }

        qDebug() << "[Download] Starte Download:" << job.url << "->" << job.localPath;
        emit statusMessage(QStringLiteral("Loading %1 (%2)").arg(job.type, job.cellName));
        QNetworkReply* reply = manager->get(QNetworkRequest(QUrl(job.url)));
        {
            QMutexLocker locker(&stateMutex);
            activeReplies.append(reply);
        }
        connect(reply, &QNetworkReply::finished, this, [=]() mutable {
            {
                QMutexLocker locker(&stateMutex);
                activeReplies.removeOne(reply);
            }

            if (cancelled.load()) {
                qDebug() << "[Download] Abgebrochen während" << job.url;
                reply->deleteLater();
                markJobFinished();
                return;
            }

            if (reply->error() == QNetworkReply::NoError) {
                QDir().mkpath(QFileInfo(job.localPath).absolutePath());
                QFile file(job.localPath);
                if (file.open(QIODevice::WriteOnly)) {
                    file.write(reply->readAll());
                    file.close();
                    qDebug() << "[Download] Erfolgreich abgeschlossen:" << job.localPath;
                } else {
                    qWarning() << "[Download] Kann Datei nicht schreiben:" << job.localPath;
                    hadError.store(true);
                }
            } else {
                qDebug() << "[Download-Fehler]" << job.type << job.url << ":" << reply->errorString();
                hadError.store(true);
                if (job.type == "LAZ") {
                    QMessageBox::warning(parent, "Download error", "Error downloading LAZ: " + job.url + "\n" + reply->errorString());
                }
            }

            reply->deleteLater();

            const int current = ++(*done);
            emit statusMessage(makeProgressMessage(current));
            markJobFinished();
        });
    }
    // Nach Abschluss für Einzelzelle Signal senden (Kompatibilität)
    if (cellNames.size() == 1 && !cancelled.load() && !hadError.load()) {
        emit downloadFinished(cellNames.first(), true);
    }
}

void OpenDataBayernDownloader::cancel()
{
    cancelled.store(true);
    QVector<QNetworkReply*> repliesToAbort;
    {
        QMutexLocker locker(&stateMutex);
        repliesToAbort = activeReplies;
    }

    for (QNetworkReply* reply : repliesToAbort) {
        if (reply && reply->isRunning()) {
            reply->abort();
        }
    }
}

void OpenDataBayernDownloader::markJobFinished()
{
    if (pendingJobs.fetch_sub(1) == 1) {
        emit allDownloadsFinished(currentCells, !cancelled.load() && !hadError.load());
    }
}