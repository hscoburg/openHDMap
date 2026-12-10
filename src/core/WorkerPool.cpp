#include "WorkerPool.h"
#include "parse_functions.h"
#include "../plugins/ExportPlugin/IExportPlugin.h"
#include <QProgressDialog>
#include <QThread>
#include <QDebug>
#include <QFile>
#include <QTimer>
#include <QApplication>
#include <QMetaType>
#include <QDir>
#include <QSettings>
#include "utils/SettingsDefaults.h"
#include <QMutexLocker>
#include <cmath>

// Qt Metatype für vtkSmartPointer registrieren
Q_DECLARE_METATYPE(vtkSmartPointer<vtkPolyData>)

namespace {
class CurrentJobScope
{
public:
    explicit CurrentJobScope(WorkerJob* job)
        : m_previous(worker_pool_detail::currentWorkerJob)
    {
        worker_pool_detail::currentWorkerJob = job;
    }

    ~CurrentJobScope()
    {
        worker_pool_detail::currentWorkerJob = m_previous;
    }

private:
    WorkerJob* m_previous;
};
}

// WorkerJob Base Implementation
WorkerJob::WorkerJob(JobType type, const QString& identifier, QObject* parent)
    : QObject(parent), m_jobType(type), m_identifier(identifier)
{
    setAutoDelete(true);
}

void WorkerJob::run()
{
    CurrentJobScope scope(this);

    if (shouldAbort()) {
        emit jobCancelled(m_jobId, m_identifier, m_jobType);
        return;
    }

    emit jobStarted(m_jobId, m_identifier, m_jobType);

    try {
        if (!shouldAbort()) {
            executeJob();
        }

        if (shouldAbort()) {
            emit jobCancelled(m_jobId, m_identifier, m_jobType);
            return;
        }

        if (m_hasError) {
            emit jobFailed(m_jobId, m_identifier, m_jobType, m_errorMessage);
        } else {
            emit jobCompleted(m_jobId, m_identifier, m_jobType, m_result);
        }

    } catch (const std::exception& e) {
        emit jobFailed(m_jobId, m_identifier, m_jobType, QString("Exception: %1").arg(e.what()));
    } catch (...) {
        emit jobFailed(m_jobId, m_identifier, m_jobType, "Unknown error");
    }
}

void WorkerJob::setResult(const QVariant& result)
{
    m_result = result;
    m_hasError = false;
}

void WorkerJob::setError(const QString& error)
{
    m_errorMessage = error;
    m_hasError = true;
}

void WorkerJob::requestCancel()
{
    if (m_cancellable) {
        m_cancelRequested.store(true);
    }
}

bool WorkerJob::isCancellationRequested() const
{
    return shouldAbort();
}

bool WorkerJob::shouldAbort() const
{
    return m_cancelRequested.load();
}

// TerrainJob Implementation
TerrainJob::TerrainJob(const QString& cellName, const QString& tifPath)
    : WorkerJob(JobType::Terrain, cellName), m_tifPath(tifPath)
{
}

void TerrainJob::executeJob()
{
    if (shouldAbort()) {
        setError("Cancelled");
        return;
    }
    if (!QFile::exists(m_tifPath)) {
        setError("Terrain file not found");
        return;
    }
    
    auto mesh = createMeshFromGTiff(m_tifPath);
    
    if (mesh && mesh->GetNumberOfPoints() > 0) {
        // vtkSmartPointer in QVariant verpacken
        setResult(QVariant::fromValue(mesh));
    } else {
        setError("No valid terrain data");
    }
}

// BuildingsJob Implementation
BuildingsJob::BuildingsJob(const QString& cellName, const QString& gmlPath)
    : WorkerJob(JobType::Buildings, cellName), m_gmlPath(gmlPath)
{
}

void BuildingsJob::executeJob()
{
    if (shouldAbort()) {
        setError("Cancelled");
        return;
    }
    if (!QFile::exists(m_gmlPath)) {
        setError("GML file not found");
        return;
    }
    
    auto mesh = createBuildingsMeshFromGML(m_gmlPath, identifier());
    
    if (mesh && mesh->GetNumberOfPoints() > 0) {
        setResult(QVariant::fromValue(mesh));
    } else {
        setError("No valid building data");
    }
}

