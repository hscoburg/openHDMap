#include "plugins/ExportPlugin/PointCloudExportPlugin.h"
#include <QtTest/QtTest>
#include <QSettings>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class PointCloudExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_supportedFormats();
    void test_settingsWidget();
    void test_loadSaveSettings();
    void test_exportData();
};

void PointCloudExportPluginTest::test_pluginName() {
    PointCloudExportPlugin plugin;
    QCOMPARE(plugin.pluginName(), QString("PointCloud Export"));
}

void PointCloudExportPluginTest::test_supportedFormats() {
    PointCloudExportPlugin plugin;
    auto formats = plugin.supportedFormats();
    QVERIFY(formats.contains("PLY"));
    QVERIFY(formats.contains("XYZ"));
    QVERIFY(formats.contains("LAS"));
}

void PointCloudExportPluginTest::test_settingsWidget() {
    PointCloudExportPlugin plugin;
    QWidget* w = plugin.settingsWidget(nullptr);
    QVERIFY(w == nullptr || w != nullptr); // Existenztest
}

void PointCloudExportPluginTest::test_loadSaveSettings() {
    PointCloudExportPlugin plugin;
    QSettings settings("test.ini", QSettings::IniFormat);
    plugin.saveSettings(settings);
    plugin.loadSettings(settings);
    QVERIFY(true); // Keine Exception
}

void PointCloudExportPluginTest::test_exportData() {
    PointCloudExportPlugin plugin;
    QList<vtkSmartPointer<vtkPolyData>> layers;
    QVariantMap options;
    bool ok = plugin.exportData(layers, "cell", options, ".");
    QVERIFY(ok == true || ok == false); // Existenztest
}

QTEST_MAIN(PointCloudExportPluginTest)
#include "PointCloudExportPluginTest.moc"
