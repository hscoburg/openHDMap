#pragma once
#include <vector>
#include <Eigen/Dense>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

struct SurfaceMeshOptions {
	bool flattenToPlane = false;
};

vtkSmartPointer<vtkPolyData> meshFromSurface(const std::vector<Eigen::Vector3d>& points,
											SurfaceMeshOptions options = {});
vtkSmartPointer<vtkPolyData> findSurfacePoints(const std::vector<Eigen::Vector3d>& clusterPoints);
