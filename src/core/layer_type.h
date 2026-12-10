#pragma once

#include <vtkFieldData.h>
#include <vtkIntArray.h>
#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

// Ebene, aus der ein Mesh stammt. Die Werte sind zugleich die semantic_class_id des Punktwolken-Exports.
enum class LayerType : int {
    Unknown = 0,
    Terrain = 1,
    Buildings = 2,
    Vegetation = 3,
};

inline constexpr const char* kLayerTypeArrayName = "openHDMap_layer_type";

// Haengt die Ebene als Feld-Datum an das Mesh, damit sie unabhaengig von der Reihenfolge der Layer erhalten bleibt.
inline void setLayerType(vtkPolyData* mesh, LayerType type)
{
    if (!mesh) {
        return;
    }
    auto array = vtkSmartPointer<vtkIntArray>::New();
    array->SetName(kLayerTypeArrayName);
    array->InsertNextValue(static_cast<int>(type));
    mesh->GetFieldData()->AddArray(array);
}

inline LayerType layerType(vtkPolyData* mesh)
{
    if (!mesh || !mesh->GetFieldData()) {
        return LayerType::Unknown;
    }
    auto* array = vtkIntArray::SafeDownCast(mesh->GetFieldData()->GetAbstractArray(kLayerTypeArrayName));
    if (!array || array->GetNumberOfTuples() < 1) {
        return LayerType::Unknown;
    }
    const int value = array->GetValue(0);
    if (value < static_cast<int>(LayerType::Terrain) || value > static_cast<int>(LayerType::Vegetation)) {
        return LayerType::Unknown;
    }
    return static_cast<LayerType>(value);
}

// Ebene fuer den Export: die Markierung des Meshes; nur unmarkierte Meshes fallen auf die Position
// in der Layer-Liste zurueck (0 Gelaende, 1 Gebaeude, 2 Vegetation).
inline LayerType layerTypeForExport(vtkPolyData* mesh, int index)
{
    const LayerType tagged = layerType(mesh);
    if (tagged != LayerType::Unknown) {
        return tagged;
    }
    switch (index) {
    case 0: return LayerType::Terrain;
    case 1: return LayerType::Buildings;
    case 2: return LayerType::Vegetation;
    default: return LayerType::Unknown;
    }
}
