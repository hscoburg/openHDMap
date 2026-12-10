#include <QtTest/QtTest>
#include "plugins/DownloadPlugin/OpenDataSTTiles.h"

class OpenDataSTDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_dgmUrl();
    void test_archiveKey();
    void test_parseTileIndex();
    void test_downloadLinkFromPrepare();
    void test_extractTiff();
};

void OpenDataSTDownloadPluginTest::test_dgmUrl() {
    const QString url = OpenDataST::dgmUrl("681_5779");
    QVERIFY(url.startsWith(OpenDataST::kWcsUrl + "?"));
    QVERIFY(url.contains("COVERAGEID=Coverage1"));
    QVERIFY(url.contains("SUBSET=x(681000,682000)"));
    QVERIFY(url.contains("SUBSET=y(5779000,5780000)"));
    QVERIFY(OpenDataST::dgmUrl("kaputt").isEmpty());
}

void OpenDataSTDownloadPluginTest::test_archiveKey() {
    QCOMPARE(OpenDataST::archiveKey("680_5778"), QString("680_5778"));
    QCOMPARE(OpenDataST::archiveKey("681_5779"), QString("680_5778"));
    QCOMPARE(OpenDataST::archiveKey("681_5778"), QString("680_5778"));
    QCOMPARE(OpenDataST::lod2FileName("680_5778"), QString("LoD2_32_680_5778_2_ST.gml"));
}

void OpenDataSTDownloadPluginTest::test_parseTileIndex() {
    // Ausschnitt aus der Downloadseite: das GeoJSON steht als Text in einfachen Anführungszeichen.
    const QByteArray html = R"(<script>map_selector = new gc.mod.MapDownloadSelector(
        'mapdownloader_content',
        '{"type": "FeatureCollection","features": [
            {"type": "Feature","geometry": {"type":"Polygon","coordinates":[]},"properties": {"id": "692559","label": "326805778"}},
            {"type": "Feature","geometry": {"type":"Polygon","coordinates":[]},"properties": {"id": "689732","label": "327245648"}},
            {"type": "Feature","geometry": {"type":"Polygon","coordinates":[]},"properties": {"id": "1","label": "x"}}
        ]}',
        'EPSG:4647');</script>)";
    const auto ids = OpenDataST::parseTileIndex(html);
    QCOMPARE(ids.size(), 2);
    QCOMPARE(ids.value("680_5778"), QString("692559"));
    QCOMPARE(ids.value("724_5648"), QString("689732"));
    QVERIFY(OpenDataST::parseTileIndex("<html></html>").isEmpty());
    QCOMPARE(OpenDataST::prepareUrl("692559"), OpenDataST::kLod2PrepareUrl + "?items=692559&format=zip");
}

void OpenDataSTDownloadPluginTest::test_downloadLinkFromPrepare() {
    const QUrl ok = OpenDataST::downloadLinkFromPrepare(
        "https://www.lvermgeo.sachsen-anhalt.de/de/mod/4,1965,501/ajax/1/download/?file=mapdownloader-55f4.zip\n");
    QVERIFY(ok.isValid());
    QCOMPARE(ok.query(), QString("file=mapdownloader-55f4.zip"));
    QVERIFY(!OpenDataST::downloadLinkFromPrepare("https://example.org/download/x.zip").isValid());
    QVERIFY(!OpenDataST::downloadLinkFromPrepare("http://www.lvermgeo.sachsen-anhalt.de/de/download/x.zip").isValid());
    QVERIFY(!OpenDataST::downloadLinkFromPrepare("<html>Fehler</html>").isValid());
}

void OpenDataSTDownloadPluginTest::test_extractTiff() {
    // Aufbau der WCS-Antwort: GML-Beschreibung, dann das TIFF; die Grenzzeichenfolge darf auch im TIFF vorkommen.
    const QByteArray tiff = QByteArray("II*\0", 4) + QByteArray("abc\n--wcs\nxyz") + QByteArray(8, '\0');
    const QByteArray response = QByteArray("--wcs\nContent-Type: text/xml\nContent-ID: GML-Part\n\n<gml/>\n")
                                + "--wcs\nContent-Type: image/tiff\nContent-Description: coverage data\n"
                                  "Content-Transfer-Encoding: binary\nContent-ID: 1.tif\nContent-Disposition: inline\n\n"
                                + tiff + "\n--wcs--\n";
    QCOMPARE(OpenDataST::extractTiff(response), tiff);
    QCOMPARE(OpenDataST::extractTiff(tiff), tiff);
    QVERIFY(OpenDataST::extractTiff("<?xml version=\"1.0\"?><ows:ExceptionReport/>").isEmpty());
}

QTEST_MAIN(OpenDataSTDownloadPluginTest)
#include "OpenDataSTDownloadPluginTest.moc"
