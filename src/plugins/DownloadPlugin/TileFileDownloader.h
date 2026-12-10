#pragma once
#include <QObject>
#include <QString>
#include <QList>
#include <QPointer>
#include <QSaveFile>
#include <QHash>
#include <QSslConfiguration>

class QNetworkAccessManager;
class QNetworkReply;

// Lädt eine Liste von Kachel-Dateien herunter. Vorhandene Dateien werden übersprungen,
// jede Datei wird erst nach vollständigem Empfang an ihren Zielort geschrieben.
class TileFileDownloader : public QObject
{
    Q_OBJECT
public:
    struct Job {
        QString url;
        QString localPath;
        QString type;       // z. B. "GeoTIFF", "LAZ", "GML"
        QString cellName;
        bool optional = false; // HTTP 404 gilt nicht als Fehler (z. B. Kachel ohne Gebäude)
    };

    explicit TileFileDownloader(QNetworkAccessManager* manager, QObject* parent = nullptr);

    void start(const QList<Job>& jobs);
    void cancel();
    // Für Server, die eine eigene TLS-Konfiguration brauchen (z. B. zusätzliche Zwischenzertifikate).
    void setSslConfiguration(const QSslConfiguration& config);

signals:
    void statusMessage(const QString& message);
    void finished(bool success);

private:
    void startNext();
    void finishJob(bool ok);

    QNetworkAccessManager* m_manager;
    QList<Job> m_jobs;
    int m_next = 0;
    int m_done = 0;
    int m_running = 0;
    bool m_cancelled = false;
    bool m_hadError = false;
    QHash<QNetworkReply*, QSaveFile*> m_files;
    QSslConfiguration m_sslConfig;
    bool m_hasSslConfig = false;
    static constexpr int kParallel = 4;
};
