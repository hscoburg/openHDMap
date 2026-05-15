#include "dbscan_utils.h"
#include <map>
#include <vector>
#include <cmath>
#include <mlpack/methods/dbscan/dbscan.hpp>
#include <mlpack/core.hpp>
#include <omp.h>
#include <Eigen/Dense>

// Kompatibilität für mlpack::DBSCAN (Ubuntu 22.04/24.04)
#if defined(MLPACK_DBSCAN_OLD)
    #define DBSCAN_NAMESPACE  mlpack::dbscan
#else
    #define DBSCAN_NAMESPACE  mlpack
#endif

std::vector<int> runDBSCANWithMlpack(const std::vector<Eigen::Vector3d>& points, double eps, int minPts) {
    omp_set_num_threads(omp_get_max_threads());
    if (points.empty()) return {};
    arma::mat data(3, points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        data(0, i) = points[i].x();
        data(1, i) = points[i].y();
        data(2, i) = points[i].z();
    }
    arma::Row<size_t> assignments;
    DBSCAN_NAMESPACE::DBSCAN<> dbscan(eps, minPts);
    dbscan.Cluster(data, assignments);
    std::vector<int> labels(assignments.n_elem);
    for (size_t i = 0; i < assignments.n_elem; ++i)
        labels[i] = static_cast<int>(assignments[i]);
    return labels;
}

std::vector<std::vector<Eigen::Vector3d>> chunkPointCloud(const std::vector<Eigen::Vector3d>& points, double chunkSize) {
    std::map<std::tuple<int, int, int>, std::vector<Eigen::Vector3d>> chunks;
    for (const auto& p : points) {
        int cx = static_cast<int>(std::floor(p.x() / chunkSize));
        int cy = static_cast<int>(std::floor(p.y() / chunkSize));
        int cz = static_cast<int>(std::floor(p.z() / chunkSize));
        chunks[{cx, cy, cz}].push_back(p);
    }
    std::vector<std::vector<Eigen::Vector3d>> result;
    for (auto& [key, chunk] : chunks) {
        result.push_back(chunk);
    }
    return result;
}

std::vector<std::vector<Eigen::Vector3d>> splitPointCloudIntoChunks(const std::vector<Eigen::Vector3d>& points, double chunkSize) {
    std::map<std::tuple<int, int, int>, std::vector<Eigen::Vector3d>> chunks;
    for (const auto& p : points) {
        int cx = static_cast<int>(std::floor(p.x() / chunkSize));
        int cy = static_cast<int>(std::floor(p.y() / chunkSize));
        int cz = static_cast<int>(std::floor(p.z() / chunkSize));
        chunks[{cx, cy, cz}].push_back(p);
    }
    std::vector<std::vector<Eigen::Vector3d>> result;
    for (auto& [key, chunk] : chunks) {
        result.push_back(chunk);
    }
    return result;
}

std::vector<std::vector<Eigen::Vector3d>> splitCluster(const std::vector<Eigen::Vector3d>& clusterPoints, double blockSize) {
    std::map<std::tuple<int, int, int>, std::vector<Eigen::Vector3d>> blocks;
    for (const auto& p : clusterPoints) {
        int bx = static_cast<int>(std::floor(p.x() / blockSize));
        int by = static_cast<int>(std::floor(p.y() / blockSize));
        int bz = static_cast<int>(std::floor(p.z() / blockSize));
        blocks[{bx, by, bz}].push_back(p);
    }
    std::vector<std::vector<Eigen::Vector3d>> result;
    for (auto& [key, points] : blocks) {
        result.push_back(points);
    }
    return result;
}

std::vector<std::vector<Eigen::Vector3d>> splitClusterBySpatialGrid(const std::vector<Eigen::Vector3d>& clusterPoints, double gridSize) {
    std::map<std::tuple<int, int, int>, std::vector<Eigen::Vector3d>> grid;
    for (const auto& p : clusterPoints) {
        int gx = static_cast<int>(std::floor(p.x() / gridSize));
        int gy = static_cast<int>(std::floor(p.y() / gridSize));
        int gz = static_cast<int>(std::floor(p.z() / gridSize));
        grid[{gx, gy, gz}].push_back(p);
    }
    std::vector<std::vector<Eigen::Vector3d>> subClusters;
    for (auto& [key, points] : grid) {
        subClusters.push_back(points);
    }
    return subClusters;
}

std::vector<std::vector<Eigen::Vector3d>> splitLargeCluster(const std::vector<Eigen::Vector3d>& clusterPoints, int maxClusterSize) {
    std::vector<std::vector<Eigen::Vector3d>> subClusters;
    if (clusterPoints.size() <= maxClusterSize) {
        subClusters.push_back(clusterPoints);
        return subClusters;
    }
    int numSubClusters = static_cast<int>(std::ceil(static_cast<double>(clusterPoints.size()) / maxClusterSize));
    subClusters.resize(numSubClusters);
    for (size_t i = 0; i < clusterPoints.size(); ++i) {
        int subClusterIndex = i % numSubClusters;
        subClusters[subClusterIndex].push_back(clusterPoints[i]);
    }
    return subClusters;
}
