#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QVariant>
#include <QSettings>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class IExportPlugin
{
public:
    virtual ~IExportPlugin() {}
    virtual QString pluginName() const = 0;
    virtual QStringList supportedFormats() const = 0;
    virtual QWidget* settingsWidget(QWidget* parent = nullptr) = 0;
    virtual void loadSettings(QSettings& settings) = 0;
    virtual void saveSettings(QSettings& settings) const = 0;
    virtual bool exportData(const QList<vtkSmartPointer<vtkPolyData>>& layers,
                            const QString& cellName,
                            const QVariantMap& options,
                            const QString& outDir) = 0;
};

#define IExportPlugin_iid "openHDMap.ExportPlugin"
Q_DECLARE_INTERFACE(IExportPlugin, IExportPlugin_iid)
