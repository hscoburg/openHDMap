#pragma once
#include <QObject>
#include <QString>
#include <QWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QMutex>
#include <QVector>
#include <atomic>
#include "IDownloadPlugin.h"

class OpenDataBayernDownloader : public QObject
{
    Q_OBJECT
public:
    explicit OpenDataBayernDownloader(QObject* parent = nullptr);

    void downloadForCells(QWidget* parent, const QString& workingDir, const QStringList& cellNames);
    void cancel();

signals:
    void downloadFinished(const QString& cellName, bool success);
    void allDownloadsFinished(const QStringList& cellNames, bool success);
    void statusMessage(const QString& message);

private:
    QNetworkAccessManager* manager;
    QVector<QNetworkReply*> activeReplies;
    QStringList currentCells;
    std::atomic<int> pendingJobs{0};
    std::atomic<bool> cancelled{false};
    std::atomic<bool> hadError{false};
    QMutex stateMutex;
    void markJobFinished();
};