#include "parse_functions.h"
#include "point_utils.h"
#include "dbscan_utils.h"
#include "mesh_utils.h"
#include "layer_type.h"
#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>
#include <vtkCellArray.h>
#include <vtkTriangle.h>
#include <vtkDelaunay2D.h>
#include <vtkCleanPolyData.h>
#include <vtkPolyDataNormals.h>
#include <vtkAppendPolyData.h>
#include <vtkVertexGlyphFilter.h>
#include <vtkHull.h>
#include <vtkDelaunay3D.h>
#include <vtkDataSetSurfaceFilter.h>
#include <set>
#include <Eigen/Dense>
#include <pdal/pdal.hpp>
#include <pdal/PointView.hpp>
#include <pdal/StageFactory.hpp>
#include <pdal/filters/DBSCANFilter.hpp>
#include <gdal_priv.h>
#include <cpl_conv.h>
#include <cmath>
#include <map>
#include <vector>
#include <mlpack/methods/dbscan/dbscan.hpp>
#include <mlpack/core.hpp>
#include <omp.h>
#include <QSettings>
#include "utils/SettingsDefaults.h"

namespace {

bool isPolygonElement(const QStringRef& name)
{
    return name.endsWith("Polygon") || name.endsWith("PolygonPatch");
}

bool contourOverlapsCell(const std::vector<Eigen::Vector3d>& points,
                         double minX, double maxX,
                         double minY, double maxY)
{
    if (points.empty()) {
        return false;
    }

    double surfaceMinX = points.front().x();
    double surfaceMaxX = points.front().x();
    double surfaceMinY = points.front().y();
    double surfaceMaxY = points.front().y();

    for (const auto& point : points) {
        surfaceMinX = std::min(surfaceMinX, point.x());
        surfaceMaxX = std::max(surfaceMaxX, point.x());
        surfaceMinY = std::min(surfaceMinY, point.y());
        surfaceMaxY = std::max(surfaceMaxY, point.y());
    }

    return surfaceMaxX >= minX && surfaceMinX <= maxX &&
           surfaceMaxY >= minY && surfaceMinY <= maxY;
}

std::vector<std::vector<Eigen::Vector3d>> extractSurfaceContours(QXmlStreamReader& xml,
                                                                 const QStringRef& surfaceName)
{
    std::vector<std::vector<Eigen::Vector3d>> contours;
    std::vector<Eigen::Vector3d> currentExterior;
    std::vector<Eigen::Vector3d> fallbackContour;
    bool insidePolygon = false;
    bool insideExterior = false;

    while (!(xml.isEndElement() && xml.name() == surfaceName)) {
        if (xml.isStartElement()) {
            const QStringRef name = xml.name();
            if (isPolygonElement(name)) {
                insidePolygon = true;
                currentExterior.clear();
            } else if (name.endsWith("exterior")) {
                insideExterior = true;
            } else if (name.endsWith("interior")) {
                insideExterior = false;
            } else if (name.endsWith("posList")) {
                auto points = extractPointsFromPosList(xml.readElementText());
                if (insidePolygon && insideExterior) {
                    if (currentExterior.empty()) {
                        currentExterior = std::move(points);
                    }
                } else if (fallbackContour.empty()) {
                    fallbackContour = std::move(points);
                }
            }
        } else if (xml.isEndElement()) {
            const QStringRef name = xml.name();
            if (isPolygonElement(name)) {
                if (currentExterior.size() > 2) {
                    contours.push_back(currentExterior);
                }
                currentExterior.clear();
                insidePolygon = false;
            } else if (name.endsWith("exterior") || name.endsWith("interior")) {
                insideExterior = false;
            }
        }

        xml.readNext();
    }

    if (contours.empty() && fallbackContour.size() > 2) {
        contours.push_back(fallbackContour);
    }

    return contours;
}

}

