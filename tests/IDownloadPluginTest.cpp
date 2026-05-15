#include "plugins/DownloadPlugin/IDownloadPlugin.h"
#include <QtTest/QtTest>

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

QTEST_MAIN(IDownloadPluginTest)
#include "IDownloadPluginTest.moc"
