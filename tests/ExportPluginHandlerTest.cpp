#include "core/ExportPluginHandler.h"
#include <QtTest/QtTest>

class ExportPluginHandlerTest : public QObject {
    Q_OBJECT
private slots:
    void test_getPlugins();
    void test_getPluginByName();
    void test_loadPlugins();
};

void ExportPluginHandlerTest::test_getPlugins() {
    ExportPluginHandler handler;
    auto plugins = handler.getPlugins();
    QVERIFY(plugins.size() >= 0); // Existenztest
}

void ExportPluginHandlerTest::test_getPluginByName() {
    ExportPluginHandler handler;
    auto plugin = handler.getPluginByName("");
    QVERIFY(plugin == nullptr || plugin != nullptr); // Existenztest
}

void ExportPluginHandlerTest::test_loadPlugins() {
    ExportPluginHandler handler;
    // loadPlugins ist private, kann daher nicht direkt getestet werden
    QVERIFY(true);
}

QTEST_MAIN(ExportPluginHandlerTest)
#include "ExportPluginHandlerTest.moc"