// --- Öffentliche API ---
vtkSmartPointer<vtkPolyData> createMeshFromGTiff(const QString& tiffPath)
{
    GDALAllRegister();
    GDALDataset* poDataset = (GDALDataset*)GDALOpen(tiffPath.toUtf8().constData(), GA_ReadOnly);
    if (!poDataset) return nullptr;
    int xSize = poDataset->GetRasterXSize();
    int ySize = poDataset->GetRasterYSize();
    float* scanline = (float*)CPLMalloc(sizeof(float)*xSize);
    double geoTransform[6];
    poDataset->GetGeoTransform(geoTransform);
    auto points = vtkSmartPointer<vtkPoints>::New();
    // UTM-Koordinaten brauchen double: float32 hat bei 5,5 Mio. m nur 0,5 m Auflösung.
    points->SetDataTypeToDouble();
    auto polys = vtkSmartPointer<vtkCellArray>::New();
    // NoData-Pixel (z. B. außerhalb der Landesfläche) erhalten keinen Punkt; Dreiecke an ihnen entfallen.
    int hasNoData = 0;
    const double noData = poDataset->GetRasterBand(1)->GetNoDataValue(&hasNoData);
    const float noDataF = static_cast<float>(noData);
    std::vector<vtkIdType> pointIds(static_cast<size_t>(xSize) * static_cast<size_t>(ySize), -1);
    for (int y = 0; y < ySize; ++y) {
        const CPLErr readStatus = poDataset->GetRasterBand(1)->RasterIO(
            GF_Read, 0, y, xSize, 1, scanline, xSize, 1, GDT_Float32, 0, 0);
        if (readStatus != CE_None) {
            qWarning() << "[createMeshFromGTiff] RasterIO failed for row" << y << "in" << tiffPath;
            CPLFree(scanline);
            GDALClose(poDataset);
            return nullptr;
        }
        for (int x = 0; x < xSize; ++x) {
            const float value = scanline[x];
            if (std::isnan(value) || (hasNoData && value == noDataF)) {
                continue;
            }
            // Der GDAL-Geotransform bezieht sich auf die Pixelecke, der Hoehenwert auf die Pixelmitte.
            double wx = geoTransform[0] + (x + 0.5) * geoTransform[1] + (y + 0.5) * geoTransform[2];
            double wy = geoTransform[3] + (x + 0.5) * geoTransform[4] + (y + 0.5) * geoTransform[5];
            pointIds[static_cast<size_t>(y) * xSize + x] = points->InsertNextPoint(wx, wy, value);
        }
    }
    auto addTriangle = [&polys](vtkIdType a, vtkIdType b, vtkIdType c) {
        if (a < 0 || b < 0 || c < 0) {
            return;
        }
        auto tri = vtkSmartPointer<vtkTriangle>::New();
        tri->GetPointIds()->SetId(0, a);
        tri->GetPointIds()->SetId(1, b);
        tri->GetPointIds()->SetId(2, c);
        polys->InsertNextCell(tri);
    };
    for (int y = 0; y < ySize-1; ++y) {
        for (int x = 0; x < xSize-1; ++x) {
            const vtkIdType p0 = pointIds[static_cast<size_t>(y) * xSize + x];
            const vtkIdType p1 = pointIds[static_cast<size_t>(y) * xSize + x + 1];
            const vtkIdType p2 = pointIds[static_cast<size_t>(y + 1) * xSize + x];
            const vtkIdType p3 = pointIds[static_cast<size_t>(y + 1) * xSize + x + 1];
            addTriangle(p0, p1, p2);
            addTriangle(p1, p3, p2);
        }
    }
    auto polyData = vtkSmartPointer<vtkPolyData>::New();
    polyData->SetPoints(points);
    polyData->SetPolys(polys);
    setLayerType(polyData, LayerType::Terrain);
    CPLFree(scanline);
    GDALClose(poDataset);
    return polyData;
}

