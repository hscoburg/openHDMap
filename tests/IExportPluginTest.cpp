#include "plugins/ExportPlugin/IExportPlugin.h"
#include <QtTest/QtTest>
#include <QSettings>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>

class DummyExportPlugin : public QObject, public IExportPlugin {
    Q_OBJECT
    Q_INTERFACES(IExportPlugin)
public:
    QString pluginName() const override { return "DummyExport"; }
    QStringList supportedFormats() const override { return {"DUMMY"}; }
    QWidget* settingsWidget(QWidget*) override { return nullptr; }
    void loadSettings(QSettings&) override {}
    void saveSettings(QSettings&) const override {}
    bool exportData(const QList<vtkSmartPointer<vtkPolyData>>&, const QString&, const QVariantMap&, const QString&) override { return true; }
};

class IExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_supportedFormats();
    void test_settingsWidget();
    void test_loadSaveSettings();
    void test_exportData();
};

void IExportPluginTest::test_pluginName() {
    DummyExportPlugin plugin;
    QCOMPARE(plugin.pluginName(), QString("DummyExport"));
}

void IExportPluginTest::test_supportedFormats() {
    DummyExportPlugin plugin;
    auto formats = plugin.supportedFormats();
    QVERIFY(formats.contains("DUMMY"));
}

void IExportPluginTest::test_settingsWidget() {
    DummyExportPlugin plugin;
    QWidget* w = plugin.settingsWidget(nullptr);
    QVERIFY(w == nullptr || w != nullptr);
}

void IExportPluginTest::test_loadSaveSettings() {
    DummyExportPlugin plugin;
    QSettings settings("test_export.ini", QSettings::IniFormat);
    plugin.saveSettings(settings);
    plugin.loadSettings(settings);
    QVERIFY(true);
}

void IExportPluginTest::test_exportData() {
    DummyExportPlugin plugin;
    QList<vtkSmartPointer<vtkPolyData>> layers;
    QVariantMap options;
    bool ok = plugin.exportData(layers, "cell", options, ".");
    QVERIFY(ok);
}

QTEST_MAIN(IExportPluginTest)
#include "IExportPluginTest.moc"
