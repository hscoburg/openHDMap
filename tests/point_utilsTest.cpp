#include "core/point_utils.h"
#include <QtTest/QtTest>
#include <Eigen/Dense>

class PointUtilsTest : public QObject {
    Q_OBJECT
private slots:
    void test_extractPointsFromPosList();
    void test_filterPointsByDistance();
    void test_subsamplePoints();
    void test_fitPlanePCA();
    void test_projectToPlane();
};

void PointUtilsTest::test_extractPointsFromPosList() {
    QString posList = "1 2 3 4 5 6";
    auto points = extractPointsFromPosList(posList);
    QCOMPARE(points.size(), size_t(2));
    QCOMPARE(points[0].x(), 1.0);
    QCOMPARE(points[0].y(), 2.0);
    QCOMPARE(points[0].z(), 3.0);
    QCOMPARE(points[1].x(), 4.0);
    QCOMPARE(points[1].y(), 5.0);
    QCOMPARE(points[1].z(), 6.0);
}

void PointUtilsTest::test_filterPointsByDistance() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {0,0,0.5}, {0,0,2} };
    auto filtered = filterPointsByDistance(points, 1.0);
    QCOMPARE(filtered.size(), size_t(2));
    QVERIFY((filtered[0] - filtered[1]).norm() >= 1.0);
}

void PointUtilsTest::test_subsamplePoints() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {0,0,0.5}, {0,0,2} };
    auto sampled = subsamplePoints(points, 1.0);
    QCOMPARE(sampled.size(), size_t(2));
    QVERIFY((sampled[0] - sampled[1]).norm() >= 1.0);
}

void PointUtilsTest::test_fitPlanePCA() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {1,0,0}, {0,1,0} };
    Eigen::Vector3d normal, mean;
    fitPlanePCA(points, normal, mean);
    QVERIFY(qAbs(normal.z()) > 0.9); // Ebene XY
    QVERIFY(qAbs(mean.x() - 1.0/3) < 0.1);
}

void PointUtilsTest::test_projectToPlane() {
    std::vector<Eigen::Vector3d> points = { {0,0,1}, {1,0,1}, {0,1,1} };
    Eigen::Vector3d normal(0,0,1), mean(0,0,1);
    auto projected = projectToPlane(points, normal, mean);
    QCOMPARE(projected.size(), size_t(3));
    for (const auto& p : projected) {
        QVERIFY(qAbs(p.z() - 1.0) < 1e-6);
    }
}

QTEST_MAIN(PointUtilsTest)
#include "point_utilsTest.moc"