vtkSmartPointer<vtkPolyData> createBuildingsMeshFromGML(const QString& gmlPath, const QString& cellName)
{
    QStringList parts = cellName.split('_');
    if (parts.size() != 2) return nullptr;
    bool ok1, ok2;
    int cellX = parts[0].toInt(&ok1);
    int cellY = parts[1].toInt(&ok2);
    if (!ok1 || !ok2) return nullptr;
    double minX = cellX * 1000;
    double maxX = (cellX + 1) * 1000;
    double minY = cellY * 1000;
    double maxY = (cellY + 1) * 1000;
    QFile file(gmlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return nullptr;
    QXmlStreamReader xml(&file);
    std::vector<vtkSmartPointer<vtkPolyData>> allMeshes;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && (
            xml.name().endsWith("RoofSurface") ||
            xml.name().endsWith("WallSurface") ||
            xml.name().endsWith("GroundSurface"))) {
            const QStringRef surfaceName = xml.name();
            const bool flattenToPlane = surfaceName.endsWith("RoofSurface");
            const auto contours = extractSurfaceContours(xml, surfaceName);
            for (const auto& points : contours) {
                if (!contourOverlapsCell(points, minX, maxX, minY, maxY)) {
                    continue;
                }
                if (points.size() > 2) {
                    auto mesh = meshFromSurface(points, {.flattenToPlane = flattenToPlane});
                    if (mesh) {
                        allMeshes.push_back(mesh);
                    }
                }
            }
        }
    }
    auto appendFilter = vtkSmartPointer<vtkAppendPolyData>::New();
    for (auto& mesh : allMeshes)
        appendFilter->AddInputData(mesh);
    appendFilter->Update();

    auto cleanFilter = vtkSmartPointer<vtkCleanPolyData>::New();
    cleanFilter->SetInputConnection(appendFilter->GetOutputPort());
    cleanFilter->ToleranceIsAbsoluteOn();
    cleanFilter->SetAbsoluteTolerance(0.0);
    cleanFilter->PointMergingOn();
    cleanFilter->Update();

    auto output = cleanFilter->GetOutput();
    qDebug() << "Final mesh: " << output->GetNumberOfPoints() << " Punkte,"
             << output->GetNumberOfCells() << " Zellen";
    auto normals = vtkSmartPointer<vtkPolyDataNormals>::New();
    normals->SetInputData(output);
    normals->Update();
    vtkSmartPointer<vtkPolyData> buildings = normals->GetOutput();
    setLayerType(buildings, LayerType::Buildings);
    return buildings;
}

vtkSmartPointer<vtkPolyData> createVegetationPointsFromLAZ(const QString& lazPath, const QString& classification)
{
    pdal::StageFactory factory;
    pdal::Options options;
    options.add("filename", lazPath.toStdString());
    pdal::Stage* reader = factory.createStage("readers.las");
    if (!reader) return nullptr;
    reader->setOptions(options);
    pdal::PointTable table;
    reader->prepare(table);
    pdal::PointViewSet viewSet = reader->execute(table);
    if (viewSet.empty()) {
        qWarning() << "[Vegetation] PDAL reader returned no views for" << lazPath;
        return nullptr;
    }
    auto view = *viewSet.begin();
    if (!view) {
        qWarning() << "[Vegetation] PDAL returned null view for" << lazPath;
        return nullptr;
    }
    QSettings settings = SettingsDefaults::userSettings();
    int minReturns = settings.value(SettingsDefaults::Keys::VegetationMinReturns,
                                    SettingsDefaults::Vegetation::minReturns()).toInt();
    int maxReturns = settings.value(SettingsDefaults::Keys::VegetationMaxReturns,
                                    SettingsDefaults::Vegetation::maxReturns()).toInt();
    int minIntensity = settings.value(SettingsDefaults::Keys::VegetationMinIntensity,
                                      SettingsDefaults::Vegetation::minIntensity()).toInt();
    int maxIntensity = settings.value(SettingsDefaults::Keys::VegetationMaxIntensity,
                                      SettingsDefaults::Vegetation::maxIntensity()).toInt();
    const QString classStr = !classification.isEmpty()
        ? classification
        : settings.value(SettingsDefaults::Keys::VegetationClassification,
                         SettingsDefaults::Vegetation::classification()).toString();
    QSet<int> allowedClasses;
    for (const QString& c : classStr.split(',', Qt::SkipEmptyParts)) {
        bool ok = false;
        const int value = c.trimmed().toInt(&ok);
        if (ok) {
            allowedClasses.insert(value);
        }
    }
    const bool filterByClassification = !allowedClasses.isEmpty();
    auto points = vtkSmartPointer<vtkPoints>::New();
    points->SetDataTypeToDouble(); // UTM-Koordinaten: float32 hätte nur 0,5 m Auflösung
    qDebug() << "Vegetation points loaded:" << view->size();
    if (view->size() == 0) {
        qWarning() << "[Vegetation] LAZ file contained zero points:" << lazPath;
        return nullptr;
    }
    for (pdal::PointId i = 0; i < view->size(); ++i) {
        int classification = view->getFieldAs<int>(pdal::Dimension::Id::Classification, i);
        if (!filterByClassification || allowedClasses.contains(classification)) {
            int number_of_returns = view->getFieldAs<int>(pdal::Dimension::Id::NumberOfReturns, i);
            int intensity = view->getFieldAs<int>(pdal::Dimension::Id::Intensity, i);
            if (number_of_returns >= minReturns && number_of_returns <= maxReturns &&
                intensity >= minIntensity && intensity <= maxIntensity) {
                double x = view->getFieldAs<double>(pdal::Dimension::Id::X, i);
                double y = view->getFieldAs<double>(pdal::Dimension::Id::Y, i);
                double z = view->getFieldAs<double>(pdal::Dimension::Id::Z, i);
                points->InsertNextPoint(x, y, z);
            }
        }
    }
    if (points->GetNumberOfPoints() == 0) {
        QStringList classList;
        for (int value : allowedClasses)
            classList << QString::number(value);
        qWarning() << "[Vegetation] No points passed filters for" << lazPath
                   << "classes" << (filterByClassification ? classList.join(',') : QString("<alle>"))
                   << "returns" << minReturns << "-" << maxReturns
                   << "intensity" << minIntensity << "-" << maxIntensity;
        return nullptr;
    }

    auto polyData = vtkSmartPointer<vtkPolyData>::New();
    polyData->SetPoints(points);
    qDebug() << "Vegetation points in polydata:" << polyData->GetNumberOfPoints();
    auto glyphFilter = vtkSmartPointer<vtkVertexGlyphFilter>::New();
    glyphFilter->SetInputData(polyData);
    glyphFilter->Update();
    vtkSmartPointer<vtkPolyData> vegetation = glyphFilter->GetOutput();
    setLayerType(vegetation, LayerType::Vegetation);
    return vegetation;
}

