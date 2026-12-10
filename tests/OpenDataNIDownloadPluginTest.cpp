#include <QtTest/QtTest>
#include "plugins/DownloadPlugin/OpenDataNITiles.h"

class OpenDataNIDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_urls();
    void test_latestDgmHref();
};

void OpenDataNIDownloadPluginTest::test_urls() {
    QCOMPARE(OpenDataNI::lod2Url("551_5785"),
             QString("https://lod2.s3.eu-de.cloud-object-storage.appdomain.cloud/LoD2_32_551_5785_1_ni.gml"));
    QCOMPARE(OpenDataNI::dgmSearchUrl("537_5928", 2015, 2016),
             QString("https://dgm.stac.lgln.niedersachsen.de/search?collections=dgm1&limit=100"
                     "&ids=dgm1_32_537_5928_1_ni_2015,dgm1_32_537_5928_1_ni_2016"));
}

void OpenDataNIDownloadPluginTest::test_latestDgmHref() {
    // Aufbau einer Antwort von https://dgm.stac.lgln.niedersachsen.de/search mit zwei Ständen einer Kachel.
    const QByteArray response = R"({"type": "FeatureCollection", "features": [
        {"id": "dgm1_32_537_5928_1_ni_2015", "properties": {"datetime": "2015-04-20T00:00:00Z"},
         "assets": {"dgm1-tif": {"href": "https://dgm1.example/L1504/Vollkacheln/dgm1_32_537_5928_1_ni_2015.tif"}}},
        {"id": "dgm1_32_537_5928_1_ni_2025", "properties": {"datetime": "2025-02-17T00:00:00Z"},
         "assets": {"dgm1-tif": {"href": "https://dgm1.example/L2502/Vollkacheln/dgm1_32_537_5928_1_ni_2025.tif"}}}
    ]})";
    QCOMPARE(OpenDataNI::latestDgmHref(response),
             QString("https://dgm1.example/L2502/Vollkacheln/dgm1_32_537_5928_1_ni_2025.tif"));
    QCOMPARE(OpenDataNI::latestDgmHref(R"({"type": "FeatureCollection", "features": []})"), QString());
}

QTEST_MAIN(OpenDataNIDownloadPluginTest)
#include "OpenDataNIDownloadPluginTest.moc"
