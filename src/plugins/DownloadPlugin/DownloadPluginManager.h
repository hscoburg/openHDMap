#pragma once
#include <QObject>
#include <QString>
#include <QWidget>
#include <QList>
#include <QPluginLoader>
#include "IDownloadPlugin.h"

class DownloadPluginManager : public QObject {
    Q_OBJECT
public:
    explicit DownloadPluginManager(QObject* parent = nullptr);
    ~DownloadPluginManager();
    QList<IDownloadPlugin*> plugins() const;
    IDownloadPlugin* getDefaultPlugin() const;
    // Liefert das passende Plugin für eine Zelle (Koordinate)
    IDownloadPlugin* pluginForCell(double lon, double lat) const;
private:
    QList<IDownloadPlugin*> m_plugins;
    QList<QPluginLoader*> m_pluginLoaders;
};
