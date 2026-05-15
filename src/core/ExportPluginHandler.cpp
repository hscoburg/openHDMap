#include "ExportPluginHandler.h"
#include <QCoreApplication>
#include <QDir>
#include <QDebug>

ExportPluginHandler::ExportPluginHandler(QObject* parent)
    : QObject(parent)
{
    loadPlugins();
}

ExportPluginHandler::~ExportPluginHandler() {
    qDebug() << "[ExportPluginHandler] Destruktor aufgerufen!";
    // QPluginLoader übernimmt das Entladen
    for (auto* loader : pluginLoaders) {
        delete loader;
    }
}

void ExportPluginHandler::loadPlugins() {
    QString pluginDir = QCoreApplication::applicationDirPath() + "/plugins/export";
    QDir dir(pluginDir);
    // Nur Dateien laden, die auf ExportPlugin.so enden
    QStringList pluginFiles = dir.entryList(QStringList() << "*ExportPlugin.so", QDir::Files);
    for (const QString& fileName : pluginFiles) {
        QPluginLoader* loader = new QPluginLoader(dir.absoluteFilePath(fileName));
        QObject* pluginObj = loader->instance();
        if (auto* plugin = qobject_cast<IExportPlugin*>(pluginObj)) {
            plugins.append(plugin);
            pluginLoaders.append(loader);
            qDebug() << "[ExportPluginHandler] Plugin geladen:" << plugin->pluginName();
        } else {
            qWarning() << "[ExportPluginHandler] Plugin konnte nicht geladen werden:" << fileName;
            qWarning() << "[ExportPluginHandler] Fehler:" << loader->errorString();
            delete loader;
        }
    }
}

QList<IExportPlugin*> ExportPluginHandler::getPlugins() const {
    return plugins;
}

IExportPlugin* ExportPluginHandler::getPluginByName(const QString& name) const {
    for (auto* plugin : plugins) {
        if (plugin->pluginName() == name)
            return plugin;
    }
    return nullptr;
}
