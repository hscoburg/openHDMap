#include "MeshExportPlugin.h"
#include <QDir>
#include <QDebug>
#include <vtkOBJWriter.h>
#include <vtkSTLWriter.h>
#include <vtkPLYWriter.h>
#include <vtkAppendPolyData.h>
#include <vtkCleanPolyData.h>
#include <vtkTriangleFilter.h>
#include <QtPlugin>
#include <QFormLayout>
#include <QComboBox>
#include <vtk-9.1/vtkPointData.h>
#include <vtk-9.1/vtkUnsignedCharArray.h>

Q_PLUGIN_METADATA(IID "openHDMap.ExportPlugin" FILE "MeshExportPlugin.json")
Q_INTERFACES(IExportPlugin)

MeshExportPlugin::MeshExportPlugin(QObject* parent)
    : QObject(parent)
{}

QString MeshExportPlugin::pluginName() const {
    return "Mesh Export";
}

QStringList MeshExportPlugin::supportedFormats() const {
    return {"OBJ", "STL", "PLY"};
}

QWidget* MeshExportPlugin::settingsWidget(QWidget* parent) {
    QWidget* widget = new QWidget(parent);
    auto* layout = new QFormLayout(widget);

    // Hier können weitere spezifische Einstellungen für Mesh-Export ergänzt werden
    // (z.B. Präzision, Reduktion, ...)
    // KEINE Format-Auswahl mehr!

    return widget;
}

void MeshExportPlugin::loadSettings(QSettings&) {}
void MeshExportPlugin::saveSettings(QSettings&) const {}

bool MeshExportPlugin::exportData(const QList<vtkSmartPointer<vtkPolyData>>& layers,
                                  const QString& cellName,
                                  const QVariantMap& options,
                                  const QString& outDir) {
    // Extrahiere das Format aus options
    QString format = options.value("format", "OBJ").toString();
    return exportMesh(layers, cellName, format, outDir);
}

