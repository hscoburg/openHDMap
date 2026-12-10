#include "PointCloudExportPlugin.h"
#include "core/WorkerPool.h"
#include <QtPlugin>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QSettings>
#include <QDir>
#include <QDebug>
#include <QFuture>
#include <QtConcurrent/QtConcurrent>
#include <QThread>
#include <QVector>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>
#include <vtkPointData.h>
#include <vtkDataArray.h>
#include <array>
#include <vector>
#include <cmath>
#include <limits>
#include <algorithm>
#include <unordered_map>
#include <atomic>
#include <cstdint>

#include "utils/SettingsDefaults.h"
#include "core/layer_type.h"

Q_PLUGIN_METADATA(IID "openHDMap.ExportPlugin" FILE "PointCloudExportPlugin.json")
Q_INTERFACES(IExportPlugin)

// Hilfsfunktion für Hashing von Voxel-Koordinaten
struct VoxelKey {
    int ix;
    int iy;
    int iz;
    bool operator==(const VoxelKey& other) const {
        return ix == other.ix && iy == other.iy && iz == other.iz;
    }
};
namespace std {
    template <>
    struct hash<VoxelKey> {
        std::size_t operator()(const VoxelKey& k) const {
            std::size_t h = std::hash<int>()(k.ix);
            h ^= std::hash<int>()(k.iy) + 0x9e3779b9 + (h << 6) + (h >> 2);
            h ^= std::hash<int>()(k.iz) + 0x9e3779b9 + (h << 6) + (h >> 2);
            return h;
        }
    };
}

struct VoxelEntry {
    double sumX = 0.0;
    double sumY = 0.0;
    double sumZ = 0.0;
    double sumNx = 0.0;
    double sumNy = 0.0;
    double sumNz = 0.0;
    std::uint32_t count = 0;
    int classId = 0;
};

struct SamplePoint {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double nx = 0.0;
    double ny = 0.0;
    double nz = 0.0;
    int classId = 0;
};

namespace {
    // Priority: Building > Vegetation > Terrain > Other
    // Layer mapping earlier in this file uses: terrain=1, building=2, vegetation=3.
    inline int classPriority(int classId) {
        switch (classId) {
        case 2: return 300; // Building
        case 3: return 200; // Vegetation
        case 1: return 100; // Terrain
        default: return 0;
        }
    }

    inline bool isFinitePoint(const SamplePoint& p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    }

    inline void sanitizeNormal(double& nx, double& ny, double& nz) {
        if (!std::isfinite(nx) || !std::isfinite(ny) || !std::isfinite(nz)) {
            nx = ny = nz = 0.0;
            return;
        }
        const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (!(len > 0.0) || !std::isfinite(len)) {
            nx = ny = nz = 0.0;
            return;
        }
        nx /= len;
        ny /= len;
        nz /= len;
    }

    inline void normalize3(double v[3]) {
        const double n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (n > 0.0 && std::isfinite(n)) {
            v[0] /= n;
            v[1] /= n;
            v[2] /= n;
        }
    }

    inline double dot3(const double a[3], const double b[3]) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    inline void cross3(const double a[3], const double b[3], double out[3]) {
        out[0] = a[1] * b[2] - a[2] * b[1];
        out[1] = a[2] * b[0] - a[0] * b[2];
        out[2] = a[0] * b[1] - a[1] * b[0];
    }

    enum class ProjectionPlane {
        XY,
        XZ,
        YZ
    };

    inline ProjectionPlane chooseProjectionPlaneFromNormal(const double nrm[3]) {
        const double ax = std::abs(nrm[0]);
        const double ay = std::abs(nrm[1]);
        const double az = std::abs(nrm[2]);
        if (ax >= ay && ax >= az) {
            return ProjectionPlane::YZ; // drop X
        }
        if (ay >= az) {
            return ProjectionPlane::XZ; // drop Y
        }
        return ProjectionPlane::XY; // drop Z
    }

    inline void projectToPlane(const double p[3], ProjectionPlane plane, double& u, double& v) {
        switch (plane) {
        case ProjectionPlane::XY:
            u = p[0];
            v = p[1];
            return;
        case ProjectionPlane::XZ:
            u = p[0];
            v = p[2];
            return;
        case ProjectionPlane::YZ:
            u = p[1];
            v = p[2];
            return;
        }
        u = p[0];
        v = p[1];
    }