vtkSmartPointer<vtkPolyData> createSurfaceVegetationPointsFromLAZ(const QString& lazPath, double eps, int minPoints,
                                                                  const QString& classification)
{
    pdal::StageFactory factory;
    pdal::Options options;
    options.add("filename", lazPath.toStdString());
    pdal::Stage* reader = factory.createStage("readers.las");
    if (!reader) return nullptr;
    reader->setOptions(options);
    pdal::PointTable table;
    reader->prepare(table);
    pdal::PointViewSet viewSet = reader->execute(table);
    if (viewSet.empty()) {
        qWarning() << "[Vegetation] PDAL reader returned no views for" << lazPath;
        return nullptr;
    }
    auto view = *viewSet.begin();
    if (!view) {
        qWarning() << "[Vegetation] PDAL returned null view for" << lazPath;
        return nullptr;
    }
    QSettings settings = SettingsDefaults::userSettings();
    int minReturns = settings.value(SettingsDefaults::Keys::VegetationMinReturns,
                                    SettingsDefaults::Vegetation::minReturns()).toInt();
    int maxReturns = settings.value(SettingsDefaults::Keys::VegetationMaxReturns,
                                    SettingsDefaults::Vegetation::maxReturns()).toInt();
    int minIntensity = settings.value(SettingsDefaults::Keys::VegetationMinIntensity,
                                      SettingsDefaults::Vegetation::minIntensity()).toInt();
    int maxIntensity = settings.value(SettingsDefaults::Keys::VegetationMaxIntensity,
                                      SettingsDefaults::Vegetation::maxIntensity()).toInt();
    const QString classStr = !classification.isEmpty()
        ? classification
        : settings.value(SettingsDefaults::Keys::VegetationClassification,
                         SettingsDefaults::Vegetation::classification()).toString();
    QSet<int> allowedClasses;
    for (const QString& c : classStr.split(',', Qt::SkipEmptyParts)) {
        bool ok = false;
        const int value = c.trimmed().toInt(&ok);
        if (ok) {
            allowedClasses.insert(value);
        }
    }
    const bool filterByClassification = !allowedClasses.isEmpty();
    if (view->size() == 0) {
        qWarning() << "[Vegetation] LAZ file contained zero points:" << lazPath;
        return nullptr;
    }

    std::vector<Eigen::Vector3d> vegPoints;
    for (pdal::PointId i = 0; i < view->size(); ++i) {
        int classification = view->getFieldAs<int>(pdal::Dimension::Id::Classification, i);
        if (!filterByClassification || allowedClasses.contains(classification)) {
            int number_of_returns = view->getFieldAs<int>(pdal::Dimension::Id::NumberOfReturns, i);
            int intensity = view->getFieldAs<int>(pdal::Dimension::Id::Intensity, i);
            if (number_of_returns >= minReturns && number_of_returns <= maxReturns &&
                intensity >= minIntensity && intensity <= maxIntensity) {
                double x = view->getFieldAs<double>(pdal::Dimension::Id::X, i);
                double y = view->getFieldAs<double>(pdal::Dimension::Id::Y, i);
                double z = view->getFieldAs<double>(pdal::Dimension::Id::Z, i);
                vegPoints.push_back(Eigen::Vector3d(x, y, z));
            }
        }
    }
    qDebug() << "Vegetation points loaded:" << vegPoints.size();
    if (vegPoints.empty()) {
        QStringList classList;
        for (int value : allowedClasses)
            classList << QString::number(value);
        qWarning() << "[Vegetation] No points passed filters for" << lazPath
                   << "classes" << (filterByClassification ? classList.join(',') : QString("<alle>"))
                   << "returns" << minReturns << "-" << maxReturns
                   << "intensity" << minIntensity << "-" << maxIntensity;
        return nullptr;
    }

    const double chunkSize = 100.0;
    auto chunks = splitPointCloudIntoChunks(vegPoints, chunkSize);
    qDebug() << "Point cloud split into" << chunks.size() << "chunks";
    std::map<int, std::vector<Eigen::Vector3d>> globalClusters;
    int globalClusterId = 0;
    #pragma omp parallel
    {
        std::map<int, std::vector<Eigen::Vector3d>> localClusters;
        #pragma omp for schedule(dynamic)
        for (size_t i = 0; i < chunks.size(); ++i) {
            const auto& chunk = chunks[i];
            if (chunk.size() < minPoints) continue;
            qDebug() << "Running DBSCAN on chunk with" << chunk.size() << "points";
            auto labels = runDBSCANWithMlpack(chunk, eps, minPoints);
            std::map<int, std::vector<Eigen::Vector3d>> chunkClusters;
            for (size_t j = 0; j < labels.size(); ++j) {
                if (labels[j] < 0) continue;
                chunkClusters[labels[j]].push_back(chunk[j]);
            }
            #pragma omp critical
            {
                for (auto& [localId, clusterPoints] : chunkClusters) {
                    globalClusters[globalClusterId++] = clusterPoints;
                }
            }
        }
    }
    qDebug() << "Total clusters after DBSCAN:" << globalClusters.size();
    if (globalClusters.empty()) {
        qWarning() << "[Vegetation] DBSCAN found no clusters for" << lazPath;
        return nullptr;
    }
    for (const auto& [id, pts] : globalClusters)
        qDebug() << "Cluster" << id << "size:" << pts.size();
    const int maxClusterSize = 200000;
    std::vector<vtkSmartPointer<vtkPolyData>> allSurfaces;
    #pragma omp parallel
    {
        std::vector<vtkSmartPointer<vtkPolyData>> localSurfaces;
        #pragma omp for schedule(dynamic)
        for (size_t i = 0; i < globalClusters.size(); ++i) {
            const auto& clusterId = i;
            const auto& clusterPoints = globalClusters[clusterId];
            if (clusterPoints.size() < 4) continue;
            auto subClusters = splitLargeCluster(clusterPoints, maxClusterSize);
            for (const auto& subCluster : subClusters) {
                if (subCluster.size() < 4) continue;
                vtkSmartPointer<vtkPolyData> surface = findSurfacePoints(subCluster);
                if (!surface || surface->GetNumberOfCells() == 0) continue;
                localSurfaces.push_back(surface);
            }
        }
        #pragma omp critical
        {
            allSurfaces.insert(allSurfaces.end(), localSurfaces.begin(), localSurfaces.end());
        }
    }
    if (allSurfaces.empty()) {
        qWarning() << "[Vegetation] DBSCAN produced clusters but no surfaces for" << lazPath;
        return nullptr;
    }

    auto appendFilter = vtkSmartPointer<vtkAppendPolyData>::New();
    for (const auto& surf : allSurfaces)
        appendFilter->AddInputData(surf);
    appendFilter->Update();
    auto output = appendFilter->GetOutput();
    qDebug() << "Final mesh: " << output->GetNumberOfPoints() << " Punkte,"
             << output->GetNumberOfCells() << " Zellen";
    if (output->GetNumberOfCells() == 0)
        return nullptr;

    auto normals = vtkSmartPointer<vtkPolyDataNormals>::New();
    normals->SetInputData(appendFilter->GetOutput());
    normals->Update();
    vtkSmartPointer<vtkPolyData> vegetation = normals->GetOutput();
    setLayerType(vegetation, LayerType::Vegetation);
    return vegetation;
}

QString findGMLFileForCell(const QString& cell, const QString& glmFolder) {
    QDir dir(glmFolder);
    QStringList filters;
    filters << QString("*%1*.gml").arg(cell);
    auto files = dir.entryList(filters, QDir::Files);
    if (!files.isEmpty())
        return dir.absoluteFilePath(files.first());
    return QString();
}
