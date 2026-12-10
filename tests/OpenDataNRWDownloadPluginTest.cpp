#include <QtTest/QtTest>
#include "plugins/DownloadPlugin/OpenDataNRWDownloadPlugin.h"
#include "plugins/DownloadPlugin/OpenDataNRWTiles.h"

class OpenDataNRWDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_parseDgmIndex();
    void test_urls();
    void test_vegetationClassification();
};

void OpenDataNRWDownloadPluginTest::test_parseDgmIndex() {
    // Ausschnitt im Aufbau von https://www.opengeodata.nrw.de/produkte/geobasis/hm/dgm1_tiff/dgm1_tiff/index.json
    const QByteArray index = R"({"metafiles": [], "datasets": [{"name": "dgm1_tiff_kacheln", "files": [
        {"name": "dgm1_32_356_5645_1_nw_2022.tif", "size": "2026978"},
        {"name": "dgm1_32_280_5652_1_nw_2024.tif", "size": "2393341"},
        {"name": "dgm1_tiff_paketierung.json", "size": "10"}
    ]}]})";
    const auto files = OpenDataNRW::parseDgmIndex(index);
    QCOMPARE(files.size(), 2);
    QCOMPARE(files.value("356_5645"), QString("dgm1_32_356_5645_1_nw_2022.tif"));
    QCOMPARE(files.value("280_5652"), QString("dgm1_32_280_5652_1_nw_2024.tif"));
    QVERIFY(OpenDataNRW::parseDgmIndex("kein json").isEmpty());
}

void OpenDataNRWDownloadPluginTest::test_urls() {
    QCOMPARE(OpenDataNRW::lazUrl("356_5645"),
             QString("https://www.opengeodata.nrw.de/produkte/geobasis/hm/3dm_l_las/3dm_l_las/3dm_32_356_5645_1_nw.laz"));
    QCOMPARE(OpenDataNRW::lod2Url("356_5645"),
             QString("https://www.opengeodata.nrw.de/produkte/geobasis/3dg/lod2_gml/lod2_gml/LoD2_32_356_5645_1_NW.gml"));
}

void OpenDataNRWDownloadPluginTest::test_vegetationClassification() {
    OpenDataNRWDownloadPlugin plugin;
    QCOMPARE(plugin.pluginName(), QString("OpenDataNRWDownloader"));
    QCOMPARE(plugin.vegetationClassification(), QString("1,20"));
}

QTEST_MAIN(OpenDataNRWDownloadPluginTest)
#include "OpenDataNRWDownloadPluginTest.moc"
