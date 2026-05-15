#pragma once
#include <QObject>
#include <QList>
#include <QPluginLoader>
#include "../plugins/ExportPlugin/IExportPlugin.h"

// Handler für Export-Plugins: Lädt, hält und gibt Zugriff auf Plugins
class ExportPluginHandler : public QObject {
    Q_OBJECT
public:
    explicit ExportPluginHandler(QObject* parent = nullptr);
    ~ExportPluginHandler();

    // Liste der geladenen Plugins (Pointer bleiben gültig!)
    QList<IExportPlugin*> getPlugins() const;
    // Optional: Plugin nach Name suchen
    IExportPlugin* getPluginByName(const QString& name) const;

private:
    QList<QPluginLoader*> pluginLoaders;
    QList<IExportPlugin*> plugins;
    void loadPlugins();
};
