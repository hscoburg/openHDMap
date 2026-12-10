#include "TileFileDownloader.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QFileInfo>
#include <QDir>
#include <QDebug>

TileFileDownloader::TileFileDownloader(QNetworkAccessManager* manager, QObject* parent)
    : QObject(parent), m_manager(manager)
{
}

void TileFileDownloader::start(const QList<Job>& jobs)
{
    m_jobs = jobs;
    m_next = 0;
    m_done = 0;
    m_running = 0;
    m_cancelled = false;
    m_hadError = false;
    if (m_jobs.isEmpty()) {
        emit finished(true);
        return;
    }
    for (int i = 0; i < kParallel; ++i) {
        startNext();
    }
}

void TileFileDownloader::setSslConfiguration(const QSslConfiguration& config)
{
    m_sslConfig = config;
    m_hasSslConfig = true;
}

void TileFileDownloader::cancel()
{
    m_cancelled = true;
    const auto replies = m_files.keys();
    for (QNetworkReply* reply : replies) {
        reply->abort();
    }
}

void TileFileDownloader::startNext()
{
    while (m_next < m_jobs.size()) {
        const Job job = m_jobs.at(m_next++);
        if (m_cancelled) {
            finishJob(false);
            continue;
        }
        if (QFileInfo::exists(job.localPath)) {
            qDebug() << "[TileFileDownloader]" << job.type << "existiert bereits:" << job.localPath;
            finishJob(true);
            continue;
        }
        QDir().mkpath(QFileInfo(job.localPath).absolutePath());
        auto* file = new QSaveFile(job.localPath, this);
        if (!file->open(QIODevice::WriteOnly)) {
            qWarning() << "[TileFileDownloader] Kann Datei nicht schreiben:" << job.localPath;
            delete file;
            m_hadError = true;
            finishJob(false);
            continue;
        }

        emit statusMessage(QStringLiteral("Loading %1 (%2)").arg(job.type, job.cellName));
        QNetworkRequest request{QUrl(job.url)};
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        if (m_hasSslConfig) {
            request.setSslConfiguration(m_sslConfig);
        }
        QNetworkReply* reply = m_manager->get(request);
        m_files.insert(reply, file);
        ++m_running;

        connect(reply, &QNetworkReply::readyRead, this, [reply, file]() {
            file->write(reply->readAll());
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, file, job]() {
            m_files.remove(reply);
            --m_running;
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            bool ok = false;
            if (!m_cancelled && reply->error() == QNetworkReply::NoError) {
                file->write(reply->readAll());
                ok = file->commit();
                if (!ok) {
                    qWarning() << "[TileFileDownloader] Schreiben fehlgeschlagen:" << job.localPath;
                }
            } else {
                file->cancelWriting();
                if (job.optional && status == 404) {
                    qDebug() << "[TileFileDownloader] Optionale Datei nicht vorhanden:" << job.url;
                    ok = true;
                } else if (!m_cancelled) {
                    qWarning() << "[TileFileDownloader] Fehler" << job.type << job.url << ":" << reply->errorString();
                }
            }
            if (!ok && !m_cancelled) {
                m_hadError = true;
            }
            file->deleteLater();
            reply->deleteLater();
            finishJob(ok);
            startNext();
        });
        return;
    }
}

void TileFileDownloader::finishJob(bool)
{
    ++m_done;
    emit statusMessage(QStringLiteral("Downloads %1/%2 completed").arg(m_done).arg(m_jobs.size()));
    if (m_done == m_jobs.size()) {
        emit finished(!m_cancelled && !m_hadError);
    }
}