// VegetationJob Implementation
VegetationJob::VegetationJob(const QString& cellName, const QString& lazPath,
                             double eps, int minPoints, const QString& classification)
    : WorkerJob(JobType::Vegetation, cellName),
      m_lazPath(lazPath),
      m_eps(eps),
      m_minPoints(minPoints),
      m_classification(classification)
{
}

void VegetationJob::executeJob()
{
    if (shouldAbort()) {
        setError("Cancelled");
        return;
    }
    if (!QFile::exists(m_lazPath)) {
        setError("LAZ file not found");
        return;
    }
    
    QSettings settings = SettingsDefaults::userSettings();
    const bool useDbscan = settings.value(SettingsDefaults::Keys::VegetationDbscanEnabled,
                                          SettingsDefaults::Vegetation::dbscanEnabled()).toBool();
    const double eps = std::isnan(m_eps)
        ? settings.value(SettingsDefaults::Keys::VegetationDbscanEps,
                         SettingsDefaults::Vegetation::dbscanEps()).toDouble()
        : m_eps;
    const int minPoints = (m_minPoints >= 0)
        ? m_minPoints
        : settings.value(SettingsDefaults::Keys::VegetationDbscanMinPoints,
                          SettingsDefaults::Vegetation::dbscanMinPoints()).toInt();

    vtkSmartPointer<vtkPolyData> mesh;
    if (useDbscan) {
        mesh = createSurfaceVegetationPointsFromLAZ(m_lazPath, eps, minPoints, m_classification);
    } else {
        mesh = createVegetationPointsFromLAZ(m_lazPath, m_classification);
    }
    
    if (mesh && mesh->GetNumberOfPoints() > 0) {
        setResult(QVariant::fromValue(mesh));
    } else {
        setError("No valid vegetation data");
    }
}

// ExportJob Implementation
ExportJob::ExportJob(const QString& exportName, IExportPlugin* plugin, 
                     const QList<vtkSmartPointer<vtkPolyData>>& meshes, const QString& cellName,
                     const QVariantMap& options)
    : WorkerJob(JobType::Export, exportName), m_plugin(plugin), m_meshes(meshes), m_cellName(cellName), m_options(options)
{
}

void ExportJob::executeJob()
{
    if (!m_plugin) {
        setError("Export plugin is null");
        return;
    }
    
    if (m_meshes.isEmpty()) {
        setError("No meshes available for export");
        return;
    }
    
    if (shouldAbort()) {
        setError("Export cancelled");
        return;
    }
    
    // Export-Plugin aufrufen
    QSettings settings = SettingsDefaults::userSettings();
    const QString pluginName = m_plugin->pluginName().replace(" ", "_");

    QString outDir = m_options.value("targetDir").toString().trimmed();
    if (!outDir.isEmpty()) {
        QDir baseDir(outDir);
        if (!baseDir.exists() && !baseDir.mkpath(".")) {
            setError(QStringLiteral("Export target directory could not be created: %1").arg(outDir));
            return;
        }
        const QString absBase = baseDir.absolutePath();
        if (absBase.endsWith(pluginName)) {
            outDir = absBase;
        } else {
            outDir = baseDir.filePath(pluginName);
        }
    } else {
        const QString workingDir = settings.value(SettingsDefaults::Keys::WorkingDir,
            SettingsDefaults::defaultWorkingDir()).toString();
        outDir = QDir(workingDir).filePath(QStringLiteral("export/%1").arg(pluginName));
    }

    QDir targetDir(outDir);
    if (!targetDir.exists() && !targetDir.mkpath(".")) {
        setError(QStringLiteral("Export target directory could not be created: %1").arg(outDir));
        return;
    }

    if (shouldAbort()) {
        setError("Export cancelled");
        return;
    }

    bool success = m_plugin->exportData(m_meshes, m_cellName, m_options, outDir);
    
    if (success) {
        setResult(QString("Export successful to %1").arg(outDir));
    } else {
        setError("Export failed");
    }
}

