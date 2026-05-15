#include "point_utils.h"
#include <QRegularExpression>
#include <QString>
#include <vector>
#include <Eigen/Dense>

std::vector<Eigen::Vector3d> extractPointsFromPosList(const QString& posListText) {
    std::vector<Eigen::Vector3d> points;
    auto coords = posListText.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    for (int i = 0; i + 2 < coords.size(); i += 3) {
        points.emplace_back(coords[i].toDouble(), coords[i+1].toDouble(), coords[i+2].toDouble());
    }
    return points;
}

std::vector<Eigen::Vector3d> filterPointsByDistance(const std::vector<Eigen::Vector3d>& points, double minDist) {
    std::vector<Eigen::Vector3d> filtered;
    for (const auto& p : points) {
        bool far = true;
        for (const auto& q : filtered) {
            if ((p - q).norm() < minDist) { far = false; break; }
        }
        if (far) filtered.push_back(p);
    }
    return filtered;
}

std::vector<Eigen::Vector3d> subsamplePoints(const std::vector<Eigen::Vector3d>& points, double minDist) {
    std::vector<Eigen::Vector3d> sampled;
    for (const auto& p : points) {
        bool keep = true;
        for (const auto& q : sampled) {
            if ((p - q).norm() < minDist) {
                keep = false;
                break;
            }
        }
        if (keep) sampled.push_back(p);
    }
    return sampled;
}

void fitPlanePCA(const std::vector<Eigen::Vector3d>& points, Eigen::Vector3d& normal, Eigen::Vector3d& mean) {
    Eigen::MatrixXd mat(points.size(), 3);
    for (size_t i = 0; i < points.size(); ++i)
        mat.row(i) = points[i];
    mean = mat.colwise().mean();
    Eigen::MatrixXd centered = mat.rowwise() - mean.transpose();
    Eigen::JacobiSVD<Eigen::MatrixXd> svd(centered, Eigen::ComputeThinU | Eigen::ComputeThinV);
    normal = svd.matrixV().col(2);
}

std::vector<Eigen::Vector3d> projectToPlane(const std::vector<Eigen::Vector3d>& points, const Eigen::Vector3d& normal, const Eigen::Vector3d& mean) {
    std::vector<Eigen::Vector3d> projected;
    for (const auto& p : points) {
        double dist = (p - mean).dot(normal);
        projected.push_back(p - dist * normal);
    }
    return projected;
}