bool MeshExportPlugin::exportMesh(const QList<vtkSmartPointer<vtkPolyData>>& meshes,
                                  const QString cellName, // Zellen-ID wird hier übergeben
                                  const QString& format,
                                  const QString& outDir)
{
    qDebug() << "[MeshExportPlugin::exportMesh] called. meshes.size()=" << meshes.size() << ", cellName=" << cellName << ", outDir=" << outDir;
    if (meshes.isEmpty()) {
        qWarning() << "[MeshExportPlugin::exportMesh] Keine Meshes zum Exportieren übergeben!";
        return false;
    }
    for (const auto& mesh : meshes) {
        if (!mesh || mesh->GetNumberOfPoints() == 0) {
            qWarning() << "[MeshExportPlugin::exportMesh] Ungültiges oder leeres Mesh in Mesh-Liste!";
            return false;
        }
    }

    QDir().mkpath(outDir);

    // Alle Meshes zu einem zusammenfassen
    qDebug() << "[MeshExportPlugin::exportMesh] Füge Meshes zusammen (vtkAppendPolyData) ...";
    auto appendFilter = vtkSmartPointer<vtkAppendPolyData>::New();
    for (const auto& mesh : meshes) {
        qDebug() << "[MeshExportPlugin::exportMesh] mesh ptr:" << mesh.GetPointer() << ", refCount:" << (mesh ? mesh->GetReferenceCount() : -1);
        appendFilter->AddInputData(mesh);
    }
    appendFilter->Update();
    vtkSmartPointer<vtkPolyData> mergedMesh = vtkSmartPointer<vtkPolyData>::New();
    mergedMesh->ShallowCopy(appendFilter->GetOutput());

    // Nach dem Zusammenfügen: Triangulierung aller Flächen, damit auch vertikale Wände und Nicht-Dreiecke exportiert werden
    qDebug() << "[MeshExportPlugin::exportMesh] Trianguliere zusammengeführtes Mesh (vtkTriangleFilter) ...";
    auto triangleFilter = vtkSmartPointer<vtkTriangleFilter>::New();
    triangleFilter->SetInputData(mergedMesh);
    triangleFilter->Update();
    vtkSmartPointer<vtkPolyData> triangulatedMesh = vtkSmartPointer<vtkPolyData>::New();
    triangulatedMesh->ShallowCopy(triangleFilter->GetOutput());
    qDebug() << "[MeshExportPlugin::exportMesh] triangulatedMesh Polys:" << (triangulatedMesh->GetPolys() ? triangulatedMesh->GetPolys()->GetNumberOfCells() : -1)
             << ", Strips:" << (triangulatedMesh->GetStrips() ? triangulatedMesh->GetStrips()->GetNumberOfCells() : -1)
             << ", Lines:" << (triangulatedMesh->GetLines() ? triangulatedMesh->GetLines()->GetNumberOfCells() : -1)
             << ", Points:" << (triangulatedMesh->GetVerts() ? triangulatedMesh->GetVerts()->GetNumberOfCells() : -1);
    if (!triangulatedMesh || !triangulatedMesh->GetPoints()) {
        qWarning() << "[MeshExportPlugin::exportMesh] triangulatedMesh ist nullptr oder hat keine Punkte!";
        return false;
    }

    // Farben sammeln und zusammenfügen (für PLY)
    std::vector<std::array<unsigned char, 3>> allColors;
    for (int li = 0; li < meshes.size(); ++li) {
        auto mesh = meshes[li];
        vtkIdType npts = mesh->GetNumberOfPoints();
        vtkUnsignedCharArray* colorArray = nullptr;
        if (mesh->GetPointData()) {
            colorArray = vtkUnsignedCharArray::SafeDownCast(mesh->GetPointData()->GetScalars());
            if (!colorArray) {
                colorArray = vtkUnsignedCharArray::SafeDownCast(mesh->GetPointData()->GetArray("Colors"));
                if (!colorArray)
                    colorArray = vtkUnsignedCharArray::SafeDownCast(mesh->GetPointData()->GetArray("RGB"));
            }
        }
        // Standardfarbe je Layer, falls keine Farben vorhanden
        std::array<unsigned char, 3> defaultColor = {128,128,128}; // Grau
        if (li == 0) defaultColor = {100, 200, 100}; // Terrain: grün
        else if (li == 1) defaultColor = {50, 80, 220}; // Gebäude: blau
        else if (li == 2) defaultColor = {240, 220, 40}; // Vegetation: gelb
        for (vtkIdType i = 0; i < npts; ++i) {
            std::array<unsigned char, 3> color = defaultColor;
            if (colorArray && colorArray->GetNumberOfComponents() >= 3 && i < colorArray->GetNumberOfTuples()) {
                double rgb[3] = {0,0,0};
                colorArray->GetTuple(i, rgb);
                color = {static_cast<unsigned char>(rgb[0]), static_cast<unsigned char>(rgb[1]), static_cast<unsigned char>(rgb[2])};
            }
            allColors.push_back(color);
        }
    }

    // Optional: class_id-Array pro Punkt (nur für PLY)
    if (format == "PLY") {
        auto classIdArray = vtkSmartPointer<vtkUnsignedCharArray>::New();
        classIdArray->SetName("class_id");
        classIdArray->SetNumberOfComponents(1);
        vtkIdType offset = 0;
        for (int li = 0; li < meshes.size(); ++li) {
            int classId = (li == 0) ? 0 : (li == 1) ? 1 : (li == 2) ? 3 : 255;
            auto mesh = meshes[li];
            vtkIdType npts = mesh->GetNumberOfPoints();
            for (vtkIdType i = 0; i < npts; ++i) {
                classIdArray->InsertNextValue(classId);
            }
            offset += npts;
        }
        triangulatedMesh->GetPointData()->AddArray(classIdArray);
        // Farben als "Colors"-Array (3 Komponenten, unsigned char)
        if (!allColors.empty() && allColors.size() == static_cast<size_t>(triangulatedMesh->GetNumberOfPoints())) {
            auto colorsArray = vtkSmartPointer<vtkUnsignedCharArray>::New();
            colorsArray->SetName("Colors");
            colorsArray->SetNumberOfComponents(3);
            colorsArray->SetNumberOfTuples(triangulatedMesh->GetNumberOfPoints());
            for (vtkIdType i = 0; i < triangulatedMesh->GetNumberOfPoints(); ++i) {
                colorsArray->SetTuple3(i, allColors[i][0], allColors[i][1], allColors[i][2]);
            }
            triangulatedMesh->GetPointData()->SetScalars(colorsArray);
        }
    }

    // Dateiname für das zusammengefasste Mesh
    QString fileName = outDir + "/" + cellName + "." + format.toLower(); // Zellen-ID wird im Dateinamen verwendet

    if (format == "OBJ") {
        qDebug() << "[MeshExportPlugin::exportMesh] Starte OBJ-Export ...";
        auto writer = vtkSmartPointer<vtkOBJWriter>::New();
        writer->SetFileName(fileName.toUtf8().constData());
        writer->SetInputData(triangulatedMesh);
        writer->Write();
    } else if (format == "STL") {
        qDebug() << "[MeshExportPlugin::exportMesh] Starte STL-Export ...";
        auto writer = vtkSmartPointer<vtkSTLWriter>::New();
        writer->SetFileName(fileName.toUtf8().constData());
        writer->SetInputData(triangulatedMesh);
        writer->Write();
    } else if (format == "PLY") {
        qDebug() << "[MeshExportPlugin::exportMesh] Starte PLY-Export ...";
        auto writer = vtkSmartPointer<vtkPLYWriter>::New();
        writer->SetFileName(fileName.toUtf8().constData());
        writer->SetInputData(triangulatedMesh);
        writer->SetColorModeToDefault();
        writer->SetFileTypeToASCII();
        writer->SetArrayName("Colors");
        writer->Write();
    } else {
        qWarning() << "[MeshExportPlugin::exportMesh] Unbekanntes Mesh-Exportformat:" << format;
        return false;
    }

    qDebug() << "[MeshExportPlugin::exportMesh] Mesh erfolgreich exportiert unter:" << fileName;
    return true;
}