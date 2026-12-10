#include "plugins/DownloadPlugin/IDownloadPlugin.h"
#include <QtTest/QtTest>
#include <QJsonArray>
#include <QJsonObject>
#include <QPluginLoader>

class DummyDownloadPlugin : public IDownloadPlugin {
    Q_OBJECT
public:
    QString pluginName() const override { return "Dummy"; }
    QWidget* settingsWidget(QWidget*) override { return nullptr; }
    void downloadData(QWidget*, const QString&, const QStringList&) override {}
    void cancelDownloads() override {}
};

class IDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_isCellCovered();
    void test_loadCoveredCellsFromJson();
    void test_loadCoveredCellsFromMetaData();
    void test_builtPluginsEmbedCoverage_data();
    void test_builtPluginsEmbedCoverage();
};

void IDownloadPluginTest::test_pluginName() {
    DummyDownloadPlugin plugin;
    QCOMPARE(plugin.pluginName(), QString("Dummy"));
}

void IDownloadPluginTest::test_isCellCovered() {
    DummyDownloadPlugin plugin;
    // coveredCells ist leer, daher sollte isCellCovered false liefern
    QVERIFY(plugin.isCellCovered(0.0, 0.0) == false);
}

void IDownloadPluginTest::test_loadCoveredCellsFromJson() {
    DummyDownloadPlugin plugin;
    plugin.loadCoveredCellsFromJson(""); // Sollte nicht crashen
    QVERIFY(true);
}

void IDownloadPluginTest::test_loadCoveredCellsFromMetaData() {
    DummyDownloadPlugin plugin;
    QJsonObject meta;
    meta.insert("coveredCells", QJsonArray{"666_5567", "550_5804"});
    plugin.loadCoveredCellsFromMetaData(meta);
    QVERIFY(plugin.isCellCovered(666, 5567));
    QVERIFY(plugin.isCellCovered(550, 5804));
    QVERIFY(!plugin.isCellCovered(551, 5804));
}

// Die Abdeckung muss aus den eingebetteten Metadaten der gebauten .so kommen,
// nicht aus Dateien neben der Binary (die im Release-Paket fehlen).
void IDownloadPluginTest::test_builtPluginsEmbedCoverage_data() {
    QTest::addColumn<QString>("library");
    QTest::addColumn<int>("x");
    QTest::addColumn<int>("y");
    QTest::newRow("Bayern") << "libOpenDataBayernDownloadPlugin.so" << 691 << 5334;
    QTest::newRow("NRW") << "libOpenDataNRWDownloadPlugin.so" << 356 << 5645;
    QTest::newRow("BW") << "libOpenDataBWDownloadPlugin.so" << 513 << 5404;
    QTest::newRow("NI") << "libOpenDataNIDownloadPlugin.so" << 550 << 5804;
    QTest::newRow("SH") << "libOpenDataSHDownloadPlugin.so" << 574 << 6022;
    QTest::newRow("ST") << "libOpenDataSTDownloadPlugin.so" << 681 << 5779;
}

void IDownloadPluginTest::test_builtPluginsEmbedCoverage() {
    QFETCH(QString, library);
    QFETCH(int, x);
    QFETCH(int, y);
    QPluginLoader loader(QStringLiteral(OPENHDMAP_DOWNLOAD_PLUGIN_DIR "/") + library);
    const QJsonArray cells = loader.metaData().value("MetaData").toObject().value("coveredCells").toArray();
    QVERIFY2(cells.size() > 100, qPrintable(loader.fileName()));

    DummyDownloadPlugin plugin;
    plugin.loadCoveredCellsFromMetaData(loader.metaData().value("MetaData").toObject());
    QVERIFY(plugin.isCellCovered(x, y));
}

QTEST_MAIN(IDownloadPluginTest)
#include "IDownloadPluginTest.moc"
