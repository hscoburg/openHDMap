#pragma once

#include <QObject>
#include <QThreadPool>
#include <QRunnable>
#include <QMutex>
#include <QWaitCondition>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <functional>
#include <atomic>
#include <memory>
#include <limits>
#include <unordered_map>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class QProgressDialog;
class IExportPlugin;
class WorkerJob;

namespace worker_pool_detail {
inline thread_local WorkerJob* currentWorkerJob = nullptr;
}

// Job-Typen
enum class JobType {
    Terrain,
    Buildings,
    Vegetation,
    Export,
    Download,
    CreateAll
};

enum class JobStatus {
    Pending,
    Running,
    Completed,
    Failed,
    Cancelled
};

// Basis-Job-Klasse
class WorkerJob : public QObject, public QRunnable
{
    Q_OBJECT

public:
    WorkerJob(JobType type, const QString& identifier, QObject* parent = nullptr);
    virtual ~WorkerJob() = default;
    void run() override final;

    JobType jobType() const { return m_jobType; }
    QString identifier() const { return m_identifier; }
    quint64 jobId() const { return m_jobId; }
    bool isCancellable() const { return m_cancellable; }
    void setJobId(quint64 id) { m_jobId = id; }
    void setCancellable(bool cancellable) { m_cancellable = cancellable; }
    void requestCancel();
    bool isCancellationRequested() const;
    static bool isCancellationRequestedForCurrentThread()
    {
        if (!worker_pool_detail::currentWorkerJob) {
            return false;
        }
        return worker_pool_detail::currentWorkerJob->m_cancelRequested.load();
    }

signals:
    void jobStarted(quint64 jobId, const QString& identifier, JobType type);
    void jobCompleted(quint64 jobId, const QString& identifier, JobType type, const QVariant& result);
    void jobFailed(quint64 jobId, const QString& identifier, JobType type, const QString& error);
    void jobCancelled(quint64 jobId, const QString& identifier, JobType type);

protected:
    virtual void executeJob() = 0;
    void setResult(const QVariant& result);
    void setError(const QString& error);
    bool shouldAbort() const;

private:
    JobType m_jobType;
    QString m_identifier;
    QVariant m_result;
    QString m_errorMessage;
    bool m_hasError = false;
    std::atomic<bool> m_cancelRequested{false};
    bool m_cancellable = true;
    quint64 m_jobId = 0;
};

// Terrain-Job
class TerrainJob : public WorkerJob
{
public:
    TerrainJob(const QString& cellName, const QString& tifPath);

protected:
    void executeJob() override;

private:
    QString m_tifPath;
};

// Buildings-Job
class BuildingsJob : public WorkerJob
{
public:
    BuildingsJob(const QString& cellName, const QString& gmlPath);

protected:
    void executeJob() override;

private:
    QString m_gmlPath;
};

// Vegetation-Job
class VegetationJob : public WorkerJob
{
public:
    VegetationJob(const QString& cellName, const QString& lazPath,
                  double eps = std::numeric_limits<double>::quiet_NaN(),
                  int minPoints = -1,
                  const QString& classification = QString());

protected:
    void executeJob() override;

private:
    QString m_lazPath;
    double m_eps;
    int m_minPoints;
    QString m_classification;
};

// Export-Job
class ExportJob : public WorkerJob
{
public:
    ExportJob(const QString& exportName, IExportPlugin* plugin, 
              const QList<vtkSmartPointer<vtkPolyData>>& meshes, const QString& cellName,
              const QVariantMap& options);

protected:
    void executeJob() override;

private:
    IExportPlugin* m_plugin;
    QList<vtkSmartPointer<vtkPolyData>> m_meshes;
    QString m_cellName;
    QVariantMap m_options;
};

// Generischer Worker Pool
class WorkerPool : public QObject
{
    Q_OBJECT

public:
    struct JobSnapshot {
        quint64 id = 0;
        JobType type = JobType::Terrain;
        QString identifier;
        JobStatus status = JobStatus::Pending;
        bool cancellable = true;
        QString message;
    };

    explicit WorkerPool(QObject* parent = nullptr);
    ~WorkerPool();

    // Konfiguration
    void setMaxThreadCount(int maxThreads = -1); // -1 = ideal thread count
    int maxThreadCount() const;
    
