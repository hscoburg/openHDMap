#include "mesh_utils.h"
#include "utils/SettingsDefaults.h"
#include <vtkSmartPointer.h>
#include <vtkCellArray.h>
#include <vtkContourTriangulator.h>
#include <vtkIdList.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>
#include <vtkCleanPolyData.h>
#include <vtkDelaunay3D.h>
#include <vtkDataSetSurfaceFilter.h>
#include <vtkPolyDataNormals.h>
#include <vtkVertexGlyphFilter.h>
#include <QSettings>
#include <cmath>
#include <vector>
#include <Eigen/Dense>

namespace {

struct PlaneFrame {
    Eigen::Vector3d origin;
    Eigen::Vector3d axisU;
    Eigen::Vector3d axisV;
};

struct SurfaceVertex {
    Eigen::Vector2d uv;
    Eigen::Vector3d xyz;
};

std::vector<Eigen::Vector3d> sanitizeSurfaceContour(const std::vector<Eigen::Vector3d>& points)
{
    constexpr double minDistanceSquared = 1e-8;
    std::vector<Eigen::Vector3d> sanitized;
    sanitized.reserve(points.size());

    for (const auto& point : points) {
        if (sanitized.empty() || (point - sanitized.back()).squaredNorm() > minDistanceSquared) {
            sanitized.push_back(point);
        }
    }

    if (sanitized.size() > 1 &&
        (sanitized.front() - sanitized.back()).squaredNorm() <= minDistanceSquared) {
        sanitized.pop_back();
    }

    return sanitized;
}

double triangleArea2D(const Eigen::Vector2d& a, const Eigen::Vector2d& b, const Eigen::Vector2d& c)
{
    const Eigen::Vector2d ab = b - a;
    const Eigen::Vector2d ac = c - a;
    return std::abs((ab.x() * ac.y()) - (ab.y() * ac.x())) * 0.5;
}

double pointLineDistance2D(const Eigen::Vector2d& point,
                           const Eigen::Vector2d& lineStart,
                           const Eigen::Vector2d& lineEnd)
{
    const Eigen::Vector2d line = lineEnd - lineStart;
    const double lineLengthSquared = line.squaredNorm();
    if (lineLengthSquared <= 1e-12) {
        return (point - lineStart).norm();
    }

    const double t = std::clamp((point - lineStart).dot(line) / lineLengthSquared, 0.0, 1.0);
    const Eigen::Vector2d projection = lineStart + t * line;
    return (point - projection).norm();
}

PlaneFrame buildPlaneFrame(const std::vector<Eigen::Vector3d>& points)
{
    Eigen::MatrixXd mat(points.size(), 3);
    for (size_t i = 0; i < points.size(); ++i) {
        mat.row(i) = points[i];
    }

    const Eigen::Vector3d origin = mat.colwise().mean();
    const Eigen::MatrixXd centered = mat.rowwise() - origin.transpose();
    const Eigen::JacobiSVD<Eigen::MatrixXd> svd(centered, Eigen::ComputeThinV);

    Eigen::Vector3d axisU = svd.matrixV().col(0).normalized();
    Eigen::Vector3d axisV = svd.matrixV().col(1).normalized();

    if (axisU.squaredNorm() < 1e-12) {
        axisU = Eigen::Vector3d::UnitX();
    }
    if (axisV.squaredNorm() < 1e-12 || std::abs(axisU.dot(axisV)) > 0.999) {
        axisV = axisU.unitOrthogonal().normalized();
    }

    return {origin, axisU, axisV};
}

std::vector<SurfaceVertex> simplifySurfaceContour(const std::vector<Eigen::Vector3d>& contour,
                                                  const PlaneFrame& planeFrame)
{
    constexpr double nearDuplicateTolerance = 0.05;
    constexpr double collinearDistanceTolerance = 0.02;
    constexpr double minTriangleArea = 1e-4;

    std::vector<SurfaceVertex> vertices;
    vertices.reserve(contour.size());
    for (const auto& point : contour) {
        const Eigen::Vector3d relative = point - planeFrame.origin;
        const Eigen::Vector2d uv(relative.dot(planeFrame.axisU), relative.dot(planeFrame.axisV));
        if (vertices.empty() || (uv - vertices.back().uv).norm() > nearDuplicateTolerance) {
            vertices.push_back({uv, point});
        }
    }

    if (vertices.size() > 1 && (vertices.front().uv - vertices.back().uv).norm() <= nearDuplicateTolerance) {
        vertices.pop_back();
    }

    bool changed = true;
    while (changed && vertices.size() > 3) {
        changed = false;
        for (size_t i = 0; i < vertices.size(); ++i) {
            const size_t prevIndex = (i + vertices.size() - 1) % vertices.size();
            const size_t nextIndex = (i + 1) % vertices.size();
            const auto& prev = vertices[prevIndex].uv;
            const auto& current = vertices[i].uv;
            const auto& next = vertices[nextIndex].uv;

            const double area = triangleArea2D(prev, current, next);
            const double distance = pointLineDistance2D(current, prev, next);
            const bool nearlyCollinear = area <= minTriangleArea && distance <= collinearDistanceTolerance;
            const bool veryShortEdges = (current - prev).norm() <= nearDuplicateTolerance ||
                                        (next - current).norm() <= nearDuplicateTolerance;

            if (nearlyCollinear || veryShortEdges) {
                vertices.erase(vertices.begin() + static_cast<std::ptrdiff_t>(i));
                changed = true;
                break;
            }
        }
    }

    return vertices;
}

}

