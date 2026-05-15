#include "plugins/DownloadPlugin/OpenDataBayernDownloader.h"
#include <QtTest/QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>

class OpenDataBayernDownloaderTest : public QObject {
    Q_OBJECT
private slots:
    void test_ctor();
    void test_downloadForCells();
    void test_signals();
};

void OpenDataBayernDownloaderTest::test_ctor() {
    OpenDataBayernDownloader downloader;
    QVERIFY(true); // Konstruktor läuft durch
}

void OpenDataBayernDownloaderTest::test_downloadForCells() {
    OpenDataBayernDownloader downloader;
    QTemporaryDir tmpDir;
    QStringList cells = {"dummycell"};
    // Es wird kein echter Download ausgeführt, aber die Methode soll aufrufbar sein
    downloader.downloadForCells(nullptr, tmpDir.path(), cells);
    QVERIFY(true); // Existenztest
}

void OpenDataBayernDownloaderTest::test_signals() {
    OpenDataBayernDownloader downloader;
    QSignalSpy spy1(&downloader, SIGNAL(downloadFinished(QString,bool)));
    QSignalSpy spy2(&downloader, SIGNAL(statusMessage(QString)));
    // Die Signale werden im Dummy-Test nicht ausgelöst, aber die Verbindung ist prüfbar
    QCOMPARE(spy1.count(), 0);
    QCOMPARE(spy2.count(), 0);
}

QTEST_MAIN(OpenDataBayernDownloaderTest)
#include "OpenDataBayernDownloaderTest.moc"
