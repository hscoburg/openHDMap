#pragma once
#include <QObject>
#include <QString>
#include <QWidget>
#include <QPointer>
#include "IDownloadPlugin.h"
#include "OpenDataBayernDownloader.h"
#include <QSet>
#include <QJsonObject>
#include <QJsonArray>

class OpenDataBayernDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "OpenDataBayernDownloadPlugin.metadata.json")
    Q_INTERFACES(IDownloadPlugin)
public:
    explicit OpenDataBayernDownloadPlugin(QObject* parent = nullptr);
    ~OpenDataBayernDownloadPlugin() override;
    QString pluginName() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override;
    void cancelDownloads() override;
private:
    QPointer<OpenDataBayernDownloader> downloader;
};
