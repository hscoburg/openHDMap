#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <functional>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include "core/parse_functions.h" // Nur diese Zeile reicht!
#include "plugins/DownloadPlugin/DownloadPluginManager.h"
#include "core/ExportPluginHandler.h"
#include <memory>
#include <QLabel>
#include <QPointer>
#include <QHash>
#include <QList>
#include <QSet>

class QAction;

class QTabWidget;
class QWebEngineView;
class MeshWindow; // Forward declaration
class WorkerPool;
class Bridge;
class JobMonitorWidget;
enum class JobType;
enum class JobStatus;
class IDownloadPlugin;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    int findTabForCell(const QString& cellName);

    void loadTerrainAsync(const QString& tiffPath, std::function<void(vtkSmartPointer<vtkPolyData>)> callback);
    void loadBuildingsAsync(const QString& gmlPath, const QString& cellName, std::function<void(vtkSmartPointer<vtkPolyData>)> callback);
    void loadVegetationAsync(const QString& lazPath, double eps, int minPoints, std::function<void(vtkSmartPointer<vtkPolyData>)> callback);
    void loadAllLayersAsync(const QString& tiffPath, const QString& gmlPath, const QString& cellName, const QString& lazPath, double eps, int minPoints);

    void addMeshToTab(const QString& cell, vtkSmartPointer<vtkPolyData> mesh,
                      std::function<void(MeshWindow*, vtkSmartPointer<vtkPolyData>, const QString&)> addFunc);

    void setupWorkerPoolConnections();
    MeshWindow* ensureMeshWindow(const QString& cell);

private:
    QString workingDir;
    QTabWidget* tabWidget;
    QPointer<QWebEngineView> mapView;
    DownloadPluginManager* downloadPluginManager;
    ExportPluginHandler* exportPluginHandler;
    QPointer<Bridge> bridge;
    QPointer<QLabel> exportStatusLabel;
    QPointer<JobMonitorWidget> jobMonitorWidget;
    WorkerPool* workerPool;
    int activeExportJobs = 0;
    QHash<quint64, JobType> jobTypeById;
    struct DownloadJobInfo {
        quint64 jobId = 0;
        bool cancelRequested = false;
    };
    QHash<IDownloadPlugin*, DownloadJobInfo> activeDownloadJobs;
    struct CreateAllRequest {
        quint64 jobId = 0;
        QString label;
        QStringList cells;
        int stageIndex = 0;
        bool cancellationRequested = false;
        bool hadError = false;
        bool finished = false;
        QSet<QString> pendingCells;
        JobType currentStageType;
        QHash<QString, quint64> cellJobIds;
        QHash<QString, JobStatus> cellStatuses;
    };
    QHash<quint64, std::shared_ptr<CreateAllRequest>> createAllRequests;
    QAction* createTerrainAction = nullptr;
    QAction* createBuildingsAction = nullptr;
    QAction* createVegetationAction = nullptr;
    void requestTargetCells(const std::function<void(const QStringList&)>& callback);
    void finishCreateAllSequence(quint64 jobId, JobStatus status, const QString& message);
    void enqueueCreateAllSequence(const QStringList& cells);
    void startCreateAllRequest(const std::shared_ptr<CreateAllRequest>& request);
    void runCreateAllStage(const std::shared_ptr<CreateAllRequest>& request);
    void runCreateAllTerrain(const std::shared_ptr<CreateAllRequest>& request);
    void runCreateAllBuildings(const std::shared_ptr<CreateAllRequest>& request);
    void runCreateAllVegetation(const std::shared_ptr<CreateAllRequest>& request);
    void updateCreateAllPlaceholder(quint64 jobId, JobStatus status, const QString& message);
    void cancelCreateAllJob(quint64 jobId);
    QString createAllLabelForCells(const QStringList& cells) const;
    quint64 createCreateAllPlaceholder(const std::shared_ptr<CreateAllRequest>& request);
    void handleChildJobCancellation(JobType type, const QString& identifier);
    void resetRequestStageTracking(const std::shared_ptr<CreateAllRequest>& request, JobType stageType);
    void openSettingsDialog();
    void ensureCreateAllCellJobs(const std::shared_ptr<CreateAllRequest>& request);
    void updateCellPlaceholder(const std::shared_ptr<CreateAllRequest>& request, const QString& cell,
        JobStatus status, const QString& message);
    void finalizeCreateAllCells(const std::shared_ptr<CreateAllRequest>& request, JobStatus finalStatus);
    QString createAllStageLabel(JobType stage) const;

signals:
    void terrainLoadFinished();
    void buildingsLoadFinished();
    void vegetationLoadFinished();
};

#endif // MAINWINDOW_H