vtkSmartPointer<vtkPolyData> meshFromSurface(const std::vector<Eigen::Vector3d>& points,
                                            SurfaceMeshOptions options) {
    const auto contour = sanitizeSurfaceContour(points);
    if (contour.size() < 3) return nullptr;

    const auto planeFrame = buildPlaneFrame(contour);
    const auto simplifiedContour = simplifySurfaceContour(contour, planeFrame);
    if (simplifiedContour.size() < 3) return nullptr;

    auto outputPoints = vtkSmartPointer<vtkPoints>::New();
    outputPoints->SetDataTypeToDouble(); // UTM-Koordinaten: float32 hätte nur 0,5 m Auflösung
    auto projectedPoints = vtkSmartPointer<vtkPoints>::New();
    for (const auto& vertex : simplifiedContour) {
        const double u = vertex.uv.x();
        const double v = vertex.uv.y();
        projectedPoints->InsertNextPoint(u, v, 0.0);

        const Eigen::Vector3d outputPoint = options.flattenToPlane
            ? (planeFrame.origin + (u * planeFrame.axisU) + (v * planeFrame.axisV))
            : vertex.xyz;
        outputPoints->InsertNextPoint(outputPoint.x(), outputPoint.y(), outputPoint.z());
    }

    auto triangles = vtkSmartPointer<vtkCellArray>::New();
    auto polygon = vtkSmartPointer<vtkIdList>::New();
    for (vtkIdType i = 0; i < static_cast<vtkIdType>(simplifiedContour.size()); ++i) {
        polygon->InsertNextId(i);
    }

    if (!vtkContourTriangulator::TriangulatePolygon(polygon, projectedPoints, triangles)) {
        return nullptr;
    }

    auto polyData = vtkSmartPointer<vtkPolyData>::New();
    polyData->SetPoints(outputPoints);
    polyData->SetPolys(triangles);
    return polyData;
}

vtkSmartPointer<vtkPolyData> findSurfacePoints(const std::vector<Eigen::Vector3d>& clusterPoints) {
    QSettings settings = SettingsDefaults::userSettings();
    double delaunayAlpha = settings.value("vegetation/delaunay_alpha", 0.0).toDouble();
    double delaunayTolerance = settings.value("vegetation/delaunay_tolerance", 0.001).toDouble();
    double delaunayOffset = settings.value("vegetation/delaunay_offset", 0.0).toDouble();
    vtkSmartPointer<vtkPoints> points = vtkSmartPointer<vtkPoints>::New();
    points->SetDataTypeToDouble(); // UTM-Koordinaten: float32 hätte nur 0,5 m Auflösung
    for (const auto& p : clusterPoints)
        points->InsertNextPoint(p.x(), p.y(), p.z());
    vtkSmartPointer<vtkPolyData> polyData = vtkSmartPointer<vtkPolyData>::New();
    polyData->SetPoints(points);

    auto glyphFilter = vtkSmartPointer<vtkVertexGlyphFilter>::New();
    glyphFilter->SetInputData(polyData);
    glyphFilter->Update();

    auto cleanFilter = vtkSmartPointer<vtkCleanPolyData>::New();
    cleanFilter->SetInputConnection(glyphFilter->GetOutputPort());
    cleanFilter->ToleranceIsAbsoluteOn();
    cleanFilter->SetAbsoluteTolerance(0.0);
    cleanFilter->PointMergingOn();
    cleanFilter->ConvertLinesToPointsOff();
    cleanFilter->ConvertPolysToLinesOff();
    cleanFilter->ConvertStripsToPolysOff();
    cleanFilter->Update();

    if (cleanFilter->GetOutput()->GetNumberOfPoints() < 4) {
        return nullptr;
    }

    vtkSmartPointer<vtkDelaunay3D> delaunay = vtkSmartPointer<vtkDelaunay3D>::New();
    delaunay->SetInputConnection(cleanFilter->GetOutputPort());
    delaunay->SetAlpha(delaunayAlpha);
    delaunay->SetTolerance(delaunayTolerance);
    delaunay->SetOffset(delaunayOffset);
    delaunay->SetOutputPointsPrecision(vtkAlgorithm::DOUBLE_PRECISION);
    delaunay->Update();
    vtkSmartPointer<vtkDataSetSurfaceFilter> surfaceFilter = vtkSmartPointer<vtkDataSetSurfaceFilter>::New();
    surfaceFilter->SetInputConnection(delaunay->GetOutputPort());
    surfaceFilter->Update();
    vtkSmartPointer<vtkPolyData> surface = surfaceFilter->GetOutput();
    return surface;
}
