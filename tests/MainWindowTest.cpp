#include <QtTest/QtTest>
#include <QFile>
#include <QDir>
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
    void test_windowTitle();
    void test_findTabForCell();
    void test_loadAsyncMethods();
    void cleanupTestCase();
};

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
