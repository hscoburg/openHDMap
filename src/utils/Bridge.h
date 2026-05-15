#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QSet>
#include <QFile>
#include <QDir>
#include <QDebug>
#include <QMainWindow>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QMap>
#include <QPointer>

class Bridge : public QObject {
    Q_OBJECT
public:
    explicit Bridge(QObject* parent = nullptr);

    void setWorkingDir(const QString& dir);

signals:
    void fileSaved(const QString& file);
    void allDownloadsFinished();
    void progressChanged(int value, int max); // <--- HIER!

public slots:
    void downloadRequested(int x0, int y0, int x1, int y1);
    void cancelDownloads();

private:
    QString workingDir;
    int pendingDownloads = 0;
    int totalDownloadsCount = 0; // <--- hinzufügen
    QNetworkAccessManager manager;
    QSet<QString> tifSet, lazSet, gmlSet;
    QList<QPointer<QNetworkReply>> activeReplies;

    void downloadFile(const QString& url, const QString& outPath);
    void emitProgress(); 
};