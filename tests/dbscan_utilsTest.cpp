#include "core/dbscan_utils.h"
#include <QtTest/QtTest>
#include <Eigen/Dense>

class DBSCANUtilsTest : public QObject {
    Q_OBJECT
private slots:
    void test_chunkPointCloud();
    void test_runDBSCANWithMlpack();
    void test_splitPointCloudIntoChunks();
    void test_splitCluster();
    void test_splitClusterBySpatialGrid();
    void test_splitLargeCluster();
};

void DBSCANUtilsTest::test_chunkPointCloud() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {10,0,0}, {0,10,0}, {10,10,0} };
    auto chunks = chunkPointCloud(points, 5.0);
    QVERIFY(chunks.size() > 0);
}

void DBSCANUtilsTest::test_runDBSCANWithMlpack() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {0,0,0.1}, {10,10,10} };
    auto labels = runDBSCANWithMlpack(points, 0.5, 1);
    QCOMPARE(labels.size(), points.size());
    QVERIFY(labels[0] == labels[1]);
}

void DBSCANUtilsTest::test_splitPointCloudIntoChunks() {
    std::vector<Eigen::Vector3d> points = { {0,0,0}, {5,0,0}, {0,5,0}, {5,5,0} };
    auto chunks = splitPointCloudIntoChunks(points, 5.0);
    QVERIFY(chunks.size() > 0);
}

void DBSCANUtilsTest::test_splitCluster() {
    std::vector<Eigen::Vector3d> cluster = { {0,0,0}, {10,0,0}, {0,10,0}, {10,10,0} };
    auto blocks = splitCluster(cluster, 5.0);
    QVERIFY(blocks.size() > 0);
}

void DBSCANUtilsTest::test_splitClusterBySpatialGrid() {
    std::vector<Eigen::Vector3d> cluster = { {0,0,0}, {10,0,0}, {0,10,0}, {10,10,0} };
    auto grid = splitClusterBySpatialGrid(cluster, 5.0);
    QVERIFY(grid.size() > 0);
}

void DBSCANUtilsTest::test_splitLargeCluster() {
    std::vector<Eigen::Vector3d> cluster = { {0,0,0}, {1,0,0}, {2,0,0}, {3,0,0} };
    auto split = splitLargeCluster(cluster, 2);
    QVERIFY(split.size() > 1);
}

QTEST_MAIN(DBSCANUtilsTest)
#include "dbscan_utilsTest.moc"
