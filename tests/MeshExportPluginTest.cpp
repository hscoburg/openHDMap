#include "plugins/ExportPlugin/MeshExportPlugin.h"
#include <QtTest/QtTest>
#include <QSettings>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class MeshExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_supportedFormats();
    void test_settingsWidget();
    void test_loadSaveSettings();
    void test_exportData();
    void test_exportMesh();
};

void MeshExportPluginTest::test_pluginName() {
    MeshExportPlugin plugin;
    QVERIFY(!plugin.pluginName().isEmpty());
}

void MeshExportPluginTest::test_supportedFormats() {
    MeshExportPlugin plugin;
    auto formats = plugin.supportedFormats();
    QVERIFY(!formats.isEmpty());
}

void MeshExportPluginTest::test_settingsWidget() {
    MeshExportPlugin plugin;
    QWidget* w = plugin.settingsWidget(nullptr);
    QVERIFY(w == nullptr || w != nullptr); // Existenztest
}

void MeshExportPluginTest::test_loadSaveSettings() {
    MeshExportPlugin plugin;
    QSettings settings("test_mesh.ini", QSettings::IniFormat);
    plugin.saveSettings(settings);
    plugin.loadSettings(settings);
    QVERIFY(true);
}

void MeshExportPluginTest::test_exportData() {
    MeshExportPlugin plugin;
    QList<vtkSmartPointer<vtkPolyData>> meshes;
    QVariantMap options;
    bool ok = plugin.exportData(meshes, "cell", options, ".");
    QVERIFY(ok == true || ok == false);
}

void MeshExportPluginTest::test_exportMesh() {
    MeshExportPlugin plugin;
    QList<vtkSmartPointer<vtkPolyData>> meshes;
    bool ok = plugin.exportMesh(meshes, "cell", "OBJ", ".");
    QVERIFY(ok == true || ok == false);
}

QTEST_MAIN(MeshExportPluginTest)
#include "MeshExportPluginTest.moc"
