#include "Bridge.h"
#include <QFile>
#include <QDir>
#include <QDebug>

Bridge::Bridge(QObject* parent) : QObject(parent) {}

void Bridge::setWorkingDir(const QString& dir) {
    workingDir = dir;
}

void Bridge::downloadRequested(int x0, int y0, int x1, int y1) {
    qDebug() << "Bridge::downloadRequested aufgerufen!";
    qDebug() << "downloadRequested:" << x0 << y0 << x1 << y1;

    if (workingDir.isEmpty()) {
        qDebug() << "Kein Arbeitsverzeichnis gesetzt!";
        return;
    }

    // Zähle, wie viele neue Downloads gestartet werden
    int newDownloads = 0;

    // --- GTIFF ---
    QString base = QString("%1_%2").arg(x0/1000).arg(y0/1000);
    QString tifName = base + ".tif";
    QString tifPath = QDir(workingDir + "/MapData_raw/gtiff").filePath(tifName);
    QString tifUrl = QString("https://download1.bayernwolke.de/a/dgm/dgm1/%1").arg(tifName);
    if (!QFile::exists(tifPath) && !tifSet.contains(tifPath)) {
        tifSet.insert(tifPath);
        ++newDownloads;
        downloadFile(tifUrl, tifPath);
    }

    // --- LAZ ---
    QString lazName = base + ".laz";
    QString lazPath = QDir(workingDir + "/MapData_raw/laz").filePath(lazName);
    QString lazUrl = QString("https://geodaten.bayern.de/odd_data/laser/%1").arg(lazName);
    if (!QFile::exists(lazPath) && !lazSet.contains(lazPath)) {
        lazSet.insert(lazPath);
        ++newDownloads;
        downloadFile(lazUrl, lazPath);
    }

    // --- GML (2x2km Raster!) ---
    int gml_x = (x0/1000) & ~1;
    int gml_y = (y0/1000) & ~1;
    QString gmlName = QString("%1_%2.gml").arg(gml_x).arg(gml_y);
    QString gmlPath = QDir(workingDir + "/MapData_raw/glm").filePath(gmlName);
    QString gmlUrl = QString("https://download1.bayernwolke.de/a/lod2/citygml/%1").arg(gmlName);
    if (!QFile::exists(gmlPath) && !gmlSet.contains(gmlPath)) {
        gmlSet.insert(gmlPath);
        ++newDownloads;
        downloadFile(gmlUrl, gmlPath);
    }

    totalDownloadsCount += newDownloads;
}

void Bridge::downloadFile(const QString& url, const QString& outPath) {
    ++pendingDownloads;
    QNetworkRequest request{QUrl(url)};
    QNetworkReply* reply = manager.get(request);
    activeReplies.append(reply);
    QObject::connect(reply, &QNetworkReply::finished, [this, reply, outPath]() {
        activeReplies.removeAll(reply);
        if (reply->error() == QNetworkReply::NoError) {
            QFile file(outPath);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(reply->readAll());
                file.close();
                emit fileSaved(outPath);
            }
        }
        reply->deleteLater();
        --pendingDownloads;
        emitProgress();
        if (pendingDownloads == 0) emit allDownloadsFinished();
    });
    emitProgress();
}

void Bridge::emitProgress() {
    emit progressChanged(totalDownloadsCount - pendingDownloads, totalDownloadsCount);
}

void Bridge::cancelDownloads() {
    for (auto reply : activeReplies) {
        if (reply) {
            // Verbindung zu allen Slots trennen, um keine doppelten Aufrufe zu bekommen
            reply->disconnect();
            reply->abort();
            reply->deleteLater();
        }
    }
    activeReplies.clear();
    pendingDownloads = 0;
    totalDownloadsCount = 0;
    emitProgress();
    emit allDownloadsFinished();
}