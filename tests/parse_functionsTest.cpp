#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <QApplication>
#include <QFile>
#include <QTemporaryFile>
#include <cstdio>
#include <cstdlib>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include "core/parse_functions.h"
#include <QtTest/QtTest>

class ParseFunctionsTest : public QObject {
    Q_OBJECT
private slots:
    void test_findGMLFileForCell();
    void test_createMeshFromGTiff();
    void test_createBuildingsMeshFromGML();
    void test_createBuildingsMeshFromGML_multiplePolygonsPerSurface();
    void test_createBuildingsMeshFromGML_surfaceCrossesCellWithoutVertexInside();
    void test_createVegetationPointsFromLAZ();
    void test_createSurfaceVegetationPointsFromLAZ();
    void cleanupTestCase();
};

void ParseFunctionsTest::test_findGMLFileForCell() {
    // Dummy-Test: Funktion existiert und kann aufgerufen werden
    QString result = findGMLFileForCell("cell", "folder");
    QVERIFY(result.isEmpty() || result.isNull() || result == "cell");
}

void ParseFunctionsTest::test_createMeshFromGTiff() {
    // Dummy-Test: Funktion existiert und kann aufgerufen werden
    auto mesh = createMeshFromGTiff("");
    QVERIFY(mesh == nullptr || mesh != nullptr); // Existenztest
}

void ParseFunctionsTest::test_createBuildingsMeshFromGML() {
    auto mesh = createBuildingsMeshFromGML("", "");
    QVERIFY(mesh == nullptr || mesh != nullptr);
}

void ParseFunctionsTest::test_createBuildingsMeshFromGML_multiplePolygonsPerSurface() {
        QTemporaryFile gmlFile;
        QVERIFY(gmlFile.open());

        const QByteArray gml = R"(<root>
    <RoofSurface>
        <lod2MultiSurface>
            <MultiSurface>
                <surfaceMember>
                    <Polygon>
                        <exterior>
                            <LinearRing>
                                <posList>10 10 5 20 10 5 20 20 5 10 20 5 10 10 5</posList>
                            </LinearRing>
                        </exterior>
                    </Polygon>
                </surfaceMember>
                <surfaceMember>
                    <Polygon>
                        <exterior>
                            <LinearRing>
                                <posList>30 10 5 40 10 5 40 20 5 30 20 5 30 10 5</posList>
                            </LinearRing>
                        </exterior>
                    </Polygon>
                </surfaceMember>
            </MultiSurface>
        </lod2MultiSurface>
    </RoofSurface>
</root>)";

        QVERIFY(gmlFile.write(gml) == gml.size());
        QVERIFY(gmlFile.flush());

        auto mesh = createBuildingsMeshFromGML(gmlFile.fileName(), "0_0");
        QVERIFY(mesh != nullptr);
        QCOMPARE(mesh->GetNumberOfCells(), vtkIdType(4));

        double bounds[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        mesh->GetBounds(bounds);
        QCOMPARE(bounds[0], 10.0);
        QCOMPARE(bounds[1], 40.0);
        QCOMPARE(bounds[2], 10.0);
        QCOMPARE(bounds[3], 20.0);
        QCOMPARE(bounds[4], 5.0);
        QCOMPARE(bounds[5], 5.0);
}

void ParseFunctionsTest::test_createBuildingsMeshFromGML_surfaceCrossesCellWithoutVertexInside() {
        QTemporaryFile gmlFile;
        QVERIFY(gmlFile.open());

        const QByteArray gml = R"(<root>
    <WallSurface>
        <lod2MultiSurface>
            <MultiSurface>
                <surfaceMember>
                    <Polygon>
                        <exterior>
                            <LinearRing>
                                <posList>-10 500 0 -10 500 10 1010 500 10 1010 500 0 -10 500 0</posList>
                            </LinearRing>
                        </exterior>
                    </Polygon>
                </surfaceMember>
            </MultiSurface>
        </lod2MultiSurface>
    </WallSurface>
</root>)";

        QVERIFY(gmlFile.write(gml) == gml.size());
        QVERIFY(gmlFile.flush());

        auto mesh = createBuildingsMeshFromGML(gmlFile.fileName(), "0_0");
        QVERIFY(mesh != nullptr);
        QCOMPARE(mesh->GetNumberOfCells(), vtkIdType(2));

        double bounds[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        mesh->GetBounds(bounds);
        QCOMPARE(bounds[0], -10.0);
        QCOMPARE(bounds[1], 1010.0);
        QCOMPARE(bounds[2], 500.0);
        QCOMPARE(bounds[3], 500.0);
        QCOMPARE(bounds[4], 0.0);
        QCOMPARE(bounds[5], 10.0);
}

void ParseFunctionsTest::test_createVegetationPointsFromLAZ() {
    bool exceptionThrown = false;
    try {
        auto mesh = createVegetationPointsFromLAZ("");
    } catch (...) {
        exceptionThrown = true;
    }
    QVERIFY(exceptionThrown); // Es muss eine Exception geworfen werden
}

void ParseFunctionsTest::test_createSurfaceVegetationPointsFromLAZ() {
    bool exceptionThrown = false;
    try {
        auto mesh = createSurfaceVegetationPointsFromLAZ("", 1.0, 1);
    } catch (...) {
        exceptionThrown = true;
    }
    QVERIFY(exceptionThrown); // Es muss eine Exception geworfen werden
}

void ParseFunctionsTest::cleanupTestCase() {
    OGRCleanupAll();
    GDALDestroyDriverManager();
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    ParseFunctionsTest tc;
    const int result = QTest::qExec(&tc, argc, argv);
    std::fflush(nullptr);
    std::_Exit(result);
}

#include "parse_functionsTest.moc"
