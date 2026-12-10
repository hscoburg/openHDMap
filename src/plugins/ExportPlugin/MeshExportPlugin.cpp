#include "MeshExportPlugin.h"
#include <QDir>
#include <QDebug>
#include <vtkOBJWriter.h>
#include <vtkSTLWriter.h>
#include <vtkAppendPolyData.h>
#include <vtkCleanPolyData.h>
#include <vtkTriangleFilter.h>
#include <QtPlugin>
#include <QFormLayout>
#include <QComboBox>
#include <vtk-9.1/vtkPointData.h>
#include <vtk-9.1/vtkUnsignedCharArray.h>
#include "core/layer_type.h"
#include <vtkCellArray.h>
#include <vtkIdList.h>
#include <array>
#include <charconv>
#include <fstream>
#include <vector>

namespace {

// Kürzeste Dezimaldarstellung, die beim Einlesen exakt denselben double ergibt.
void appendDouble(std::string& line, double value)
{
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    line.append(buffer, result.ptr);
}

// ASCII-PLY mit double-Koordinaten. vtkPLYWriter (VTK 9.1) schreibt Punkte immer als float32,
// was bei UTM-Koordinaten (~5,5 Mio. m) nur 0,5 m Auflösung lässt.
bool writePlyDouble(const QString& fileName, vtkPolyData* mesh, vtkUnsignedCharArray* colors)
{
    std::ofstream out(fileName.toStdString(), std::ios::out | std::ios::trunc);
    if (!out) {
        return false;
    }
    const vtkIdType numPoints = mesh->GetNumberOfPoints();
    const bool hasColors = colors && colors->GetNumberOfComponents() >= 3 && colors->GetNumberOfTuples() == numPoints;
    vtkCellArray* polys = mesh->GetPolys();
    const vtkIdType numFaces = polys ? polys->GetNumberOfCells() : 0;

    out << "ply\nformat ascii 1.0\ncomment openHDMap mesh export, ETRS89/UTM\n";
    out << "element vertex " << numPoints << "\n";
    out << "property double x\nproperty double y\nproperty double z\n";
    if (hasColors) {
        out << "property uchar red\nproperty uchar green\nproperty uchar blue\n";
    }
    out << "element face " << numFaces << "\n";
    out << "property list uchar int vertex_indices\nend_header\n";

    std::string line;
    for (vtkIdType i = 0; i < numPoints; ++i) {
        double p[3];
        mesh->GetPoint(i, p);
        line.clear();
        appendDouble(line, p[0]);
        line += ' ';
        appendDouble(line, p[1]);
        line += ' ';
        appendDouble(line, p[2]);
        if (hasColors) {
            for (int c = 0; c < 3; ++c) {
                line += ' ';
                line += std::to_string(static_cast<int>(colors->GetComponent(i, c)));
            }
        }
        line += '\n';
        out << line;
    }
    if (polys) {
        auto ids = vtkSmartPointer<vtkIdList>::New();
        polys->InitTraversal();
        while (polys->GetNextCell(ids)) {
            line.clear();
            line += std::to_string(ids->GetNumberOfIds());
            for (vtkIdType k = 0; k < ids->GetNumberOfIds(); ++k) {
                line += ' ';
                line += std::to_string(ids->GetId(k));
            }
            line += '\n';
            out << line;
        }
    }
    out.close();
    return static_cast<bool>(out);
}

} // namespace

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
        // Standardfarbe je Ebene, falls keine Farben vorhanden
        std::array<unsigned char, 3> defaultColor = {128,128,128}; // Grau
        const LayerType type = layerTypeForExport(mesh, li);
        if (type == LayerType::Terrain) defaultColor = {100, 200, 100}; // Terrain: grün
        else if (type == LayerType::Buildings) defaultColor = {50, 80, 220}; // Gebäude: blau
        else if (type == LayerType::Vegetation) defaultColor = {240, 220, 40}; // Vegetation: gelb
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
            auto mesh = meshes[li];
            const LayerType type = layerTypeForExport(mesh, li);
            int classId = (type == LayerType::Terrain) ? 0
                        : (type == LayerType::Buildings) ? 1
                        : (type == LayerType::Vegetation) ? 3 : 255;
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
        auto* colors = vtkUnsignedCharArray::SafeDownCast(triangulatedMesh->GetPointData()->GetArray("Colors"));
        if (!writePlyDouble(fileName, triangulatedMesh, colors)) {
            qWarning() << "[MeshExportPlugin::exportMesh] PLY nicht schreibbar:" << fileName;
            return false;
        }
    } else {
        qWarning() << "[MeshExportPlugin::exportMesh] Unbekanntes Mesh-Exportformat:" << format;
        return false;
    }

    qDebug() << "[MeshExportPlugin::exportMesh] Mesh erfolgreich exportiert unter:" << fileName;
    return true;
}