#include "core/mesh_utils.h"
#include <QtTest/QtTest>
#include <Eigen/Dense>

class MeshUtilsTest : public QObject {
    Q_OBJECT
private slots:
    void test_meshFromSurface();
    void test_meshFromSurface_slopedRoofContour();
    void test_meshFromSurface_flattensRoofToPcaPlane();
    void test_meshFromSurface_removesNearDuplicateRoofVertex();
    void test_meshFromSurface_verticalWallContour();
    void test_findSurfacePoints();
};

void MeshUtilsTest::test_meshFromSurface() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {1,0,0}, {0,1,0} };
    auto mesh = meshFromSurface(points);
    QVERIFY(mesh != nullptr);
}

void MeshUtilsTest::test_meshFromSurface_slopedRoofContour() {
    std::vector<Eigen::Vector3d> points = {
        {698607.747, 5344820.3,   494.09},
        {698608.829, 5344814.669, 494.09},
        {698609.038, 5344814.718, 494.177},
        {698611.937, 5344815.372, 495.388},
        {698610.861, 5344820.971, 495.388},
        {698609.81,  5344820.766, 494.951},
        {698607.735, 5344820.362, 494.09},
        {698607.747, 5344820.3,   494.09},
    };

    auto mesh = meshFromSurface(points);
    QVERIFY(mesh != nullptr);
    QCOMPARE(mesh->GetNumberOfCells(), vtkIdType(5));
}

void MeshUtilsTest::test_meshFromSurface_flattensRoofToPcaPlane() {
    std::vector<Eigen::Vector3d> points = {
        {0.0, 0.0, 2.0},
        {4.0, 0.0, 2.1},
        {4.0, 3.0, 2.3},
        {0.0, 3.0, 2.2},
        {0.0, 0.0, 2.0},
    };

    auto mesh = meshFromSurface(points, {.flattenToPlane = true});
    QVERIFY(mesh != nullptr);

    double bounds[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    mesh->GetBounds(bounds);
    QVERIFY(bounds[5] - bounds[4] < 0.35);
}

void MeshUtilsTest::test_meshFromSurface_removesNearDuplicateRoofVertex() {
    std::vector<Eigen::Vector3d> points = {
        {0.0, 0.0, 5.0},
        {4.0, 0.0, 5.0},
        {4.01, 0.01, 5.0},
        {4.0, 3.0, 5.0},
        {0.0, 3.0, 5.0},
        {0.0, 0.0, 5.0},
    };

    auto mesh = meshFromSurface(points, {.flattenToPlane = true});
    QVERIFY(mesh != nullptr);
    QCOMPARE(mesh->GetNumberOfCells(), vtkIdType(2));
}

void MeshUtilsTest::test_meshFromSurface_verticalWallContour() {
    std::vector<Eigen::Vector3d> points = {
        {698607.747, 5344820.3,   488.31},
        {698608.829, 5344814.669, 488.31},
        {698608.829, 5344814.669, 494.09},
        {698607.747, 5344820.3,   494.09},
        {698607.735, 5344820.362, 494.09},
        {698607.735, 5344820.362, 488.31},
        {698607.747, 5344820.3,   488.31},
    };

    auto mesh = meshFromSurface(points);
    QVERIFY(mesh != nullptr);
    QCOMPARE(mesh->GetNumberOfCells(), vtkIdType(2));
}

void MeshUtilsTest::test_findSurfacePoints() {
    std::vector<Eigen::Vector3d> cluster = { {0,0,0}, {1,0,0}, {0,1,0}, {0,0,1} };
    auto surface = findSurfacePoints(cluster);
    QVERIFY(surface != nullptr);
}

QTEST_MAIN(MeshUtilsTest)
#include "mesh_utilsTest.moc"
