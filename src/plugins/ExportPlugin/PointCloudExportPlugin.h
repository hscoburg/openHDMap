#pragma once

#include "IExportPlugin.h"
#include <QSettings>
#include <QWidget>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class PointCloudExportPlugin : public QObject, public IExportPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.ExportPlugin" FILE "PointCloudExportPlugin.metadata.json")
    Q_INTERFACES(IExportPlugin)
    Q_PROPERTY(QVariantMap currentOptions READ getCurrentOptions WRITE setCurrentOptions)
public:
    explicit PointCloudExportPlugin(QObject* parent = nullptr);
    QString pluginName() const override { return "PointCloud Export"; }
    QStringList supportedFormats() const override { return {"PLY", "XYZ", "LAS"}; }
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void loadSettings(QSettings& settings) override;
    void saveSettings(QSettings& settings) const override;
    bool exportData(const QList<vtkSmartPointer<vtkPolyData>>& layers,
                   const QString& cellName,
                   const QVariantMap& options,
                   const QString& outDir) override;

    // Property accessor methods
    QVariantMap getCurrentOptions() const { return currentOptions; }
    void setCurrentOptions(const QVariantMap& options) { currentOptions = options; }

private:
    QVariantMap currentOptions;
    QWidget* settingsUi = nullptr;
};