#include "DownloadPluginManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QDebug>

DownloadPluginManager::DownloadPluginManager(QObject* parent)
    : QObject(parent)
{
    QString pluginDir = QCoreApplication::applicationDirPath() + "/plugins/download";
    QDir dir(pluginDir);
    for (const QString& fileName : dir.entryList(QDir::Files)) {
        QString absPath = dir.absoluteFilePath(fileName);
        QPluginLoader* loader = new QPluginLoader(absPath);
        QObject* pluginObj = loader->instance();
        if (auto* plugin = qobject_cast<IDownloadPlugin*>(pluginObj)) {
            plugin->loadCoveredCellsFromMetaData(loader->metaData().value("MetaData").toObject());
            m_plugins.append(plugin);
            m_pluginLoaders.append(loader);
            qDebug() << "Download-Plugin geladen:" << plugin->pluginName();
        } else {
            qWarning() << "Fehler beim Laden von Plugin" << absPath << ":" << loader->errorString();
            delete loader;
        }
    }
}

DownloadPluginManager::~DownloadPluginManager() {
    for (auto* loader : m_pluginLoaders) {
        loader->unload();
        delete loader;
    }
}

QList<IDownloadPlugin*> DownloadPluginManager::plugins() const {
    return m_plugins;
}

IDownloadPlugin* DownloadPluginManager::getDefaultPlugin() const {
    if (!m_plugins.isEmpty())
        return m_plugins.first();
    return nullptr;
}

IDownloadPlugin* DownloadPluginManager::pluginForCell(double lon, double lat) const {
    for (auto* plugin : m_plugins) {
        if (plugin->isCellCovered(lon, lat)) {
            qDebug() << "[DownloadPluginManager] Plugin" << plugin->pluginName() << "deckt Zelle ab (lon=" << lon << ", lat=" << lat << ")";
            return plugin;
        } else {
            qDebug() << "[DownloadPluginManager] Plugin" << plugin->pluginName() << "deckt Zelle NICHT ab (lon=" << lon << ", lat=" << lat << ")";
        }
    }
    qWarning() << "[DownloadPluginManager] Kein Plugin deckt Zelle ab! (lon=" << lon << ", lat=" << lat << ")";
    return nullptr;
}
