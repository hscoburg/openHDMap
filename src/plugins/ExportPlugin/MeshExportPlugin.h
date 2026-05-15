#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include "IExportPlugin.h"

class MeshExportPlugin : public QObject, public IExportPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "openHDMap.ExportPlugin" FILE "MeshExportPlugin.metadata.json")
    Q_INTERFACES(IExportPlugin)
    Q_PROPERTY(QVariantMap currentOptions READ getCurrentOptions WRITE setCurrentOptions)
public:
    explicit MeshExportPlugin(QObject* parent = nullptr);

    QString pluginName() const override;
    QStringList supportedFormats() const override;
    QWidget* settingsWidget(QWidget* parent = nullptr) override;
    void loadSettings(QSettings& settings) override;
    void saveSettings(QSettings& settings) const override;
    bool exportData(const QList<vtkSmartPointer<vtkPolyData>>& layers,
                   const QString& cellName,
                   const QVariantMap& options,
                   const QString& outDir) override;

    bool exportMesh(const QList<vtkSmartPointer<vtkPolyData>>& meshes,
                    const QString cellName,
                    const QString& format,
                    const QString& outDir);

    // Property accessor methods
    QVariantMap getCurrentOptions() const { return currentOptions; }
    void setCurrentOptions(const QVariantMap& options) { currentOptions = options; }

private:
    QVariantMap currentOptions;
};