    inline void planeOrigins(ProjectionPlane plane, double minX, double minY, double minZ, double& originU, double& originV) {
        switch (plane) {
        case ProjectionPlane::XY:
            originU = minX;
            originV = minY;
            return;
        case ProjectionPlane::XZ:
            originU = minX;
            originV = minZ;
            return;
        case ProjectionPlane::YZ:
            originU = minY;
            originV = minZ;
            return;
        }
        originU = minX;
        originV = minY;
    }
}

PointCloudExportPlugin::PointCloudExportPlugin(QObject* parent)
    : QObject(parent) {}

QWidget* PointCloudExportPlugin::settingsWidget(QWidget* parent) {
    QWidget* widget = new QWidget(parent);
    auto* layout = new QFormLayout(widget);
    auto* voxelSpin = new QDoubleSpinBox(widget);
    voxelSpin->setRange(0.01, 100.0);
    voxelSpin->setDecimals(3);

    // Lade Werte aus Settings oder verwende Standard
    QSettings settings = SettingsDefaults::userSettings();
    const double defaultVoxel = settings.value(SettingsDefaults::Keys::PointCloudVoxelSize,
                                               SettingsDefaults::PointCloudExport::voxelSize()).toDouble();
    const bool defaultSurfaceSampling = settings.value(SettingsDefaults::Keys::PointCloudSurfaceSampling,
                                                       SettingsDefaults::PointCloudExport::surfaceSamplingEnabled()).toBool();

    voxelSpin->setValue(defaultVoxel);
    currentOptions["voxelSize"] = defaultVoxel;

    auto* surfaceSamplingBox = new QCheckBox(tr("Surface densification"), widget);
    surfaceSamplingBox->setChecked(defaultSurfaceSampling);
    currentOptions["surfaceSampling"] = defaultSurfaceSampling;

    layout->addRow(tr("Voxel size:"), voxelSpin);
    layout->addRow(QString(), surfaceSamplingBox);

    // Bei Änderung: sowohl currentOptions als auch Settings aktualisieren
    connect(voxelSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v){
        currentOptions["voxelSize"] = v;
        QSettings s = SettingsDefaults::userSettings();
        s.setValue(SettingsDefaults::Keys::PointCloudVoxelSize, v);
        qDebug() << "[PointCloudExportPlugin] VoxelSize geändert auf:" << v;
    });

    connect(surfaceSamplingBox, &QCheckBox::toggled, this, [this](bool enabled){
        currentOptions["surfaceSampling"] = enabled;
        QSettings s = SettingsDefaults::userSettings();
        s.setValue(SettingsDefaults::Keys::PointCloudSurfaceSampling, enabled);
        qDebug() << "[PointCloudExportPlugin] SurfaceSampling geändert auf:" << enabled;
    });

    return widget;
}

void PointCloudExportPlugin::loadSettings(QSettings& settings) {
    currentOptions["voxelSize"] = settings.value(SettingsDefaults::Keys::PointCloudVoxelSize,
                                                  SettingsDefaults::PointCloudExport::voxelSize());
    currentOptions["surfaceSampling"] = settings.value(SettingsDefaults::Keys::PointCloudSurfaceSampling,
                                                        SettingsDefaults::PointCloudExport::surfaceSamplingEnabled());
    currentOptions["format"] = settings.value("plugins/PointCloudExportPlugin/format", "PLY");
}

void PointCloudExportPlugin::saveSettings(QSettings& settings) const {
    settings.setValue(SettingsDefaults::Keys::PointCloudVoxelSize,
                      currentOptions.value("voxelSize", SettingsDefaults::PointCloudExport::voxelSize()));
    settings.setValue(SettingsDefaults::Keys::PointCloudSurfaceSampling,
                      currentOptions.value("surfaceSampling",
                                             SettingsDefaults::PointCloudExport::surfaceSamplingEnabled()));
    settings.setValue("plugins/PointCloudExportPlugin/format", currentOptions.value("format", "PLY"));
}

