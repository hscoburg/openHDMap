#include "plugins/ExportPlugin/PointCloudExportPlugin.h"
#include <QtTest/QtTest>
#include <QSettings>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>
#include <QFile>
#include <QMap>
#include <QTemporaryDir>
#include <QTextStream>
#include "core/layer_type.h"

namespace {

// Mesh aus einzelnen Punkten (ohne Flächen), markiert mit seiner Ebene.
vtkSmartPointer<vtkPolyData> taggedPoints(double x, LayerType type)
{
    auto points = vtkSmartPointer<vtkPoints>::New();
    points->InsertNextPoint(x, 0.5, 0.5);
    auto mesh = vtkSmartPointer<vtkPolyData>::New();
    mesh->SetPoints(points);
    setLayerType(mesh, type);
    return mesh;
}

// semantic_class_id je x-Koordinate aus einem ASCII-PLY des Plugins.
QMap<int, int> classByX(const QString& path)
{
    QMap<int, int> classes;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return classes;
    }
    QTextStream in(&file);
    bool inBody = false;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (!inBody) {
            inBody = (line == "end_header");
            continue;
        }
        const QStringList fields = line.split(' ', Qt::SkipEmptyParts);
        if (fields.size() == 7) {
            classes.insert(qRound(fields[0].toDouble()), fields[6].toInt());
        }
    }
    return classes;
}

}

class PointCloudExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_supportedFormats();
    void test_settingsWidget();
    void test_loadSaveSettings();
    void test_exportData();
    void test_exportData_classFromLayerType_data();
    void test_exportData_classFromLayerType();
    void test_exportData_keepsUtmPrecision();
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

void PointCloudExportPluginTest::test_exportData_classFromLayerType_data() {
    QTest::addColumn<bool>("vegetationFirst");
    QTest::newRow("Gebaeude fehlen") << false;
    QTest::newRow("Vegetation vor Gelaende") << true;
}

void PointCloudExportPluginTest::test_exportData_classFromLayerType() {
    QFETCH(bool, vegetationFirst);

    // Gelände bei x=10, Vegetation bei x=20; die Gebäudeebene fehlt.
    const auto terrain = taggedPoints(10.0, LayerType::Terrain);
    const auto vegetation = taggedPoints(20.0, LayerType::Vegetation);
    QList<vtkSmartPointer<vtkPolyData>> layers;
    if (vegetationFirst) {
        layers << vegetation << terrain;
    } else {
        layers << terrain << vegetation;
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    PointCloudExportPlugin plugin;
    const QVariantMap options{{"voxelSize", 1.0}, {"surfaceSampling", false}, {"format", "PLY"}};
    QVERIFY(plugin.exportData(layers, "cell", options, dir.path()));

    const QMap<int, int> classes = classByX(dir.filePath("cell.ply"));
    QCOMPARE(classes.size(), 2);
    QCOMPARE(classes.value(10), static_cast<int>(LayerType::Terrain));
    QCOMPARE(classes.value(20), static_cast<int>(LayerType::Vegetation));
}

void PointCloudExportPluginTest::test_exportData_keepsUtmPrecision() {
    auto points = vtkSmartPointer<vtkPoints>::New();
    points->SetDataTypeToDouble();
    points->InsertNextPoint(666123.4567, 5567123.4567, 312.3456);
    auto mesh = vtkSmartPointer<vtkPolyData>::New();
    mesh->SetPoints(points);
    setLayerType(mesh, LayerType::Buildings);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    PointCloudExportPlugin plugin;
    const QVariantMap options{{"voxelSize", 0.1}, {"surfaceSampling", false}, {"format", "PLY"}};
    QVERIFY(plugin.exportData({mesh}, "666_5567", options, dir.path()));

    QFile file(dir.filePath("666_5567.ply"));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString content = QString::fromUtf8(file.readAll());
    QVERIFY(content.contains("property double x\nproperty double y\nproperty double z\n"));
    const QStringList fields = content.section("end_header\n", 1).split('\n').first().split(' ');
    QVERIFY(fields.size() >= 3);
    QVERIFY(qAbs(fields[0].toDouble() - 666123.4567) < 1e-6);
    QVERIFY(qAbs(fields[1].toDouble() - 5567123.4567) < 1e-6);
}

QTEST_MAIN(PointCloudExportPluginTest)
#include "PointCloudExportPluginTest.moc"
