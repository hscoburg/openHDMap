#include "JobMonitorWidget.h"

#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QToolButton>
#include <QStyle>
#include <QAbstractItemView>
#include <QColor>
#include <QFont>
#include <QList>
#include <QObject>
#include <QVariant>

namespace {
QString jobTypeLabel(JobType type)
{
    switch (type) {
    case JobType::Terrain: return QObject::tr("Terrain");
    case JobType::Buildings: return QObject::tr("Buildings");
    case JobType::Vegetation: return QObject::tr("Vegetation");
    case JobType::Export: return QObject::tr("Export");
    case JobType::Download: return QObject::tr("Download");
    case JobType::CreateAll: return QObject::tr("Create all");
    }
    return QObject::tr("Unknown");
}

QString jobStatusLabel(JobStatus status)
{
    switch (status) {
    case JobStatus::Pending: return QObject::tr("Pending");
    case JobStatus::Running: return QObject::tr("Running");
    case JobStatus::Completed: return QObject::tr("Completed");
    case JobStatus::Failed: return QObject::tr("Failed");
    case JobStatus::Cancelled: return QObject::tr("Cancelled");
    }
    return QObject::tr("Unknown");
}

QColor statusColor(JobStatus status)
{
    switch (status) {
    case JobStatus::Pending: return QColor("#6c757d");
    case JobStatus::Running: return QColor("#0d6efd");
    case JobStatus::Completed: return QColor("#198754");
    case JobStatus::Failed: return QColor("#dc3545");
    case JobStatus::Cancelled: return QColor("#fd7e14");
    }
    return QColor(Qt::black);
}
}

JobMonitorWidget::JobMonitorWidget(QWidget* parent)
    : QWidget(parent)
    , m_tree(new QTreeWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_tree);

    m_tree->setColumnCount(ColumnCount);
    QStringList headers;
    headers << tr("Type") << tr("Job") << tr("Status") << tr("Info") << tr("");
    m_tree->setHeaderLabels(headers);
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->setSelectionMode(QAbstractItemView::NoSelection);
    m_tree->setFocusPolicy(Qt::NoFocus);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(TypeColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(StatusColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(ActionColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(IdentifierColumn, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(MessageColumn, QHeaderView::Stretch);
}

void JobMonitorWidget::setWorkerPool(WorkerPool* pool)
{
    if (m_workerPool == pool) {
        return;
    }

    if (m_workerPool) {
        disconnect(m_workerPool, nullptr, this, nullptr);
    }

    m_workerPool = pool;
    m_itemsByJobId.clear();
    m_jobIdByButton.clear();
    m_tree->clear();

    if (!m_workerPool) {
        return;
    }

    connect(m_workerPool, &WorkerPool::jobAdded, this, &JobMonitorWidget::handleJobAdded, Qt::QueuedConnection);
    connect(m_workerPool, &WorkerPool::jobUpdated, this, &JobMonitorWidget::handleJobUpdated, Qt::QueuedConnection);
    connect(m_workerPool, &WorkerPool::jobRemoved, this, &JobMonitorWidget::handleJobRemoved, Qt::QueuedConnection);

    const QList<WorkerPool::JobSnapshot> existingJobs = m_workerPool->jobs();
    for (const auto& snapshot : existingJobs) {
        handleJobAdded(snapshot);
    }
}

void JobMonitorWidget::handleJobAdded(const WorkerPool::JobSnapshot& snapshot)
{
    if (m_itemsByJobId.contains(snapshot.id)) {
        handleJobUpdated(snapshot);
        return;
    }

    auto* item = new QTreeWidgetItem(m_tree);
    item->setData(TypeColumn, Qt::UserRole, static_cast<int>(snapshot.type));
    item->setData(TypeColumn, Qt::UserRole + 1, static_cast<int>(snapshot.status));

    auto* cancelButton = new QToolButton(m_tree);
    cancelButton->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
    cancelButton->setAutoRaise(true);
    cancelButton->setToolTip(tr("Cancel job"));
    cancelButton->setProperty("jobId", QVariant::fromValue(snapshot.id));
    cancelButton->setEnabled(snapshot.cancellable);

    connect(cancelButton, &QToolButton::clicked, this, &JobMonitorWidget::handleCancelClicked);
    m_tree->setItemWidget(item, ActionColumn, cancelButton);

    m_itemsByJobId.insert(snapshot.id, item);
    m_jobIdByButton.insert(cancelButton, snapshot.id);

    updateRow(item, snapshot);
}

void JobMonitorWidget::handleJobUpdated(const WorkerPool::JobSnapshot& snapshot)
{
    auto* item = m_itemsByJobId.value(snapshot.id, nullptr);
    if (!item) {
        handleJobAdded(snapshot);
        return;
    }
    updateRow(item, snapshot);
}

void JobMonitorWidget::handleJobRemoved(quint64 jobId)
{
    auto* item = m_itemsByJobId.take(jobId);
    if (!item) {
        return;
    }
    if (auto* widget = m_tree->itemWidget(item, ActionColumn)) {
        if (auto* button = qobject_cast<QToolButton*>(widget)) {
            m_jobIdByButton.remove(button);
            button->deleteLater();
        }
    }
    delete item;
}

void JobMonitorWidget::handleCancelClicked()
{
    auto* button = qobject_cast<QToolButton*>(sender());
    if (!button) {
        return;
    }
    const quint64 jobId = m_jobIdByButton.value(button, 0);
    if (!jobId || !m_workerPool) {
        return;
    }
    if (!m_workerPool->cancelJob(jobId)) {
        button->setEnabled(false);
    }
}

QString JobMonitorWidget::typeToString(JobType type) const
{
    return jobTypeLabel(type);
}

QString JobMonitorWidget::statusToString(JobStatus status) const
{
    return jobStatusLabel(status);
}

void JobMonitorWidget::updateRow(QTreeWidgetItem* item, const WorkerPool::JobSnapshot& snapshot)
{
    if (!item) {
        return;
    }
    item->setText(TypeColumn, typeToString(snapshot.type));
    item->setText(IdentifierColumn, snapshot.identifier);
    item->setText(StatusColumn, statusToString(snapshot.status));
    item->setText(MessageColumn, snapshot.message);

    item->setData(TypeColumn, Qt::UserRole, static_cast<int>(snapshot.type));
    item->setData(StatusColumn, Qt::UserRole, static_cast<int>(snapshot.status));

    const QColor color = statusColor(snapshot.status);
    item->setForeground(StatusColumn, color);
    QFont font = item->font(StatusColumn);
    font.setBold(true);
    item->setFont(StatusColumn, font);

    if (auto* widget = m_tree->itemWidget(item, ActionColumn)) {
        if (auto* button = qobject_cast<QToolButton*>(widget)) {
            const bool allowCancel = snapshot.cancellable &&
                (snapshot.status == JobStatus::Running || snapshot.status == JobStatus::Pending);
            button->setEnabled(allowCancel);
        }
    }
}