    // Job-Management
    void addTerrainJob(const QString& cellName, const QString& tifPath);
    void addBuildingsJob(const QString& cellName, const QString& gmlPath);
    void addVegetationJob(const QString& cellName, const QString& lazPath,
                          double eps = std::numeric_limits<double>::quiet_NaN(),
                          int minPoints = -1,
                          const QString& classification = QString());
    void addExportJob(const QString& exportName, IExportPlugin* plugin,
                      const QList<vtkSmartPointer<vtkPolyData>>& meshes, const QString& cellName,
                      const QVariantMap& options = {});
    quint64 addPlaceholderJob(JobType type, const QString& identifier, JobStatus status,
                              bool cancellable, const QString& message,
                              const std::function<void()>& cancelCallback);
    quint64 addDownloadPlaceholder(const QString& identifier, bool cancellable,
                                   const QString& message,
                                   const std::function<void()>& cancelCallback);
    void resolvePlaceholder(quint64 jobId, JobStatus status, const QString& message = {});
    void updatePlaceholderStatus(quint64 jobId, JobStatus status, const QString& message = {});
    
    void addTerrainJobs(const QStringList& cellNames, const QString& gtiffFolder);
    void addBuildingsJobs(const QStringList& cellNames, const QString& gmlFolder);
    void addVegetationJobs(const QStringList& cellNames, const QString& lazFolder);
    
    void clearQueue();
    
    // Status
    bool isActive() const;
    int pendingJobs() const;
    int completedJobs() const;
    int totalJobs() const;
    int jobCount(JobType type) const;
    QList<JobSnapshot> jobs() const;
    
    // Progress Dialog Integration
    void setProgressDialog(QProgressDialog* dialog);
    void setProgressMessage(const QString& message);
    
    // Stoppen
    void stop();
    void waitForCompletion(int timeout = 30000);
    bool cancelJob(quint64 jobId);
    void updateJobMessage(quint64 jobId, const QString& message);

signals:
    void terrainCompleted(const QString& cellName, vtkSmartPointer<vtkPolyData> mesh);
    void buildingsCompleted(const QString& cellName, vtkSmartPointer<vtkPolyData> mesh);
    void vegetationCompleted(const QString& cellName, vtkSmartPointer<vtkPolyData> mesh);
    void exportCompleted(const QString& exportName, const QString& result);
    
    void jobFailed(const QString& identifier, JobType type, const QString& error);
    void allJobsCompleted();
    void jobTypeCompleted(JobType type); // Alle Jobs eines Typs fertig
    void progressUpdated(int completed, int total);
    void jobAdded(const WorkerPool::JobSnapshot& snapshot);
    void jobUpdated(const WorkerPool::JobSnapshot& snapshot);
    void jobRemoved(quint64 jobId);

private slots:
    void onJobStarted(quint64 jobId, const QString& identifier, JobType type);
    void onJobCompleted(quint64 jobId, const QString& identifier, JobType type, const QVariant& result);
    void onJobFailed(quint64 jobId, const QString& identifier, JobType type, const QString& error);
    void onJobCancelled(quint64 jobId, const QString& identifier, JobType type);

private:
    struct JobInfo {
        JobSnapshot snapshot;
        WorkerJob* job = nullptr;
        bool external = false;
        std::function<void()> cancelCallback;
    };

    QThreadPool* m_threadPool;
    QProgressDialog* m_progressDialog;
    
    std::atomic<int> m_pendingJobs{0};
    std::atomic<int> m_completedJobs{0};
    std::atomic<int> m_totalJobs{0};
    std::atomic<bool> m_stopping{false};
    
    // Job-Zähler pro Typ
    std::atomic<int> m_terrainJobs{0};
    std::atomic<int> m_buildingsJobs{0};
    std::atomic<int> m_vegetationJobs{0};
    std::atomic<int> m_exportJobs{0};
    std::atomic<int> m_downloadJobs{0};
    std::atomic<int> m_createAllJobs{0};
    
    QMutex m_mutex;
    QWaitCondition m_waitCondition;
    QString m_progressMessage = "Verarbeite Jobs...";
    mutable QMutex m_jobMutex;
    std::unordered_map<quint64, JobInfo> m_jobs;
    std::atomic<quint64> m_nextJobId{1};
    
    void updateProgress();
    void checkJobTypeCompletion(JobType type);
    quint64 registerJob(WorkerJob* job, JobType type, const QString& identifier, bool cancellable = true);
    void finalizeJob(quint64 jobId, JobStatus status, const QString& message = QString());
    void incrementTypeCounter(JobType type);
    void decrementTypeCounter(JobType type);
    void maybeEmitAllJobsCompleted();
};

Q_DECLARE_METATYPE(WorkerPool::JobSnapshot)