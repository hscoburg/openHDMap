#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <cpl_vsi.h>
#include <gdal_priv.h>
#include "plugins/DownloadPlugin/OpenDataBWArchive.h"
#include "plugins/DownloadPlugin/OpenDataBWTiles.h"

namespace {

bool writeToArchive(const QString& zipPath, const QString& entry, const QByteArray& content)
{
    const QByteArray path = ("/vsizip/" + zipPath + "/" + entry).toUtf8();
    VSILFILE* f = VSIFOpenL(path.constData(), "wb");
    if (!f) {
        return false;
    }
    const bool ok = VSIFWriteL(content.constData(), 1, static_cast<size_t>(content.size()), f) == static_cast<size_t>(content.size());
    VSIFCloseL(f);
    return ok;
}

}

class OpenDataBWDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_archiveKey();
    void test_entryNames();
    void test_extractArchive();
};

void OpenDataBWDownloadPluginTest::test_archiveKey() {
    // 2-km-Kacheln: ungerades x, gerades y (z. B. dgm1_32_513_5406_2_bw.zip mit 513/514 x 5406/5407).
    QCOMPARE(OpenDataBW::archiveKey("513_5406"), QString("513_5406"));
    QCOMPARE(OpenDataBW::archiveKey("514_5406"), QString("513_5406"));
    QCOMPARE(OpenDataBW::archiveKey("513_5407"), QString("513_5406"));
    QCOMPARE(OpenDataBW::archiveKey("514_5407"), QString("513_5406"));
    QCOMPARE(OpenDataBW::archiveKey("515_5408"), QString("515_5408"));
    QCOMPARE(OpenDataBW::dgmArchiveUrl("513_5406"),
             QString("https://opengeodata.lgl-bw.de/data/dgm/dgm1_32_513_5406_2_bw.zip"));
    QCOMPARE(OpenDataBW::lod2ArchiveUrl("513_5406"),
             QString("https://opengeodata.lgl-bw.de/data/lod2/LoD2_32_513_5406_2_bw.zip"));
}

void OpenDataBWDownloadPluginTest::test_entryNames() {
    QCOMPARE(OpenDataBW::cellFromDgmEntry("dgm1_32_514_5407_1_bw_2023.xyz"), QString("514_5407"));
    QCOMPARE(OpenDataBW::cellFromDgmEntry("dgm1_32_514_5407_1_bw_2023.csv"), QString());
    QCOMPARE(OpenDataBW::cellFromLod2Entry("LoD2_32_513_5406_1_BW.gml"), QString("513_5406"));
    QCOMPARE(OpenDataBW::cellFromLod2Entry("Meta-3D-Gebäudemodell-LoD2.txt"), QString());
}

void OpenDataBWDownloadPluginTest::test_extractArchive() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString zip = dir.filePath("dgm1_32_513_5406_2_bw.zip");

    // XYZ wie im LGL-Archiv: Pixelmitten, Zeilen von Nord nach Süd. 3 x 2 Pixel ab Ecke (513000, 5407000).
    const QByteArray xyz =
        "513000.50 5406999.50 281.00\n513001.50 5406999.50 282.00\n513002.50 5406999.50 283.00\n"
        "513000.50 5406998.50 284.00\n513001.50 5406998.50 285.00\n513002.50 5406998.50 286.00\n";
    QVERIFY(writeToArchive(zip, "dgm1_32_513_5406_2_bw/dgm1_32_513_5406_1_bw_2023.xyz", xyz));
    QVERIFY(writeToArchive(zip, "dgm1_32_513_5406_2_bw/LoD2_32_513_5406_1_BW.gml", "<CityModel/>"));
    QVERIFY(writeToArchive(zip, "dgm1_32_513_5406_2_bw/Meta-ATKIS_DGM1_ALS2.txt", "meta"));

    QStringList errors;
    QStringList cells = extractBWArchive(zip, dir.filePath("raw"), &errors);
    QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    QCOMPARE(cells, QStringList{"513_5406"});

    const QString tif = dir.filePath("raw/gtiff/513_5406.tif");
    GDALDataset* ds = static_cast<GDALDataset*>(GDALOpen(tif.toUtf8().constData(), GA_ReadOnly));
    QVERIFY(ds);
    double gt[6];
    QCOMPARE(ds->GetGeoTransform(gt), CE_None);
    // Geotransform bezieht sich auf die Pixelecke: Mitte des ersten Pixels 513000,5 -> Ecke 513000.
    QCOMPARE(gt[0], 513000.0);
    QCOMPARE(gt[3], 5407000.0);
    QCOMPARE(gt[1], 1.0);
    QCOMPARE(gt[5], -1.0);
    QCOMPARE(ds->GetRasterXSize(), 3);
    QCOMPARE(ds->GetRasterYSize(), 2);
    float value = 0.f;
    QCOMPARE(ds->GetRasterBand(1)->RasterIO(GF_Read, 2, 1, 1, 1, &value, 1, 1, GDT_Float32, 0, 0), CE_None);
    QCOMPARE(value, 286.f);
    const OGRSpatialReference* srs = ds->GetSpatialRef();
    QVERIFY(srs);
    QCOMPARE(QString(srs->GetAuthorityCode(nullptr)), QString("25832"));
    GDALClose(ds);

    QFile gml(dir.filePath("raw/glm/513_5406.gml"));
    QVERIFY(gml.open(QIODevice::ReadOnly));
    QCOMPARE(gml.readAll(), QByteArray("<CityModel/>"));

    // Ein zweiter Lauf überschreibt nichts und meldet die Zelle weiter als vorhanden.
    cells = extractBWArchive(zip, dir.filePath("raw"), &errors);
    QVERIFY(errors.isEmpty());
    QCOMPARE(cells, QStringList{"513_5406"});
}

QTEST_MAIN(OpenDataBWDownloadPluginTest)
#include "OpenDataBWDownloadPluginTest.moc"
