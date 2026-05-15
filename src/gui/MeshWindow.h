#pragma once
#include <QWidget>
#include <QListWidget>
#include <QVTKOpenGLNativeWidget.h>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkActor.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>

class MeshWindow : public QWidget {
    Q_OBJECT
public:
    MeshWindow(const QList<vtkSmartPointer<vtkPolyData>>& terrains,
               const QList<vtkSmartPointer<vtkPolyData>>& buildings,
               const QStringList& cellNames,
               QWidget* parent = nullptr);

    void addTerrainMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName);
    void addBuildingsMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName);
    void addVegetationPoints(vtkSmartPointer<vtkPolyData> points, const QString& cellName);
    void addVegetationMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName);

    QStringList getCellNames() const;
    QList<vtkSmartPointer<vtkPolyData>> getSelectedMeshes() const;
    QString getWindowTitle() const;
    QString getCellName() const { return cellName; }
    void setCellName(const QString& name);

    void cleanupMeshList();

private slots:
    void onItemChanged(QListWidgetItem* item);
    void removeSelectedLayer();

private:
    QVTKOpenGLNativeWidget* vtkWidget;
    vtkSmartPointer<vtkRenderer> renderer;
    QListWidget* meshList;
    QList<vtkSmartPointer<vtkActor>> terrainActors;
    QList<vtkSmartPointer<vtkActor>> buildingActors;
    QList<vtkSmartPointer<vtkActor>> vegetationActors;
    QList<vtkSmartPointer<vtkPolyData>> terrainMeshes;
    QList<vtkSmartPointer<vtkPolyData>> buildingMeshes;
    QList<vtkSmartPointer<vtkPolyData>> vegetationMeshes;
    QString cellName; // Zellen-ID speichern
};