#pragma once
#include <QString>

class vtkPolyData;
template <class T> class vtkSmartPointer;

// Öffentliche API
vtkSmartPointer<vtkPolyData> createMeshFromGTiff(const QString& tiffPath);
vtkSmartPointer<vtkPolyData> createBuildingsMeshFromGML(const QString& gmlPath, const QString& cellName);
vtkSmartPointer<vtkPolyData> createVegetationPointsFromLAZ(const QString& lazPath);
vtkSmartPointer<vtkPolyData> createSurfaceVegetationPointsFromLAZ(const QString& lazPath, double eps, int minPoints);
QString findGMLFileForCell(const QString& cell, const QString& glmFolder);
