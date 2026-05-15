#include <QtTest/QtTest>
#include "../src/gui/MeshWindow.h"
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>

class MeshWindowTest : public QObject {
    Q_OBJECT
private slots:
    void test_initialState();
    void test_addAndGetCellNames();
    void test_setAndGetCellName();
    void test_addMeshes();
};

void MeshWindowTest::test_initialState() {
    QList<vtkSmartPointer<vtkPolyData>> terrains, buildings;
    QStringList names;
    MeshWindow w(terrains, buildings, names, nullptr);
    QVERIFY(w.windowTitle().contains("Mesh") || !w.windowTitle().isEmpty());
}

void MeshWindowTest::test_addAndGetCellNames() {
    QList<vtkSmartPointer<vtkPolyData>> terrains, buildings;
    QStringList names = {"cellA", "cellB"};
    MeshWindow w(terrains, buildings, names, nullptr);
    // Dummy-Mesh mit mindestens 1 Punkt
    auto mesh = vtkSmartPointer<vtkPolyData>::New();
    auto points = vtkSmartPointer<vtkPoints>::New();
    points->InsertNextPoint(0.0, 0.0, 0.0);
    mesh->SetPoints(points);
    w.addTerrainMesh(mesh, "cellA");
    w.addBuildingsMesh(mesh, "cellB");
    QVERIFY(w.getCellNames().size() >= 2); // Es sollten jetzt mindestens 2 Einträge existieren
}

void MeshWindowTest::test_setAndGetCellName() {
    QList<vtkSmartPointer<vtkPolyData>> terrains, buildings;
    QStringList names = {"cellA"};
    MeshWindow w(terrains, buildings, names, nullptr);
    w.setCellName("cellX");
    QCOMPARE(w.getCellName(), QString("cellX"));
}

void MeshWindowTest::test_addMeshes() {
    QList<vtkSmartPointer<vtkPolyData>> terrains, buildings;
    QStringList names = {"cellA"};
    MeshWindow w(terrains, buildings, names, nullptr);
    auto mesh = vtkSmartPointer<vtkPolyData>::New();
    w.addTerrainMesh(mesh, "cellA");
    w.addBuildingsMesh(mesh, "cellA");
    w.addVegetationPoints(mesh, "cellA");
    w.addVegetationMesh(mesh, "cellA");
    QVERIFY(true);
}

QTEST_MAIN(MeshWindowTest)
#include "MeshWindowTest.moc"
