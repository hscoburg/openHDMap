#include <QtTest/QtTest>
#include <QFile>
#include <QDir>
#include <QResource>
#include <QDebug>
#include <cstdio>
#include <cstdlib>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include "../src/gui/MainWindow.h"
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class MainWindowTest : public QObject {
    Q_OBJECT
private slots:
    void test_resourceDiagnostics();
    void test_resourceExists();
    void test_windowTitle();
    void test_findTabForCell();
    void test_loadAsyncMethods();
    void cleanupTestCase();
};

void MainWindowTest::test_resourceDiagnostics() {
    qDebug() << "[Resource-Diagnose] Verfügbare Ressourcen unter /icons:";
    QDir dirIcons(":/icons");
    QStringList listIcons = dirIcons.entryList();
    for (const QString& entry : listIcons) {
        qDebug() << "  -" << entry;
    }
    qDebug() << "[Resource-Diagnose] Verfügbare Ressourcen im Root:";
    QDir dirRoot(":/");
    QStringList listRoot = dirRoot.entryList();
    for (const QString& entry : listRoot) {
        qDebug() << "  -" << entry;
    }
    QFile f1(":/icons/loading.gif");
    QFile f2(":/loading.gif");
    qDebug() << "[Resource-Diagnose] Existiert :/icons/loading.gif?" << f1.exists();
    qDebug() << "[Resource-Diagnose] Existiert :/loading.gif?" << f2.exists();
    if (!f1.exists()) {
        qDebug() << "[Resource-Diagnose] QResource (:/icons/loading.gif) exists?" << QResource(":/icons/loading.gif").isValid();
    }
    if (!f2.exists()) {
        qDebug() << "[Resource-Diagnose] QResource (:/loading.gif) exists?" << QResource(":/loading.gif").isValid();
    }
}

void MainWindowTest::test_resourceExists() {
    QFile f(":/icons/loading.gif");
    QVERIFY2(f.exists(), "Resource :/icons/loading.gif existiert nicht!");
}

void MainWindowTest::test_windowTitle() {
    MainWindow w;
    QVERIFY(!w.windowTitle().isEmpty());
}

void MainWindowTest::test_findTabForCell() {
    MainWindow w;
    int idx = w.findTabForCell("dummyCell");
    QVERIFY(idx == -1 || idx >= 0); // Existenztest
}

void MainWindowTest::test_loadAsyncMethods() {
    MainWindow w;
    w.loadTerrainAsync("dummy.tif", [](vtkSmartPointer<vtkPolyData> mesh){});
    w.loadBuildingsAsync("dummy.gml", "cell", [](vtkSmartPointer<vtkPolyData> mesh){});
    w.loadVegetationAsync("dummy.laz", 1.0, 10, [](vtkSmartPointer<vtkPolyData> mesh){});
    w.loadAllLayersAsync("dummy.tif", "dummy.gml", "cell", "dummy.laz", 1.0, 10);
    QVERIFY(true);
}

void MainWindowTest::cleanupTestCase() {
    OGRCleanupAll();
    GDALDestroyDriverManager();
}

int main(int argc, char** argv) {
    Q_INIT_RESOURCE(resources);
    QApplication app(argc, argv);
    MainWindowTest tc;
    const int result = QTest::qExec(&tc, argc, argv);
    std::fflush(nullptr);
    std::_Exit(result);
}

#include "MainWindowTest.moc"
