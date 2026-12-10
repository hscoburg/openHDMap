#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <QApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <cstdio>
#include <cstdlib>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include "core/parse_functions.h"
#include "core/layer_type.h"
#include <QtTest/QtTest>

class ParseFunctionsTest : public QObject {
    Q_OBJECT
private slots:
    void test_findGMLFileForCell();
    void test_createMeshFromGTiff();
    void test_createMeshFromGTiff_usesPixelCenters_data();
    void test_createMeshFromGTiff_usesPixelCenters();
    void test_createMeshFromGTiff_skipsNoData();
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

void ParseFunctionsTest::test_createMeshFromGTiff_usesPixelCenters_data() {
    QTest::addColumn<double>("pixelSize");
    QTest::addColumn<QString>("areaOrPoint");
    QTest::newRow("1 m, PixelIsArea") << 1.0 << "Area";
    QTest::newRow("0.5 m, PixelIsArea") << 0.5 << "Area";
    QTest::newRow("1 m, PixelIsPoint") << 1.0 << "Point";
}

void ParseFunctionsTest::test_createMeshFromGTiff_usesPixelCenters() {
    QFETCH(double, pixelSize);
    QFETCH(QString, areaOrPoint);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("raster.tif");

    // Raster mit 3 x 2 Pixeln, obere linke Pixelecke bei (1000, 5000).
    GDALAllRegister();
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
    QVERIFY(driver);
    GDALDataset* dataset = driver->Create(path.toUtf8().constData(), 3, 2, 1, GDT_Float32, nullptr);
    QVERIFY(dataset);
    dataset->SetMetadataItem(GDALMD_AREA_OR_POINT, areaOrPoint.toUtf8().constData());
    double geoTransform[6] = {1000.0, pixelSize, 0.0, 5000.0, 0.0, -pixelSize};
    QCOMPARE(dataset->SetGeoTransform(geoTransform), CE_None);
    float heights[6] = {10.f, 11.f, 12.f, 13.f, 14.f, 15.f};
    QCOMPARE(dataset->GetRasterBand(1)->RasterIO(GF_Write, 0, 0, 3, 2, heights, 3, 2, GDT_Float32, 0, 0), CE_None);
    GDALClose(dataset);

    auto mesh = createMeshFromGTiff(path);
    QVERIFY(mesh);
    QCOMPARE(mesh->GetNumberOfPoints(), vtkIdType(6));
    QCOMPARE(layerType(mesh), LayerType::Terrain);

    double first[3];
    mesh->GetPoint(0, first);
    QCOMPARE(first[0], 1000.0 + 0.5 * pixelSize);
    QCOMPARE(first[1], 5000.0 - 0.5 * pixelSize);
    QCOMPARE(first[2], 10.0);

    double last[3];
    mesh->GetPoint(5, last);
    QCOMPARE(last[0], 1000.0 + 2.5 * pixelSize);
    QCOMPARE(last[1], 5000.0 - 1.5 * pixelSize);
    QCOMPARE(last[2], 15.0);
}

void ParseFunctionsTest::test_createMeshFromGTiff_skipsNoData() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("nodata.tif");

    // 3 x 2 Pixel, das mittlere obere Pixel ist NoData (z. B. außerhalb der Landesfläche).
    GDALAllRegister();
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
    QVERIFY(driver);
    GDALDataset* dataset = driver->Create(path.toUtf8().constData(), 3, 2, 1, GDT_Float32, nullptr);
    QVERIFY(dataset);
    double geoTransform[6] = {1000.0, 1.0, 0.0, 5000.0, 0.0, -1.0};
    QCOMPARE(dataset->SetGeoTransform(geoTransform), CE_None);
    QCOMPARE(dataset->GetRasterBand(1)->SetNoDataValue(0.0), CE_None);
    float heights[6] = {10.f, 0.f, 12.f, 13.f, 14.f, 15.f};
    QCOMPARE(dataset->GetRasterBand(1)->RasterIO(GF_Write, 0, 0, 3, 2, heights, 3, 2, GDT_Float32, 0, 0), CE_None);
    GDALClose(dataset);

    auto mesh = createMeshFromGTiff(path);
    QVERIFY(mesh);
    QCOMPARE(mesh->GetNumberOfPoints(), vtkIdType(5));
    QCOMPARE(mesh->GetPoints()->GetDataType(), VTK_DOUBLE); // UTM-Koordinaten brauchen double
    // Von den vier Dreiecken des Rasters berühren drei das NoData-Pixel.
    QCOMPARE(mesh->GetNumberOfPolys(), vtkIdType(1));
    for (vtkIdType i = 0; i < mesh->GetNumberOfPoints(); ++i) {
        double p[3];
        mesh->GetPoint(i, p);
        QVERIFY(p[2] != 0.0);
    }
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
