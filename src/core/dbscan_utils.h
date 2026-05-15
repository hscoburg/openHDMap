#pragma once
#include <vector>
#include <Eigen/Dense>

std::vector<int> runDBSCANWithMlpack(const std::vector<Eigen::Vector3d>& points, double eps, int minPts);
std::vector<std::vector<Eigen::Vector3d>> chunkPointCloud(const std::vector<Eigen::Vector3d>& points, double chunkSize);
std::vector<std::vector<Eigen::Vector3d>> splitPointCloudIntoChunks(const std::vector<Eigen::Vector3d>& points, double chunkSize);
std::vector<std::vector<Eigen::Vector3d>> splitCluster(const std::vector<Eigen::Vector3d>& clusterPoints, double blockSize);
std::vector<std::vector<Eigen::Vector3d>> splitClusterBySpatialGrid(const std::vector<Eigen::Vector3d>& clusterPoints, double gridSize);
std::vector<std::vector<Eigen::Vector3d>> splitLargeCluster(const std::vector<Eigen::Vector3d>& clusterPoints, int maxClusterSize);
