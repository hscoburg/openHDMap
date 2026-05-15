#pragma once

#include <QWidget>
#include <QHash>
#include "core/WorkerPool.h"

class QTreeWidget;
class QTreeWidgetItem;
class QToolButton;

class JobMonitorWidget : public QWidget {
    Q_OBJECT

public:
    explicit JobMonitorWidget(QWidget* parent = nullptr);
    void setWorkerPool(WorkerPool* pool);

private slots:
    void handleJobAdded(const WorkerPool::JobSnapshot& snapshot);
    void handleJobUpdated(const WorkerPool::JobSnapshot& snapshot);
    void handleJobRemoved(quint64 jobId);
    void handleCancelClicked();

private:
    enum Columns {
        TypeColumn = 0,
        IdentifierColumn,
        StatusColumn,
        MessageColumn,
        ActionColumn,
        ColumnCount
    };

    WorkerPool* m_workerPool = nullptr;
    QTreeWidget* m_tree = nullptr;
    QHash<quint64, QTreeWidgetItem*> m_itemsByJobId;
    QHash<QToolButton*, quint64> m_jobIdByButton;

    QString typeToString(JobType type) const;
    QString statusToString(JobStatus status) const;
    void updateRow(QTreeWidgetItem* item, const WorkerPool::JobSnapshot& snapshot);
};