// WorkerPool Implementation
WorkerPool::WorkerPool(QObject* parent)
    : QObject(parent), m_threadPool(new QThreadPool(this)), m_progressDialog(nullptr)
{
    // Thread-Anzahl aus Settings laden, Standard: 16
        QSettings settings = SettingsDefaults::userSettings();
        const int maxThreads = settings.value(SettingsDefaults::Keys::WorkerPoolMaxThreads,
                                              SettingsDefaults::WorkerPool::maxThreads()).toInt();
    int idealThreads = std::min(QThread::idealThreadCount(), maxThreads);
    m_threadPool->setMaxThreadCount(idealThreads);
    
    // QVariant für vtkSmartPointer registrieren
    qRegisterMetaType<vtkSmartPointer<vtkPolyData>>("vtkSmartPointer<vtkPolyData>");
    qRegisterMetaType<JobType>("JobType");
    qRegisterMetaType<WorkerPool::JobSnapshot>("WorkerPool::JobSnapshot");
}

WorkerPool::~WorkerPool()
{
    stop();
    m_threadPool->waitForDone(5000);
}

void WorkerPool::setMaxThreadCount(int maxThreads)
{
    if (maxThreads <= 0) {
        maxThreads = QThread::idealThreadCount();
    }
        m_threadPool->setMaxThreadCount(maxThreads);
    
    // In Settings speichern
    QSettings settings = SettingsDefaults::userSettings();
        settings.setValue(SettingsDefaults::Keys::WorkerPoolMaxThreads, maxThreads);
}

int WorkerPool::maxThreadCount() const
{
    return m_threadPool->maxThreadCount();
}

void WorkerPool::addTerrainJob(const QString& cellName, const QString& tifPath)
{
    if (m_stopping) return;
    
    auto* job = new TerrainJob(cellName, tifPath);
    connect(job, &WorkerJob::jobStarted, this, &WorkerPool::onJobStarted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCompleted, this, &WorkerPool::onJobCompleted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobFailed, this, &WorkerPool::onJobFailed, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCancelled, this, &WorkerPool::onJobCancelled, Qt::QueuedConnection);

    registerJob(job, JobType::Terrain, cellName);
    m_threadPool->start(job);
}

void WorkerPool::addBuildingsJob(const QString& cellName, const QString& gmlPath)
{
    if (m_stopping) return;
    
    auto* job = new BuildingsJob(cellName, gmlPath);
    connect(job, &WorkerJob::jobStarted, this, &WorkerPool::onJobStarted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCompleted, this, &WorkerPool::onJobCompleted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobFailed, this, &WorkerPool::onJobFailed, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCancelled, this, &WorkerPool::onJobCancelled, Qt::QueuedConnection);

    registerJob(job, JobType::Buildings, cellName);
    m_threadPool->start(job);
}

void WorkerPool::addVegetationJob(const QString& cellName, const QString& lazPath,
                                  double eps, int minPoints, const QString& classification)
{
    if (m_stopping) return;
    
    auto* job = new VegetationJob(cellName, lazPath, eps, minPoints, classification);
    connect(job, &WorkerJob::jobStarted, this, &WorkerPool::onJobStarted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCompleted, this, &WorkerPool::onJobCompleted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobFailed, this, &WorkerPool::onJobFailed, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCancelled, this, &WorkerPool::onJobCancelled, Qt::QueuedConnection);

    registerJob(job, JobType::Vegetation, cellName);
    m_threadPool->start(job);
}

void WorkerPool::addExportJob(const QString& exportName, IExportPlugin* plugin,
                              const QList<vtkSmartPointer<vtkPolyData>>& meshes, const QString& cellName,
                              const QVariantMap& options)
{
    if (m_stopping) return;
    
    auto* job = new ExportJob(exportName, plugin, meshes, cellName, options);
    connect(job, &WorkerJob::jobStarted, this, &WorkerPool::onJobStarted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCompleted, this, &WorkerPool::onJobCompleted, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobFailed, this, &WorkerPool::onJobFailed, Qt::QueuedConnection);
    connect(job, &WorkerJob::jobCancelled, this, &WorkerPool::onJobCancelled, Qt::QueuedConnection);

    registerJob(job, JobType::Export, exportName);
    m_threadPool->start(job);
}

void WorkerPool::addTerrainJobs(const QStringList& cellNames, const QString& gtiffFolder)
{
    for (const QString& cellName : cellNames) {
        QString tifPath = gtiffFolder + "/" + cellName + ".tif";
        addTerrainJob(cellName, tifPath);
    }
}

