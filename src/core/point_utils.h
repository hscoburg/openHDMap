#pragma once
#include <vector>
#include <Eigen/Dense>
#include <QString>

std::vector<Eigen::Vector3d> extractPointsFromPosList(const QString& posListText);
std::vector<Eigen::Vector3d> filterPointsByDistance(const std::vector<Eigen::Vector3d>& points, double minDist);
std::vector<Eigen::Vector3d> subsamplePoints(const std::vector<Eigen::Vector3d>& points, double minDist);
void fitPlanePCA(const std::vector<Eigen::Vector3d>& points, Eigen::Vector3d& normal, Eigen::Vector3d& mean);
std::vector<Eigen::Vector3d> projectToPlane(const std::vector<Eigen::Vector3d>& points, const Eigen::Vector3d& normal, const Eigen::Vector3d& mean);
