#include "SettingsDefaults.h"

#include <QDir>
#include <QList>
#include <QSettings>
#include <QVariant>

namespace SettingsDefaults {
namespace {
constexpr int kDefaultsVersion = 4;

struct DefaultEntry {
    const char* key;
    QVariant value;
};

struct MigratedDefaultEntry {
    const char* key;
    QVariant oldValue;
    QVariant newValue;
};

QList<DefaultEntry> defaultEntries()
{
    return QList<DefaultEntry>{
        {Keys::DefaultsVersion, kDefaultsVersion},
        {Keys::WorkingDir, defaultWorkingDir()},
        {Keys::TerrainBatchSize, Terrain::batchSize()},
        {Keys::WorkerPoolMaxThreads, WorkerPool::maxThreads()},
        {Keys::VegetationClassification, Vegetation::classification()},
        {Keys::VegetationDbscanEnabled, Vegetation::dbscanEnabled()},
        {Keys::VegetationDbscanEps, Vegetation::dbscanEps()},
        {Keys::VegetationDbscanMinPoints, Vegetation::dbscanMinPoints()},
        {Keys::VegetationDelaunayAlpha, Vegetation::delaunayAlpha()},
        {Keys::VegetationDelaunayOffset, Vegetation::delaunayOffset()},
        {Keys::VegetationDelaunayTolerance, Vegetation::delaunayTolerance()},
        {Keys::VegetationMinReturns, Vegetation::minReturns()},
        {Keys::VegetationMaxReturns, Vegetation::maxReturns()},
        {Keys::VegetationMinIntensity, Vegetation::minIntensity()},
        {Keys::VegetationMaxIntensity, Vegetation::maxIntensity()},
        {Keys::PointCloudVoxelSize, PointCloudExport::voxelSize()},
        {Keys::PointCloudSurfaceSampling, PointCloudExport::surfaceSamplingEnabled()},
        {Keys::ExportDefaultPlugin, QStringLiteral("Mesh Export")},
        {Keys::ExportDefaultFormat, QStringLiteral("OBJ")},
    };
}

QList<MigratedDefaultEntry> migratedDefaultEntries()
{
    return QList<MigratedDefaultEntry>{
        {Keys::WorkingDir, QStringLiteral("/root/openHDMap"), defaultWorkingDir()},
        {Keys::WorkerPoolMaxThreads, 16, WorkerPool::maxThreads()},
        {Keys::VegetationClassification, QString(), Vegetation::classification()},
        {Keys::VegetationClassification, QStringLiteral("20,21,22"), Vegetation::classification()},
        {Keys::VegetationDbscanMinPoints, 5, Vegetation::dbscanMinPoints()},
        {Keys::VegetationDelaunayAlpha, 1.0, Vegetation::delaunayAlpha()},
        {Keys::VegetationDelaunayAlpha, 0.0, Vegetation::delaunayAlpha()},
        {Keys::VegetationDelaunayOffset, 0.0, Vegetation::delaunayOffset()},
        {Keys::VegetationDelaunayTolerance, 0.5, Vegetation::delaunayTolerance()},
        {Keys::VegetationDelaunayTolerance, 0.001, Vegetation::delaunayTolerance()},
        {Keys::VegetationMinReturns, 2, Vegetation::minReturns()},
        {Keys::VegetationMaxIntensity, 255, Vegetation::maxIntensity()},
    };
}

void migrateUpdatedDefaults(QSettings& settings)
{
    const int storedVersion = settings.value(Keys::DefaultsVersion, 0).toInt();
    if (storedVersion >= kDefaultsVersion) {
        return;
    }

    for (const auto& entry : migratedDefaultEntries()) {
        if (!settings.contains(entry.key)) {
            continue;
        }
        if (settings.value(entry.key) == entry.oldValue) {
            settings.setValue(entry.key, entry.newValue);
        }
    }

    settings.setValue(Keys::DefaultsVersion, kDefaultsVersion);
}
} // namespace

QString defaultWorkingDir()
{
    return QDir::homePath() + QStringLiteral("/openHDMap");
}

QSettings userSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     QStringLiteral("openHDMap"), QStringLiteral("openHDMap"));
}

void ensureDefaults(QSettings& settings)
{
    migrateUpdatedDefaults(settings);
    const auto defaults = defaultEntries();
    for (const auto& entry : defaults) {
        if (!settings.contains(entry.key)) {
            settings.setValue(entry.key, entry.value);
        }
    }
}

void ensureGlobalDefaults()
{
    QSettings settings = userSettings();
    ensureDefaults(settings);
}

} // namespace SettingsDefaults
