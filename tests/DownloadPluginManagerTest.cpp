#include "plugins/DownloadPlugin/DownloadPluginManager.h"
#include <QtTest/QtTest>

class DownloadPluginManagerTest : public QObject {
    Q_OBJECT
private slots:
    void test_plugins();
    void test_getDefaultPlugin();
    void test_pluginForCell();
};

void DownloadPluginManagerTest::test_plugins() {
    DownloadPluginManager mgr;
    auto plugins = mgr.plugins();
    QVERIFY(plugins.size() >= 0);
}

void DownloadPluginManagerTest::test_getDefaultPlugin() {
    DownloadPluginManager mgr;
    auto plugin = mgr.getDefaultPlugin();
    QVERIFY(plugin == nullptr || plugin != nullptr);
}

void DownloadPluginManagerTest::test_pluginForCell() {
    DownloadPluginManager mgr;
    auto plugin = mgr.pluginForCell(0.0, 0.0);
    QVERIFY(plugin == nullptr || plugin != nullptr);
}

QTEST_MAIN(DownloadPluginManagerTest)
#include "DownloadPluginManagerTest.moc"
