#pragma once
#include <QString>

class vtkPolyData;
template <class T> class vtkSmartPointer;

// Öffentliche API
vtkSmartPointer<vtkPolyData> createMeshFromGTiff(const QString& tiffPath);
vtkSmartPointer<vtkPolyData> createBuildingsMeshFromGML(const QString& gmlPath, const QString& cellName);
vtkSmartPointer<vtkPolyData> createVegetationPointsFromLAZ(const QString& lazPath, const QString& classification = QString());
vtkSmartPointer<vtkPolyData> createSurfaceVegetationPointsFromLAZ(const QString& lazPath, double eps, int minPoints,
                                                                  const QString& classification = QString());
// classification: LAZ-Klassen der Vegetation, z. B. "1,20"; leer = Einstellung "vegetation/classification".
QString findGMLFileForCell(const QString& cell, const QString& glmFolder);