void WorkerPool::addBuildingsJobs(const QStringList& cellNames, const QString& gmlFolder)
{
    for (const QString& cellName : cellNames) {
        QString gmlPath = gmlFolder + "/" + cellName + ".gml";
        addBuildingsJob(cellName, gmlPath);
    }
}

void WorkerPool::addVegetationJobs(const QStringList& cellNames, const QString& lazFolder)
{
    for (const QString& cellName : cellNames) {
        QString lazPath = lazFolder + "/" + cellName + ".laz";
        addVegetationJob(cellName, lazPath);
    }
}

void WorkerPool::clearQueue()
{
    m_threadPool->clear();
    QList<quint64> jobIds;
    {
        QMutexLocker locker(&m_jobMutex);
        jobIds.reserve(static_cast<int>(m_jobs.size()));
        for (const auto& pair : m_jobs) {
            jobIds.append(pair.first);
        }
    }
    for (quint64 id : jobIds) {
        finalizeJob(id, JobStatus::Cancelled, QStringLiteral("Cancelled"));
    }

    m_pendingJobs = 0;
    m_completedJobs = 0;
    m_totalJobs = 0;
    m_terrainJobs = 0;
    m_buildingsJobs = 0;
    m_vegetationJobs = 0;
    m_exportJobs = 0;
    m_downloadJobs = 0;
    m_createAllJobs = 0;
    updateProgress();
}

bool WorkerPool::isActive() const
{
    return m_threadPool->activeThreadCount() > 0 || m_pendingJobs > 0;
}

int WorkerPool::pendingJobs() const { return m_pendingJobs; }
int WorkerPool::completedJobs() const { return m_completedJobs; }
int WorkerPool::totalJobs() const { return m_totalJobs; }

int WorkerPool::jobCount(JobType type) const
{
    switch (type) {
        case JobType::Terrain: return m_terrainJobs;
        case JobType::Buildings: return m_buildingsJobs;
        case JobType::Vegetation: return m_vegetationJobs;
        case JobType::Export: return m_exportJobs;
        case JobType::Download: return m_downloadJobs;
        case JobType::CreateAll: return m_createAllJobs;
    }
    return 0;
}

void WorkerPool::setProgressDialog(QProgressDialog* dialog)
{
    m_progressDialog = dialog;
    
    if (dialog) {
        dialog->setRange(0, m_totalJobs);
        dialog->setValue(m_completedJobs);
        dialog->setLabelText(m_progressMessage);
        
        connect(dialog, &QProgressDialog::canceled, this, &WorkerPool::stop);
    }
}

void WorkerPool::setProgressMessage(const QString& message)
{
    m_progressMessage = message;
    updateProgress();
}

void WorkerPool::stop()
{
        QSettings settings = SettingsDefaults::userSettings();
        QString workingDir = settings.value(SettingsDefaults::Keys::WorkingDir,
                                            SettingsDefaults::defaultWorkingDir()).toString();
    QMutexLocker locker(&m_mutex);
    m_waitCondition.wakeAll();
}

void WorkerPool::waitForCompletion(int timeout)
{
    if (!isActive()) return;
    
    QMutexLocker locker(&m_mutex);
    m_waitCondition.wait(&m_mutex, timeout);
}

void WorkerPool::onJobCompleted(quint64 jobId, const QString& identifier, JobType type, const QVariant& result)
{
    QString message;

    switch (type) {
        case JobType::Terrain:
            emit terrainCompleted(identifier, result.value<vtkSmartPointer<vtkPolyData>>());
            break;
        case JobType::Buildings:
            emit buildingsCompleted(identifier, result.value<vtkSmartPointer<vtkPolyData>>());
            break;
        case JobType::Vegetation:
            emit vegetationCompleted(identifier, result.value<vtkSmartPointer<vtkPolyData>>());
            break;
        case JobType::Export:
            message = result.toString();
            emit exportCompleted(identifier, message);
            break;
        case JobType::Download:
            break;
    }
    finalizeJob(jobId, JobStatus::Completed, message);
}

void WorkerPool::onJobFailed(quint64 jobId, const QString& identifier, JobType type, const QString& error)
{
    emit jobFailed(identifier, type, error);
    finalizeJob(jobId, JobStatus::Failed, error);
}