bool PointCloudExportPlugin::exportData(const QList<vtkSmartPointer<vtkPolyData>>& layers,
                                        const QString& cellName,
                                        const QVariantMap& options,
                                        const QString& outDir) {
    qDebug() << "[PointCloudExportPlugin::exportData] called. layers.size()=" << layers.size() << ", cellName=" << cellName << ", outDir=" << outDir;
    if (layers.isEmpty()) {
        qWarning() << "[PointCloudExportPlugin::exportData] Keine Layer zum Exportieren übergeben!";
        return false;
    }
    for (const auto& mesh : layers) {
        qDebug() << "[PointCloudExportPlugin::exportData] mesh ptr:" << mesh.GetPointer() << ", refCount:" << (mesh ? mesh->GetReferenceCount() : -1);
        if (!mesh || mesh->GetNumberOfPoints() == 0) {
            qWarning() << "[PointCloudExportPlugin::exportData] Ungültiges oder leeres Mesh in Layer-Liste!";
            return false;
        }
    }

    const double voxelSize = options.value("voxelSize",
                                           currentOptions.value("voxelSize",
                                                                SettingsDefaults::PointCloudExport::voxelSize()).toDouble()).toDouble();
    if (voxelSize <= 0.0) {
        qWarning() << "[PointCloudExportPlugin::exportData] Ungültige Voxelgröße:" << voxelSize;
        return false;
    }

    const bool surfaceSampling = options.value("surfaceSampling",
                                               currentOptions.value("surfaceSampling",
                                                                    SettingsDefaults::PointCloudExport::surfaceSamplingEnabled()).toBool()).toBool();

    QString format = options.value("format", currentOptions.value("format", "PLY").toString()).toString();
    qDebug() << "[PointCloudExportPlugin::exportData] VoxelSize:" << voxelSize
             << "surfaceSampling:" << surfaceSampling
             << "format:" << format;
    QDir().mkpath(outDir);

    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    const auto checkCancel = [&]() -> bool {
        if (cancelFlag->load(std::memory_order_acquire)) {
            return true;
        }
        if (WorkerJob::isCancellationRequestedForCurrentThread()) {
            cancelFlag->store(true, std::memory_order_release);
            return true;
        }
        return false;
    };

    // Klassen aus der Ebene des Meshes: 1=Oberfläche, 2=Gebäude, 3=Vegetation (sonst 0).
    // Die Position in der Liste ist nicht verlässlich (fehlende oder abgewählte Ebenen, andere Ladereihenfolge).
    std::vector<int> classIds;
    classIds.reserve(layers.size());
    for (int i = 0; i < layers.size(); ++i) {
        classIds.push_back(static_cast<int>(layerTypeForExport(layers[i], i)));
    }

    struct LayerTask {
        vtkSmartPointer<vtkPolyData> mesh;
        int classId = 0;
    };

    using VoxelMap = std::unordered_map<VoxelKey, VoxelEntry>;

    double minX = std::numeric_limits<double>::max();
    double minY = std::numeric_limits<double>::max();
    double minZ = std::numeric_limits<double>::max();
    bool hasPoints = false;
    size_t pointEstimate = 0;

    QVector<LayerTask> tasks;
    tasks.reserve(layers.size());

    for (int li = 0; li < layers.size(); ++li) {
        const auto& mesh = layers[li];
        if (!mesh) {
            qWarning() << "[PointCloudExportPlugin::exportData] Layer" << li << "ist null";
            continue;
        }
        if (checkCancel()) {
            qDebug() << "[PointCloudExportPlugin::exportData] Abbruch vor Verarbeitung von Layer" << li;
            return false;
        }
        auto* points = mesh->GetPoints();
        if (!points) {
            qWarning() << "[PointCloudExportPlugin::exportData] Layer" << li << "hat keine gültigen Punkte (vtkPoints==nullptr)!";
            continue;
        }

        const vtkIdType numPoints = points->GetNumberOfPoints();
        if (numPoints <= 0) {
            continue;
        }

        double p[3];
        for (vtkIdType pi = 0; pi < numPoints; ++pi) {
            if (checkCancel()) {
                qDebug() << "[PointCloudExportPlugin::exportData] Abbruch während Minimum-Ermittlung";
                return false;
            }
            points->GetPoint(pi, p);
            if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) {
                continue;
            }
            minX = std::min(minX, p[0]);
            minY = std::min(minY, p[1]);
            minZ = std::min(minZ, p[2]);
        }

        pointEstimate += static_cast<size_t>(numPoints);
        hasPoints = true;

        LayerTask task;
        task.mesh = mesh;
        task.classId = (li < static_cast<int>(classIds.size())) ? classIds[li] : 0;
        tasks.push_back(task);
    }

    if (!hasPoints) {
        qWarning() << "[PointCloudExportPlugin::exportData] Keine gültigen Punkte zum Export gefunden.";
        return false;
    }

    const double invVoxel = 1.0 / voxelSize;

    QVector<QFuture<void>> futures;
    futures.reserve(tasks.size());

    // When surfaceSampling is enabled, we aim for an approximately uniform point density on surfaces
    // by resampling each triangle on a local 2D grid in its own tangent plane with spacing voxelSize.
    // This avoids orientation-dependent density artifacts that can occur with axis-aligned voxel centroid sampling.
    QVector<VoxelMap> partialMaps;
    partialMaps.resize(tasks.size());

    if (surfaceSampling) {
        for (int i = 0; i < tasks.size(); ++i) {
            const int index = i;
            const LayerTask task = tasks[index];
            futures.push_back(QtConcurrent::run([task, index, minX, minY, minZ, invVoxel, voxelSize, &partialMaps, cancelFlag]() {
                VoxelMap local;
                auto* points = task.mesh ? task.mesh->GetPoints() : nullptr;
                if (!points) {
                    partialMaps[index] = std::move(local);
                    return;
                }

                vtkDataArray* pointNormals = nullptr;
                if (task.mesh && task.mesh->GetPointData()) {
                    pointNormals = task.mesh->GetPointData()->GetNormals();
                    if (pointNormals && pointNormals->GetNumberOfComponents() < 3) {
                        pointNormals = nullptr;
                    }
                }

                local.reserve(static_cast<size_t>(std::max<vtkIdType>(points->GetNumberOfPoints(), static_cast<vtkIdType>(1))));

                auto addPoint = [&](const double* coords, const double* normal) {
                    if (cancelFlag->load(std::memory_order_acquire)) {
                        return;
                    }
                    if (!std::isfinite(coords[0]) || !std::isfinite(coords[1]) || !std::isfinite(coords[2])) {
                        return;
                    }
                    const VoxelKey key{
                        static_cast<int>(std::floor((coords[0] - minX) * invVoxel)),
                        static_cast<int>(std::floor((coords[1] - minY) * invVoxel)),
                        static_cast<int>(std::floor((coords[2] - minZ) * invVoxel))
                    };
                    auto& entry = local[key];
                    const int pClass = task.classId;
                    const int pPrio = classPriority(pClass);
                    const int ePrio = classPriority(entry.classId);

                    if (entry.count == 0 || pPrio > ePrio) {
                        // Higher-priority class replaces the existing voxel content.
                        entry.sumX = coords[0];
                        entry.sumY = coords[1];
                        entry.sumZ = coords[2];
                        entry.sumNx = normal ? normal[0] : 0.0;
                        entry.sumNy = normal ? normal[1] : 0.0;
                        entry.sumNz = normal ? normal[2] : 0.0;
                        entry.count = 1;
                        entry.classId = pClass;
                        return;
                    }

                    if (pPrio == ePrio && pClass == entry.classId) {
                        // Same winning class: accumulate.
                        entry.sumX += coords[0];
                        entry.sumY += coords[1];
                        entry.sumZ += coords[2];
                        if (normal) {
                            entry.sumNx += normal[0];
                            entry.sumNy += normal[1];
                            entry.sumNz += normal[2];
                        }
                        entry.count += 1;
                        return;
                    }

                    // Lower priority class loses: ignore.
                };

                // If the mesh has no polygons, fall back to exporting its points.
                const bool hasPolys = task.mesh && task.mesh->GetPolys() && task.mesh->GetPolys()->GetNumberOfCells() > 0;
                if (!hasPolys) {
                    const vtkIdType numPoints = points->GetNumberOfPoints();
                    double p[3];
                    double n[3];
                    for (vtkIdType pi = 0; pi < numPoints; ++pi) {
                        if (cancelFlag->load(std::memory_order_acquire)) {
                            partialMaps[index] = std::move(local);
                            return;
                        }
                        points->GetPoint(pi, p);
                        const double* nPtr = nullptr;
                        if (pointNormals) {
                            pointNormals->GetTuple(pi, n);
                            double nx = n[0], ny = n[1], nz = n[2];
                            sanitizeNormal(nx, ny, nz);
                            n[0] = nx; n[1] = ny; n[2] = nz;
                            nPtr = n;
                        }
                        addPoint(p, nPtr);
                    }
                    partialMaps[index] = std::move(local);
                    return;
                }

                // Always include original vertices (with normals if available)
                {
                    const vtkIdType numPoints = points->GetNumberOfPoints();
                    double p[3];
                    double n[3];
                    for (vtkIdType pi = 0; pi < numPoints; ++pi) {
                        if (cancelFlag->load(std::memory_order_acquire)) {
                            partialMaps[index] = std::move(local);
                            return;
                        }
                        points->GetPoint(pi, p);
                        const double* nPtr = nullptr;
                        if (pointNormals) {
                            pointNormals->GetTuple(pi, n);
                            double nx = n[0], ny = n[1], nz = n[2];
                            sanitizeNormal(nx, ny, nz);
                            n[0] = nx; n[1] = ny; n[2] = nz;
                            nPtr = n;
                        }
                        addPoint(p, nPtr);
                    }
                }

                // Surface densification: resample each triangle on a local grid (spacing = voxelSize)
                auto* polys = task.mesh->GetPolys();
                polys->InitTraversal();
                vtkIdType npts = 0;
                const vtkIdType* pts = nullptr;
                double p0[3], p1[3], p2[3];

                constexpr double eps = 1e-12;
                while (polys->GetNextCell(npts, pts)) {
                    if (cancelFlag->load(std::memory_order_acquire)) {
                        partialMaps[index] = std::move(local);
                        return;
                    }
                    if (npts < 3) {
                        continue;
                    }

                    for (vtkIdType t = 1; t < npts - 1; ++t) {
                        points->GetPoint(pts[0], p0);
                        points->GetPoint(pts[t], p1);
                        points->GetPoint(pts[t + 1], p2);

                        // Build local orthonormal basis in triangle plane
                        double d1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
                        double d2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};

                        double e1[3] = {d1[0], d1[1], d1[2]};
                        double nrm[3];
                        cross3(d1, d2, nrm);
                        const double nrmLen2 = nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2];
                        if (!(nrmLen2 > eps) || !std::isfinite(nrmLen2)) {
                            continue;
                        }
                        normalize3(e1);
                        normalize3(nrm);
                        double e2[3];
                        cross3(nrm, e1, e2);
                        normalize3(e2);

                        // Triangle normal (unit length) assigned to all resampled points.
                        double nx = nrm[0];
                        double ny = nrm[1];
                        double nz = nrm[2];
                        sanitizeNormal(nx, ny, nz);
                        double nOut[3] = {nx, ny, nz};

                        // Project triangle to 2D (u,v) in this basis (origin at p0)
                        const double a_u = dot3(e1, d1);
                        const double a_v = dot3(e2, d1);
                        const double b_u = dot3(e1, d2);
                        const double b_v = dot3(e2, d2);

                        // Triangle vertices in 2D: A=(0,0), B=(a_u,a_v), C=(b_u,b_v)
                        const double minU = std::min({0.0, a_u, b_u});
                        const double maxU = std::max({0.0, a_u, b_u});
                        const double minV = std::min({0.0, a_v, b_v});
                        const double maxV = std::max({0.0, a_v, b_v});

                        const int iMin = static_cast<int>(std::floor(minU * invVoxel));
                        const int iMax = static_cast<int>(std::ceil(maxU * invVoxel));
                        const int jMin = static_cast<int>(std::floor(minV * invVoxel));
                        const int jMax = static_cast<int>(std::ceil(maxV * invVoxel));

                        // Precompute barycentric denominator in 2D
                        const double denom = (a_v - b_v) * (0.0 - b_u) + (b_u - a_u) * (0.0 - b_v);
                        if (!(std::abs(denom) > eps) || !std::isfinite(denom)) {
                            continue;
                        }
                        const double invDenom = 1.0 / denom;

                        for (int ii = iMin; ii <= iMax; ++ii) {
                            for (int jj = jMin; jj <= jMax; ++jj) {
                                if (cancelFlag->load(std::memory_order_acquire)) {
                                    partialMaps[index] = std::move(local);
                                    return;
                                }
                                const double u = static_cast<double>(ii) * voxelSize;
                                const double v = static_cast<double>(jj) * voxelSize;

                                // Barycentric coordinates for P=(u,v) w.r.t. A=(0,0),B=(a_u,a_v),C=(b_u,b_v)
                                const double alpha = ((a_v - b_v) * (u - b_u) + (b_u - a_u) * (v - b_v)) * invDenom;
                                const double beta = ((b_v - 0.0) * (u - b_u) + (0.0 - b_u) * (v - b_v)) * invDenom;
                                const double gamma = 1.0 - alpha - beta;

                                // Inside test (including edges), with small tolerance
                                constexpr double tol = -1e-9;
                                if (alpha < tol || beta < tol || gamma < tol) {
                                    continue;
                                }

                                SamplePoint sp{
                                    p0[0] + u * e1[0] + v * e2[0],
                                    p0[1] + u * e1[1] + v * e2[1],
                                    p0[2] + u * e1[2] + v * e2[2],
                                    nx,
                                    ny,
                                    nz,
                                    task.classId
                                };
                                double coords[3] = {sp.x, sp.y, sp.z};
                                addPoint(coords, nOut);
                            }
                        }
                    }
                }

                partialMaps[index] = std::move(local);
            }));
        }
    } else {
        for (int i = 0; i < tasks.size(); ++i) {
            const int index = i;
            const LayerTask task = tasks[index];
            futures.push_back(QtConcurrent::run([task, index, minX, minY, minZ, invVoxel, voxelSize, &partialMaps, cancelFlag]() {
                VoxelMap local;
                auto* points = task.mesh ? task.mesh->GetPoints() : nullptr;
                if (!points) {
                    partialMaps[index] = std::move(local);
                    return;
                }

                vtkDataArray* pointNormals = nullptr;
                if (task.mesh && task.mesh->GetPointData()) {
                    pointNormals = task.mesh->GetPointData()->GetNormals();
                    if (pointNormals && pointNormals->GetNumberOfComponents() < 3) {
                        pointNormals = nullptr;
                    }
                }

                local.reserve(static_cast<size_t>(std::max<vtkIdType>(points->GetNumberOfPoints(), static_cast<vtkIdType>(1))));

                auto addPoint = [&](const double* coords, const double* normal) {
                    if (cancelFlag->load(std::memory_order_acquire)) {
                        return;
                    }
                    if (!std::isfinite(coords[0]) || !std::isfinite(coords[1]) || !std::isfinite(coords[2])) {
                        return;
                    }
                    const VoxelKey key{
                        static_cast<int>(std::floor((coords[0] - minX) * invVoxel)),
                        static_cast<int>(std::floor((coords[1] - minY) * invVoxel)),
                        static_cast<int>(std::floor((coords[2] - minZ) * invVoxel))
                    };
                    auto& entry = local[key];
                    const int pClass = task.classId;
                    const int pPrio = classPriority(pClass);
                    const int ePrio = classPriority(entry.classId);

                    if (entry.count == 0 || pPrio > ePrio) {
                        entry.sumX = coords[0];
                        entry.sumY = coords[1];
                        entry.sumZ = coords[2];
                        entry.sumNx = normal ? normal[0] : 0.0;
                        entry.sumNy = normal ? normal[1] : 0.0;
                        entry.sumNz = normal ? normal[2] : 0.0;
                        entry.count = 1;
                        entry.classId = pClass;
                        return;
                    }

                    if (pPrio == ePrio && pClass == entry.classId) {
                        entry.sumX += coords[0];
                        entry.sumY += coords[1];
                        entry.sumZ += coords[2];
                        if (normal) {
                            entry.sumNx += normal[0];
                            entry.sumNy += normal[1];
                            entry.sumNz += normal[2];
                        }
                        entry.count += 1;
                        return;
                    }
                };

                // If the mesh has no polygons, fall back to exporting its points.
                const bool hasPolys = task.mesh && task.mesh->GetPolys() && task.mesh->GetPolys()->GetNumberOfCells() > 0;
                if (!hasPolys) {
                    double point[3];
                    double normal[3];
                    const vtkIdType numPoints = points->GetNumberOfPoints();
                    for (vtkIdType pi = 0; pi < numPoints; ++pi) {
                        if (cancelFlag->load(std::memory_order_acquire)) {
                            partialMaps[index] = std::move(local);
                            return;
                        }
                        points->GetPoint(pi, point);
                        const double* nPtr = nullptr;
                        if (pointNormals) {
                            pointNormals->GetTuple(pi, normal);
                            double nx = normal[0], ny = normal[1], nz = normal[2];
                            sanitizeNormal(nx, ny, nz);
                            normal[0] = nx; normal[1] = ny; normal[2] = nz;
                            nPtr = normal;
                        }
                        addPoint(point, nPtr);
                    }
                    partialMaps[index] = std::move(local);
                    return;
                }

                // Global grid resampling (spacing = voxelSize): sample each triangle on an axis-aligned 2D grid
                // chosen by the dominant normal axis. This avoids the "vertices only" behavior when
                // Flächendensifizierung is disabled.

                // Always include original vertices (with normals if available)
                {
                    double point[3];
                    double normal[3];
                    const vtkIdType numPoints = points->GetNumberOfPoints();
                    for (vtkIdType pi = 0; pi < numPoints; ++pi) {
                        if (cancelFlag->load(std::memory_order_acquire)) {
                            partialMaps[index] = std::move(local);
                            return;
                        }
                        points->GetPoint(pi, point);
                        const double* nPtr = nullptr;
                        if (pointNormals) {
                            pointNormals->GetTuple(pi, normal);
                            double nx = normal[0], ny = normal[1], nz = normal[2];
                            sanitizeNormal(nx, ny, nz);
                            normal[0] = nx; normal[1] = ny; normal[2] = nz;
                            nPtr = normal;
                        }
                        addPoint(point, nPtr);
                    }
                }

                auto* polys = task.mesh->GetPolys();
                polys->InitTraversal();
                vtkIdType npts = 0;
                const vtkIdType* pts = nullptr;
                double p0[3], p1[3], p2[3];

                constexpr double eps = 1e-12;
                while (polys->GetNextCell(npts, pts)) {
                    if (cancelFlag->load(std::memory_order_acquire)) {
                        partialMaps[index] = std::move(local);
                        return;
                    }
                    if (npts < 3) {
                        continue;
                    }

                    for (vtkIdType t = 1; t < npts - 1; ++t) {
                        points->GetPoint(pts[0], p0);
                        points->GetPoint(pts[t], p1);
                        points->GetPoint(pts[t + 1], p2);

                        // Triangle normal
                        double d1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
                        double d2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
                        double nrm[3];
                        cross3(d1, d2, nrm);
                        const double nrmLen2 = nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2];
                        if (!(nrmLen2 > eps) || !std::isfinite(nrmLen2)) {
                            continue;
                        }
                        normalize3(nrm);
                        double nx = nrm[0];
                        double ny = nrm[1];
                        double nz = nrm[2];
                        sanitizeNormal(nx, ny, nz);
                        double nOut[3] = {nx, ny, nz};

                        // Choose global projection plane based on dominant normal component
                        const ProjectionPlane plane = chooseProjectionPlaneFromNormal(nrm);
                        double originU = 0.0;
                        double originV = 0.0;
                        planeOrigins(plane, minX, minY, minZ, originU, originV);

                        double u0 = 0.0, v0 = 0.0;
                        double u1 = 0.0, v1 = 0.0;
                        double u2 = 0.0, v2 = 0.0;
                        projectToPlane(p0, plane, u0, v0);
                        projectToPlane(p1, plane, u1, v1);
                        projectToPlane(p2, plane, u2, v2);

                        // Bounding box in (u,v)
                        const double minU = std::min({u0, u1, u2});
                        const double maxU = std::max({u0, u1, u2});
                        const double minV = std::min({v0, v1, v2});
                        const double maxV = std::max({v0, v1, v2});

                        // Expand by one cell to be robust against numeric edge cases
                        const int iMin = static_cast<int>(std::floor((minU - originU) * invVoxel)) - 1;
                        const int iMax = static_cast<int>(std::floor((maxU - originU) * invVoxel)) + 1;
                        const int jMin = static_cast<int>(std::floor((minV - originV) * invVoxel)) - 1;
                        const int jMax = static_cast<int>(std::floor((maxV - originV) * invVoxel)) + 1;

                        // Barycentric denom in projected 2D
                        const double denom = (v1 - v2) * (u0 - u2) + (u2 - u1) * (v0 - v2);
                        if (!(std::abs(denom) > eps) || !std::isfinite(denom)) {
                            continue;
                        }
                        const double invDenom = 1.0 / denom;

                        constexpr double tol = -1e-9;
                        for (int ii = iMin; ii <= iMax; ++ii) {
                            for (int jj = jMin; jj <= jMax; ++jj) {
                                if (cancelFlag->load(std::memory_order_acquire)) {
                                    partialMaps[index] = std::move(local);
                                    return;
                                }

                                const double u = originU + (static_cast<double>(ii) + 0.5) * voxelSize;
                                const double v = originV + (static_cast<double>(jj) + 0.5) * voxelSize;

                                const double alpha = ((v1 - v2) * (u - u2) + (u2 - u1) * (v - v2)) * invDenom;
                                const double beta = ((v2 - v0) * (u - u2) + (u0 - u2) * (v - v2)) * invDenom;
                                const double gamma = 1.0 - alpha - beta;

                                if (alpha < tol || beta < tol || gamma < tol) {
                                    continue;
                                }

                                double p[3] = {
                                    alpha * p0[0] + beta * p1[0] + gamma * p2[0],
                                    alpha * p0[1] + beta * p1[1] + gamma * p2[1],
                                    alpha * p0[2] + beta * p1[2] + gamma * p2[2]
                                };
                                addPoint(p, nOut);
                            }
                        }
                    }
                }
                partialMaps[index] = std::move(local);
            }));
        }
    }

    bool pending = true;
    while (pending) {
        if (checkCancel()) {
            qDebug() << "[PointCloudExportPlugin::exportData] Abbruch während paralleler Verarbeitung";
        }
        pending = false;
        for (auto& future : futures) {
            if (!future.isFinished()) {
                pending = true;
                break;
            }
        }
        if (pending && !cancelFlag->load(std::memory_order_acquire)) {
            QThread::msleep(10);
        } else {
            pending = false;
        }
    }

    for (auto& future : futures) {
        future.waitForFinished();
    }

    if (cancelFlag->load(std::memory_order_acquire)) {
        qDebug() << "[PointCloudExportPlugin::exportData] Abbruch nach paralleler Verarbeitung";
        return false;
    }

    // Merge per-layer voxel maps into a single map (memory scales with number of voxels, not number of sampled points).
    VoxelMap voxelMap;
    voxelMap.reserve(std::max<size_t>(pointEstimate, static_cast<size_t>(tasks.size()) * 128));
    for (const auto& partial : partialMaps) {
        if (checkCancel()) {
            qDebug() << "[PointCloudExportPlugin::exportData] Abbruch während Zusammenführung";
            return false;
        }
        for (const auto& kv : partial) {
            const VoxelKey& key = kv.first;
            const VoxelEntry& entry = kv.second;
            auto& combined = voxelMap[key];
            const int inPrio = classPriority(entry.classId);
            const int curPrio = classPriority(combined.classId);

            if (combined.count == 0 || inPrio > curPrio) {
                combined = entry;
                continue;
            }

            if (inPrio == curPrio && entry.classId == combined.classId) {
                combined.sumX += entry.sumX;
                combined.sumY += entry.sumY;
                combined.sumZ += entry.sumZ;
                combined.sumNx += entry.sumNx;
                combined.sumNy += entry.sumNy;
                combined.sumNz += entry.sumNz;
                combined.count += entry.count;
                continue;
            }

            // Lower priority loses: ignore.
        }
    }

    // Export
    QString fileName = outDir + "/" + cellName + "." + format.toLower();
    if (checkCancel()) {
        qDebug() << "[PointCloudExportPlugin::exportData] Abbruch vor Dateischreiben";
        return false;
    }
    const std::size_t validVertexCount = static_cast<std::size_t>(std::count_if(
        voxelMap.cbegin(), voxelMap.cend(), [](const auto& kv) { return kv.second.count > 0; }));
    if (format == "PLY") {
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "[PointCloudExportPlugin::exportData] Datei kann nicht geöffnet werden:" << fileName;
            return false;
        }
        QTextStream out(&file);
        out << "ply\nformat ascii 1.0\n";
        out << "element vertex " << validVertexCount << "\n";
        // double: float32 hätte bei UTM-Koordinaten nur 0,5 m Auflösung.
        out << "property double x\nproperty double y\nproperty double z\n";
        out << "property float nx\nproperty float ny\nproperty float nz\n";
        out << "property uchar semantic_class_id\n";
        out << "end_header\n";
        out.setRealNumberNotation(QTextStream::SmartNotation);
        out.setRealNumberPrecision(12); // Hohe Präzision für Koordinaten
        for (const auto& [key, entry] : voxelMap) {
            if (checkCancel()) {
                qDebug() << "[PointCloudExportPlugin::exportData] Abbruch während PLY-Schreiben";
                file.close();
                QFile::remove(fileName);
                return false;
            }
            if (entry.count == 0) {
                continue;
            }
            const double invCount = 1.0 / static_cast<double>(entry.count);
            const double x = entry.sumX * invCount;
            const double y = entry.sumY * invCount;
            const double z = entry.sumZ * invCount;
            double nx = entry.sumNx * invCount;
            double ny = entry.sumNy * invCount;
            double nz = entry.sumNz * invCount;
            sanitizeNormal(nx, ny, nz);
            out << x << " " << y << " " << z << " " << nx << " " << ny << " " << nz << " " << entry.classId << "\n";
        }
        file.close();
    } else if (format == "XYZ") {
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "[PointCloudExportPlugin::exportData] Datei kann nicht geöffnet werden:" << fileName;
            return false;
        }
        QTextStream out(&file);
        out.setRealNumberNotation(QTextStream::SmartNotation);
        out.setRealNumberPrecision(12); // Hohe Präzision für Koordinaten
        for (const auto& [key, entry] : voxelMap) {
            if (checkCancel()) {
                qDebug() << "[PointCloudExportPlugin::exportData] Abbruch während XYZ-Schreiben";
                file.close();
                QFile::remove(fileName);
                return false;
            }
            if (entry.count == 0) {
                continue;
            }
            const double invCount = 1.0 / static_cast<double>(entry.count);
            const double x = entry.sumX * invCount;
            const double y = entry.sumY * invCount;
            const double z = entry.sumZ * invCount;
            out << x << " " << y << " " << z << " " << entry.classId << "\n";
        }
        file.close();
    } else if (format == "LAS") {
        qWarning() << "LAS-Export noch nicht implementiert!";
        return false;
    } else {
        qWarning() << "Unbekanntes PointCloud-Exportformat:" << format;
        return false;
    }
    return true;
}