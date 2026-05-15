#pragma once

#include <QDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QStringList>
#include <QPluginLoader>
#include <QDir>
#include <QLineEdit>
#include <QVariantMap>
#include "../plugins/ExportPlugin/IExportPlugin.h"
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

// Forward declarations
class PointCloudExportPlugin;
class MeshExportPlugin;

class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ExportDialog(QWidget* parent = nullptr);
    ~ExportDialog();
    void setAvailablePlugins(const QList<IExportPlugin*>& plugins);

    void setCellNames(const QStringList& cells);
    QStringList getCellNames() const;

    // NEU: Setter für Layer und CellName
    void setLayers(const QList<vtkSmartPointer<vtkPolyData>>& layers);
    void setCellName(const QString& cellName);

    bool exportWasSuccessful() const;
    void setBatchMeshWindows(const QList<class MeshWindow*>& meshWindows);
    bool isBatchExport() const { return batchMode; }

signals:
    void exportRequested(IExportPlugin* plugin,
                         const QList<vtkSmartPointer<vtkPolyData>>& layers,
                         const QString& cellName,
                         const QVariantMap& options);
    void batchExportRequested(IExportPlugin* plugin,
                              const QList<class MeshWindow*>& meshWindows,
                              const QVariantMap& options);

private slots:
    void onPluginChanged(int idx);
    void onAcceptClicked();

private:
    void showPluginSettingsWidget(IExportPlugin* plugin);
    void loadPluginSettings(IExportPlugin* plugin);
    void savePluginSettings(IExportPlugin* plugin);

    QComboBox* pluginBox;
    QComboBox* formatBox;
    QDoubleSpinBox* voxelSizeSpin;
    QStringList cellNames;
    bool exportSuccess = false;
    QList<class MeshWindow*> batchMeshWindows;
    bool batchMode = false;

    QList<IExportPlugin*> availablePlugins;
    IExportPlugin* currentPlugin = nullptr;
    QWidget* currentSettingsWidget = nullptr;

    QList<vtkSmartPointer<vtkPolyData>> exportLayers;
    QString exportCellName;

    QLineEdit* exportDirEdit = nullptr;

    QString preferredPluginName;
    QString preferredFormat;
    bool defaultFormatApplied = false;
};