void WorkerPool::onJobCancelled(quint64 jobId, const QString&, JobType type)
{
    Q_UNUSED(type);
    finalizeJob(jobId, JobStatus::Cancelled, QStringLiteral("Cancelled"));
}

void WorkerPool::updateProgress()
{
    emit progressUpdated(m_completedJobs, m_totalJobs);
    
    if (m_progressDialog) {
        QTimer::singleShot(0, [this]() {
            if (m_progressDialog) {
                m_progressDialog->setMaximum(m_totalJobs);
                m_progressDialog->setValue(m_completedJobs);
                m_progressDialog->setLabelText(QString("%1 (%2/%3)")
                    .arg(m_progressMessage).arg(m_completedJobs).arg(m_totalJobs));
            }
        });
    }
}

void WorkerPool::checkJobTypeCompletion(JobType type)
{
    if (jobCount(type) <= 0) {
        emit jobTypeCompleted(type);
    }
}

void WorkerPool::onJobStarted(quint64 jobId, const QString&, JobType)
{
    JobSnapshot snapshot;
    bool changed = false;
    {
        QMutexLocker locker(&m_jobMutex);
        auto it = m_jobs.find(jobId);
        if (it == m_jobs.end()) {
            return;
        }
        if (it->second.snapshot.status != JobStatus::Running) {
            it->second.snapshot.status = JobStatus::Running;
            snapshot = it->second.snapshot;
            changed = true;
        }
    }
    if (changed) {
        emit jobUpdated(snapshot);
    }
}

quint64 WorkerPool::registerJob(WorkerJob* job, JobType type, const QString& identifier, bool cancellable)
{
    const quint64 jobId = m_nextJobId.fetch_add(1);
    job->setJobId(jobId);
    job->setCancellable(cancellable);

    JobInfo info;
    info.snapshot.id = jobId;
    info.snapshot.type = type;
    info.snapshot.identifier = identifier;
    info.snapshot.status = JobStatus::Pending;
    info.snapshot.cancellable = cancellable;
    info.snapshot.message = QString();
    info.job = job;
    info.external = false;

    {
        QMutexLocker locker(&m_jobMutex);
        m_jobs.emplace(jobId, info);
    }

    m_pendingJobs++;
    m_totalJobs++;
    incrementTypeCounter(type);
    emit jobAdded(info.snapshot);
    updateProgress();
    return jobId;
}

quint64 WorkerPool::addPlaceholderJob(JobType type, const QString& identifier, JobStatus status,
                                      bool cancellable, const QString& message,
                                      const std::function<void()>& cancelCallback)
{
    const quint64 jobId = m_nextJobId.fetch_add(1);

    JobInfo info;
    info.snapshot.id = jobId;
    info.snapshot.type = type;
    info.snapshot.identifier = identifier;
    info.snapshot.status = status;
    info.snapshot.cancellable = cancellable;
    info.snapshot.message = message;
    info.job = nullptr;
    info.external = true;
    info.cancelCallback = cancelCallback;

    {
        QMutexLocker locker(&m_jobMutex);
        m_jobs.emplace(jobId, info);
    }

    m_pendingJobs++;
    m_totalJobs++;
    incrementTypeCounter(type);
    emit jobAdded(info.snapshot);
    updateProgress();
    return jobId;
}

quint64 WorkerPool::addDownloadPlaceholder(const QString& identifier, bool cancellable,
                                           const QString& message,
                                           const std::function<void()>& cancelCallback)
{
    return addPlaceholderJob(JobType::Download, identifier, JobStatus::Running, cancellable,
                             message, cancelCallback);
}

void WorkerPool::resolvePlaceholder(quint64 jobId, JobStatus status, const QString& message)
{
    finalizeJob(jobId, status, message);
}

void WorkerPool::updatePlaceholderStatus(quint64 jobId, JobStatus status, const QString& message)
{
    JobSnapshot snapshot;
    bool changed = false;
    {
        QMutexLocker locker(&m_jobMutex);
        auto it = m_jobs.find(jobId);
        if (it == m_jobs.end()) {
            return;
        }
        bool statusChanged = it->second.snapshot.status != status;
        bool messageChanged = !message.isEmpty() && it->second.snapshot.message != message;
        if (statusChanged) {
            it->second.snapshot.status = status;
        }
        if (messageChanged) {
            it->second.snapshot.message = message;
        }
        if (statusChanged || messageChanged) {
            snapshot = it->second.snapshot;
            changed = true;
        }
    }

    if (changed) {
        emit jobUpdated(snapshot);
    }
}

