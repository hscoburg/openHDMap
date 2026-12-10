#include <QtTest/QtTest>
#include "plugins/DownloadPlugin/OpenDataSHTiles.h"

class OpenDataSHDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_parseIndex();
    void test_intermediateCertificate();
};

void OpenDataSHDownloadPluginTest::test_parseIndex() {
    // Aufbau der GeoJSON-Indizes des SH-Massendownloads (DGM1 nutzt "link_data", LoD2 "data_link").
    const QByteArray dgm = R"({"type": "FeatureCollection", "features": [
        {"type": "Feature", "properties": {"kachel": "324246002", "datum": "2005-03-09",
         "link_data": "https://geodaten.schleswig-holstein.de/gaialight-sh/_apps/dladownload/massen.php?file=dgm1_32_424_6002_1_sh_2005.xyz&id=2&live=2005&km=32420_6000"}},
        {"type": "Feature", "properties": {"kachel": "x", "link_data": "https://example/massen.php?file=readme.txt"}}
    ]})";
    const auto dgmLinks = OpenDataSH::parseIndex(dgm);
    QCOMPARE(dgmLinks.size(), 1);
    QVERIFY(dgmLinks.value("424_6002").contains("file=dgm1_32_424_6002_1_sh_2005.xyz"));

    const QByteArray lod2 = R"({"type": "FeatureCollection", "features": [
        {"type": "Feature", "properties": {"id": "324266004", "datum": "2023-06-30",
         "data_link": "https://geodaten.schleswig-holstein.de/gaialight-sh/_apps/dladownload/massen.php?file=LoD2_32_426_6004_1_SH.xml&id=4&live=2024&km=32420_6000"}}
    ]})";
    const auto lod2Links = OpenDataSH::parseIndex(lod2);
    QCOMPARE(lod2Links.size(), 1);
    QVERIFY(lod2Links.value("426_6004").contains("file=LoD2_32_426_6004_1_SH.xml"));
}

void OpenDataSHDownloadPluginTest::test_intermediateCertificate() {
    const auto certs = QSslCertificate::fromData(OpenDataSH::kIntermediatePem, QSsl::Pem);
    QCOMPARE(certs.size(), 1);
    QCOMPARE(certs.first().subjectInfo(QSslCertificate::CommonName).value(0), QString("D-TRUST BR CA 1-20-1 2020"));
    QCOMPARE(certs.first().digest(QCryptographicHash::Sha256).toHex(':').toUpper(),
             QByteArray("19:9A:B2:AA:AF:FF:40:40:1E:0A:3B:7B:87:EE:99:64:65:9E:FF:A9:4A:1F:EC:BE:91:8A:E1:36:E4:B4:E0:A8"));
    const QList<QSslCertificate> cas = OpenDataSH::sslConfiguration().caCertificates();
    QVERIFY(cas.contains(certs.first()));
    // Die Systemwurzeln müssen erhalten bleiben, sonst endet die Kette nirgends.
    QVERIFY(cas.size() > 1);
    QVERIFY(cas.size() == QSslConfiguration::systemCaCertificates().size() + 1);
}

QTEST_MAIN(OpenDataSHDownloadPluginTest)
#include "OpenDataSHDownloadPluginTest.moc"
