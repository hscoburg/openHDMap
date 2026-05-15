#pragma once

#include <QSettings>
#include <QString>

namespace SettingsDefaults {

QString defaultWorkingDir();
QSettings userSettings();
void ensureDefaults(QSettings& settings);
void ensureGlobalDefaults();

namespace Keys {
    inline constexpr const char* WorkingDir = "General/workingDir";
    inline constexpr const char* DefaultsVersion = "General/defaultsVersion";
    inline constexpr const char* TerrainBatchSize = "terrain/batchSize";
    inline constexpr const char* WorkerPoolMaxThreads = "workerPool/maxThreads";
    inline constexpr const char* VegetationClassification = "vegetation/classification";
    inline constexpr const char* VegetationDbscanEnabled = "vegetation/dbscan_enabled";
    inline constexpr const char* VegetationDbscanEps = "vegetation/dbscan_eps";
    inline constexpr const char* VegetationDbscanMinPoints = "vegetation/dbscan_min_points";
    inline constexpr const char* VegetationDelaunayAlpha = "vegetation/delaunay_alpha";
    inline constexpr const char* VegetationDelaunayOffset = "vegetation/delaunay_offset";
    inline constexpr const char* VegetationDelaunayTolerance = "vegetation/delaunay_tolerance";
    inline constexpr const char* VegetationMinReturns = "vegetation/min_returns";
    inline constexpr const char* VegetationMaxReturns = "vegetation/max_returns";
    inline constexpr const char* VegetationMinIntensity = "vegetation/min_intensity";
    inline constexpr const char* VegetationMaxIntensity = "vegetation/max_intensity";
    inline constexpr const char* PointCloudVoxelSize = "plugins/PointCloudExportPlugin/voxelSize";
    inline constexpr const char* PointCloudSurfaceSampling = "plugins/PointCloudExportPlugin/surfaceSampling";
    inline constexpr const char* ExportDefaultPlugin = "export/defaultPlugin";
    inline constexpr const char* ExportDefaultFormat = "export/defaultFormat";
}

namespace Terrain {
    inline int batchSize() { return 20; }
}

namespace WorkerPool {
    inline int maxThreads() { return 8; }
}

namespace Vegetation {
    inline bool dbscanEnabled() { return true; }
    inline double dbscanEps() { return 2.0; }
    inline int dbscanMinPoints() { return 10; }
    inline double delaunayAlpha() { return 1.5; }
    inline double delaunayTolerance() { return 0.001; }
    inline double delaunayOffset() { return 2.5; }
    inline int minReturns() { return 3; }
    inline int maxReturns() { return 10; }
    inline int minIntensity() { return 30; }
    inline int maxIntensity() { return 65535; }
    inline QString classification() { return QStringLiteral("20"); }
}

namespace PointCloudExport {
    inline double voxelSize() { return 1.0; }
    inline bool surfaceSamplingEnabled() { return false; }
}

} // namespace SettingsDefaults