void WorkerPool::finalizeJob(quint64 jobId, JobStatus status, const QString& message)
{
    JobInfo info;
    bool found = false;
    {
        QMutexLocker locker(&m_jobMutex);
        auto it = m_jobs.find(jobId);
        if (it == m_jobs.end()) {
            return;
        }
        it->second.snapshot.status = status;
        if (!message.isEmpty()) {
            it->second.snapshot.message = message;
        }
        info = it->second;
        m_jobs.erase(it);
        found = true;
    }

    if (!found) {
        return;
    }

    emit jobUpdated(info.snapshot);
    emit jobRemoved(info.snapshot.id);

    decrementTypeCounter(info.snapshot.type);
    m_pendingJobs--;
    m_completedJobs++;
    updateProgress();
    checkJobTypeCompletion(info.snapshot.type);
    maybeEmitAllJobsCompleted();
}

void WorkerPool::incrementTypeCounter(JobType type)
{
    switch (type) {
        case JobType::Terrain: m_terrainJobs++; break;
        case JobType::Buildings: m_buildingsJobs++; break;
        case JobType::Vegetation: m_vegetationJobs++; break;
        case JobType::Export: m_exportJobs++; break;
        case JobType::Download: m_downloadJobs++; break;
        case JobType::CreateAll: m_createAllJobs++; break;
    }
}

void WorkerPool::decrementTypeCounter(JobType type)
{
    switch (type) {
        case JobType::Terrain: m_terrainJobs--; break;
        case JobType::Buildings: m_buildingsJobs--; break;
        case JobType::Vegetation: m_vegetationJobs--; break;
        case JobType::Export: m_exportJobs--; break;
        case JobType::Download: m_downloadJobs--; break;
        case JobType::CreateAll: m_createAllJobs--; break;
    }
}

void WorkerPool::maybeEmitAllJobsCompleted()
{
    if (m_pendingJobs <= 0 && !isActive()) {
        QTimer::singleShot(100, this, [this]() {
            if (!isActive()) {
                emit allJobsCompleted();
                QMutexLocker locker(&m_mutex);
                m_waitCondition.wakeAll();
            }
        });
    }
}

QList<WorkerPool::JobSnapshot> WorkerPool::jobs() const
{
    QList<JobSnapshot> list;
    QMutexLocker locker(&m_jobMutex);
    list.reserve(static_cast<int>(m_jobs.size()));
    for (const auto& pair : m_jobs) {
        list.append(pair.second.snapshot);
    }
    return list;
}

void WorkerPool::updateJobMessage(quint64 jobId, const QString& message)
{
    JobSnapshot snapshot;
    bool changed = false;
    {
        QMutexLocker locker(&m_jobMutex);
        auto it = m_jobs.find(jobId);
        if (it == m_jobs.end()) {
            return;
        }
        if (it->second.snapshot.message != message) {
            it->second.snapshot.message = message;
            snapshot = it->second.snapshot;
            changed = true;
        }
    }
    if (changed) {
        emit jobUpdated(snapshot);
    }
}

bool WorkerPool::cancelJob(quint64 jobId)
{
    JobInfo info;
    {
        QMutexLocker locker(&m_jobMutex);
        auto it = m_jobs.find(jobId);
        if (it == m_jobs.end()) {
            return false;
        }
        if (!it->second.snapshot.cancellable) {
            return false;
        }
        info = it->second;
    }

    if (info.external) {
        finalizeJob(jobId, JobStatus::Cancelled, QStringLiteral("Cancelled"));
        if (info.cancelCallback) {
            info.cancelCallback();
        }
        return true;
    }

    if (info.job) {
        info.job->requestCancel();
#if QT_VERSION >= QT_VERSION_CHECK(5, 4, 0)
        if (m_threadPool->tryTake(info.job)) {
            finalizeJob(jobId, JobStatus::Cancelled, QStringLiteral("Cancelled"));
        }
#endif
        return true;
    }
    return false;
}
