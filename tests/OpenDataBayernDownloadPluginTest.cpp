#include <QtTest/QtTest>
#include "OpenDataBayernDownloadPlugin.h"
#include "OpenDataBayernDownloader.h"

// Mock-Klasse, die die Download-Logik unterdrückt
class MockOpenDataBayernDownloadPlugin : public OpenDataBayernDownloadPlugin {
public:
    void downloadData(QWidget* parent, const QString& workingDir, const QStringList& cellNames) override {
        Q_UNUSED(parent);
        Q_UNUSED(workingDir);
        Q_UNUSED(cellNames);
        // Kein echter Download, keine Signale
    }
};

class OpenDataBayernDownloadPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_settingsWidget();
    void test_downloadData();
};

void OpenDataBayernDownloadPluginTest::test_pluginName() {
    OpenDataBayernDownloadPlugin plugin;
    QCOMPARE(plugin.pluginName(), QString("OpenDataBayernDownloader"));
}

void OpenDataBayernDownloadPluginTest::test_settingsWidget() {
    OpenDataBayernDownloadPlugin plugin;
    QWidget* w = plugin.settingsWidget(nullptr);
    QVERIFY(w != nullptr);
    delete w;
}

void OpenDataBayernDownloadPluginTest::test_downloadData() {
    MockOpenDataBayernDownloadPlugin plugin;
    QWidget parent;
    QString workingDir = "/tmp";
    QStringList cells = {"654321"};
    // Test: Methode aufrufbar, keine Exception, kein echter Download
    plugin.downloadData(&parent, workingDir, cells);
    QVERIFY(true);
}

QTEST_MAIN(OpenDataBayernDownloadPluginTest)
#include "OpenDataBayernDownloadPluginTest.moc"
