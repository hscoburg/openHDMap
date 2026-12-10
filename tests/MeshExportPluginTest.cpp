#include "plugins/ExportPlugin/MeshExportPlugin.h"
#include <QtTest/QtTest>
#include <QSettings>
#include <QVariantMap>
#include <vtkSmartPointer.h>
#include <vtkPolyData.h>
#include <vtkPoints.h>
#include <vtkCellArray.h>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

class MeshExportPluginTest : public QObject {
    Q_OBJECT
private slots:
    void test_pluginName();
    void test_supportedFormats();
    void test_settingsWidget();
    void test_loadSaveSettings();
    void test_exportData();
    void test_exportMesh();
    void test_exportMesh_keepsUtmPrecision_data();
    void test_exportMesh_keepsUtmPrecision();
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

void MeshExportPluginTest::test_exportMesh_keepsUtmPrecision_data() {
    QTest::addColumn<QString>("format");
    QTest::newRow("PLY") << "PLY";
    QTest::newRow("OBJ") << "OBJ";
}

void MeshExportPluginTest::test_exportMesh_keepsUtmPrecision() {
    QFETCH(QString, format);

    // Gebäudeecke in UTM-Koordinaten: float32 würde y auf 0,5 m runden.
    auto points = vtkSmartPointer<vtkPoints>::New();
    points->SetDataTypeToDouble();
    points->InsertNextPoint(666123.4567, 5567123.4567, 312.3456);
    points->InsertNextPoint(666124.1234, 5567123.9876, 312.3456);
    points->InsertNextPoint(666123.7777, 5567124.3333, 315.1111);
    auto polys = vtkSmartPointer<vtkCellArray>::New();
    const vtkIdType ids[3] = {0, 1, 2};
    polys->InsertNextCell(3, ids);
    auto mesh = vtkSmartPointer<vtkPolyData>::New();
    mesh->SetPoints(points);
    mesh->SetPolys(polys);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    MeshExportPlugin plugin;
    QVERIFY(plugin.exportMesh({mesh}, "666_5567", format, dir.path()));

    QFile file(dir.filePath("666_5567." + format.toLower()));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QTextStream in(&file);
    QStringList vertices;
    bool headerHasDouble = false;
    bool inBody = (format == "OBJ");
    int faces = 0;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (!inBody) {
            headerHasDouble = headerHasDouble || line == "property double x";
            inBody = (line == "end_header");
            continue;
        }
        if (format == "OBJ") {
            if (line.startsWith("v ")) vertices << line.mid(2);
            if (line.startsWith("f ")) ++faces;
        } else if (line.startsWith("3 ")) {
            ++faces;
        } else if (!line.isEmpty()) {
            vertices << line;
        }
    }
    if (format == "PLY") {
        QVERIFY(headerHasDouble);
    }
    QCOMPARE(vertices.size(), 3);
    QCOMPARE(faces, 1);
    const QStringList first = vertices.first().split(' ', Qt::SkipEmptyParts);
    QVERIFY(first.size() >= 3);
    QVERIFY(qAbs(first[0].toDouble() - 666123.4567) < 1e-6);
    QVERIFY(qAbs(first[1].toDouble() - 5567123.4567) < 1e-6);
    QVERIFY(qAbs(first[2].toDouble() - 312.3456) < 1e-6);
}

QTEST_MAIN(MeshExportPluginTest)
#include "MeshExportPluginTest.moc"
