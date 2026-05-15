#include "OpenDataBayernDownloadPlugin.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPluginLoader>
#include <QCoreApplication>
#include <QDebug>

OpenDataBayernDownloadPlugin::OpenDataBayernDownloadPlugin(QObject* parent)
    : IDownloadPlugin(parent)
{
    // coveredCells aus JSON laden (generisch)
    QString jsonPath = QCoreApplication::applicationDirPath() + "/../src/plugins/DownloadPlugin/OpenDataBayernDownloadPlugin.json";
    loadCoveredCellsFromJson(jsonPath);
}

OpenDataBayernDownloadPlugin::~OpenDataBayernDownloadPlugin() {
    cancelDownloads();
}

QString OpenDataBayernDownloadPlugin::pluginName() const {
    return "OpenDataBayernDownloader";
}

QWidget* OpenDataBayernDownloadPlugin::settingsWidget(QWidget* parent) {
    // Optional: Einfache Info-Anzeige, keine weiteren Einstellungen nötig
    QWidget* widget = new QWidget(parent);
    QVBoxLayout* layout = new QVBoxLayout(widget);
    layout->addWidget(new QLabel("Downloads DGM, LAZ, and CityGML from OpenData Bayern for the selected cells."));
    widget->setLayout(layout);
    return widget;
}

void OpenDataBayernDownloadPlugin::downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) {
    qDebug() << "[OpenDataBayernDownloadPlugin] downloadData aufgerufen für Zellen:" << cellNames << ", workingDir:" << workingDir;
    
    // Sicherheitscheck für leeres workingDir
    if (workingDir.isEmpty()) {
        qCritical() << "[OpenDataBayernDownloadPlugin] Fehler: workingDir ist leer!";
        emit statusMessage("Error: working directory is not set.");
        return;
    }

    if (downloader) {
        qWarning() << "[OpenDataBayernDownloadPlugin] Bereits laufender Download – breche ab.";
        cancelDownloads();
    }

    downloader = new OpenDataBayernDownloader(this);

    connect(downloader, &OpenDataBayernDownloader::statusMessage, this, &OpenDataBayernDownloadPlugin::statusMessage);

    connect(downloader, &OpenDataBayernDownloader::allDownloadsFinished, this,
            [this](const QStringList& cells, bool success) {
                emit downloadFinished(cells, success);
                if (downloader) {
                    downloader->deleteLater();
                    downloader = nullptr;
                }
            });

    downloader->downloadForCells(parent, workingDir, cellNames);
}

void OpenDataBayernDownloadPlugin::cancelDownloads() {
    if (downloader) {
        downloader->cancel();
    }
}
