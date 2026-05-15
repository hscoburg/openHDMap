#include "MeshWindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDebug> // <--- Diese Zeile hinzufügen!
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkAxesActor.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkRenderWindowInteractor.h>
#include <QMessageBox>
#include <QMenu>
#include <QPushButton>
#include <QLabel>

MeshWindow::MeshWindow(const QList<vtkSmartPointer<vtkPolyData>>& terrains,
                       const QList<vtkSmartPointer<vtkPolyData>>& buildings,
                       const QStringList& cellNames,
                       QWidget* parent)
    : QWidget(parent)
{
    qDebug() << "[MeshWindow::MeshWindow] Konstruktor: terrains.size()=" << terrains.size() << ", buildings.size()=" << buildings.size() << ", cellNames=" << cellNames;
    for (int i = 0; i < terrains.size(); ++i) {
        qDebug() << "[MeshWindow::MeshWindow] Terrain" << i << "Pointer valid:" << (terrains[i] != nullptr) << ", Punkte:" << (terrains[i] ? terrains[i]->GetNumberOfPoints() : -1);
    }

    if (!cellNames.isEmpty())
        cellName = cellNames.first(); // oder wie du die ID bestimmst

    setWindowTitle("Mesh Viewer");
    resize(900, 700);

    qDebug() << "[MeshWindow::MeshWindow] Terrains:" << terrains.size() << "cellNames:" << cellNames.size();

    auto* mainLayout = new QHBoxLayout(this);
    auto* leftLayout = new QVBoxLayout();

    meshList = new QListWidget(this);
    meshList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(meshList, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos){
        QMenu menu;
        QAction* removeAct = menu.addAction("Remove layer");
        if (menu.exec(meshList->mapToGlobal(pos)) == removeAct)
            removeSelectedLayer();
    });

    leftLayout->addWidget(meshList);

    QPushButton* removeButton = new QPushButton("Remove layer", this);
    leftLayout->addWidget(removeButton);
    connect(removeButton, &QPushButton::clicked, this, &MeshWindow::removeSelectedLayer);

    leftLayout->addStretch();
    mainLayout->addLayout(leftLayout);

#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    vtkWidget = new QVTKOpenGLNativeWidget(this);
    mainLayout->addWidget(vtkWidget, 1);
#else
    QLabel* errorLabel = new QLabel("VTK-Qt integration (QVTKOpenGLNativeWidget) is not available on this system. Please use Ubuntu 22.04 or build VTK manually.", this);
    errorLabel->setWordWrap(true);
    mainLayout->addWidget(errorLabel, 1);
#endif

    renderer = vtkSmartPointer<vtkRenderer>::New();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    vtkWidget->renderWindow()->AddRenderer(renderer);
#endif

    // Terrain-Meshes
    for (int i = 0; i < terrains.size(); ++i) {
        if (!terrains[i]) {
            qDebug() << "[MeshWindow::MeshWindow] Terrain" << i << "ist nullptr!";
            continue;
        }
        if (terrains[i]->GetNumberOfPoints() == 0) {
            qDebug() << "[MeshWindow::MeshWindow] Terrain" << i << "hat 0 Punkte!";
            continue;
        }
        qDebug() << "[MeshWindow::MeshWindow] Füge Terrain hinzu:" << i << "Punkte:" << terrains[i]->GetNumberOfPoints();
        addTerrainMesh(terrains[i], cellNames.value(i, QString("Terrain %1").arg(i)));
        qDebug() << "[MeshWindow::MeshWindow] Terrain hinzugefügt:" << i;
    }

    // Gebäude-Meshes
    for (int i = 0; i < buildings.size(); ++i) {
        addBuildingsMesh(buildings[i], cellNames.value(i, QString("Building %1").arg(i)));
    }

    renderer->ResetCamera();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    vtkWidget->renderWindow()->AddRenderer(renderer);
#endif

    // Koordinatensystem
    auto axes = vtkSmartPointer<vtkAxesActor>::New();
    auto axesWidget = vtkSmartPointer<vtkOrientationMarkerWidget>::New();
    axesWidget->SetOrientationMarker(axes);
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    axesWidget->SetInteractor(vtkWidget->renderWindow()->GetInteractor());
    axesWidget->SetEnabled(1);
    axesWidget->InteractiveOn();
#endif

    connect(meshList, &QListWidget::itemChanged, this, &MeshWindow::onItemChanged);
}

void MeshWindow::onItemChanged(QListWidgetItem* item)
{
    qDebug() << "[MeshWindow::onItemChanged] started";
    int idx = meshList->row(item);
    bool visible = (item->checkState() == Qt::Checked);
    QString type = item->data(Qt::UserRole).toString();
    qDebug() << "[MeshWindow::onItemChanged] idx=" << idx << ", type=" << type << ", visible=" << visible;
    qDebug() << "[MeshWindow::onItemChanged] terrainActors.size()=" << terrainActors.size()
             << ", buildingActors.size()=" << buildingActors.size()
             << ", vegetationActors.size()=" << vegetationActors.size();
    if (type == "terrain") {
        for (int i = 0, t = 0; i < meshList->count(); ++i) {
            if (meshList->item(i)->data(Qt::UserRole).toString() == "terrain") {
                if (i == idx) {
                    qDebug() << "[MeshWindow::onItemChanged] Zugriff auf terrainActors[" << t << "]";
                    if (t >= terrainActors.size()) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: t >= terrainActors.size()! t=" << t << ", size=" << terrainActors.size();
                    } else if (!terrainActors[t]) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: terrainActors[" << t << "] == nullptr!";
                    }
                    terrainActors[t]->SetVisibility(visible);
                    break;
                }
                ++t;
            }
        }
    } else if (type == "buildings") {
        for (int i = 0, b = 0; i < meshList->count(); ++i) {
            if (meshList->item(i)->data(Qt::UserRole).toString() == "buildings") {
                if (i == idx) {
                    qDebug() << "[MeshWindow::onItemChanged] Zugriff auf buildingActors[" << b << "]";
                    if (b >= buildingActors.size()) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: b >= buildingActors.size()! b=" << b << ", size=" << buildingActors.size();
                    } else if (!buildingActors[b]) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: buildingActors[" << b << "] == nullptr!";
                    }
                    buildingActors[b]->SetVisibility(visible);
                    break;
                }
                ++b;
            }
        }
    } else if (type == "vegetation") {
        for (int i = 0, v = 0; i < meshList->count(); ++i) {
            if (meshList->item(i)->data(Qt::UserRole).toString() == "vegetation") {
                if (i == idx) {
                    qDebug() << "[MeshWindow::onItemChanged] Zugriff auf vegetationActors[" << v << "]";
                    if (v >= vegetationActors.size()) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: v >= vegetationActors.size()! v=" << v << ", size=" << vegetationActors.size();
                    } else if (!vegetationActors[v]) {
                        qWarning() << "[MeshWindow::onItemChanged] WARN: vegetationActors[" << v << "] == nullptr!";
                    }
                    vegetationActors[v]->SetVisibility(visible);
                    break;
                }
                ++v;
            }
        }
    }
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    Q_ASSERT(vtkWidget);
    vtkWidget->renderWindow()->Render();
#endif
}

void MeshWindow::addTerrainMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName) {
    qDebug() << "[MeshWindow::addTerrainMesh] called. mesh valid:" << (mesh != nullptr) << ", Punkte:" << (mesh ? mesh->GetNumberOfPoints() : -1) << ", cellName=" << cellName;
    if (!mesh || mesh->GetNumberOfPoints() == 0) return;
    terrainMeshes << mesh;
    auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputData(mesh);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.2, 0.7, 0.2); // grün
    terrainActors << actor;
    renderer->AddActor(actor);
    QListWidgetItem* item = new QListWidgetItem("Terrain " + cellName, meshList);
    item->setCheckState(Qt::Checked);
    item->setData(Qt::UserRole, "terrain");
    renderer->ResetCamera();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    Q_ASSERT(vtkWidget);
    vtkWidget->renderWindow()->Render();
#endif
}

void MeshWindow::addBuildingsMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName) {
    if (!mesh || mesh->GetNumberOfPoints() == 0) return;
    buildingMeshes << mesh;
    auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputData(mesh);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.2, 0.2, 0.8); // blau
    buildingActors << actor;
    renderer->AddActor(actor);
    QListWidgetItem* item = new QListWidgetItem("Buildings " + cellName, meshList);
    item->setCheckState(Qt::Checked);
    item->setData(Qt::UserRole, "buildings");
    renderer->ResetCamera();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    Q_ASSERT(vtkWidget);
    vtkWidget->renderWindow()->Render();
#endif
}

void MeshWindow::addVegetationPoints(vtkSmartPointer<vtkPolyData> points, const QString& cellName) {
    if (!points || points->GetNumberOfPoints() == 0) return;
    vegetationMeshes << points;
    auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputData(points);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(1.0, 0.0, 0.0); // rot
    actor->GetProperty()->SetPointSize(8); // größere Punkte
    actor->SetVisibility(true);
    vegetationActors << actor;
    renderer->AddActor(actor);

    QListWidgetItem* item = new QListWidgetItem("Vegetation " + cellName, meshList);
    item->setCheckState(Qt::Checked);
    item->setData(Qt::UserRole, "vegetation");

    // Kamera auf alle Actoren ausrichten
    renderer->ResetCamera();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    Q_ASSERT(vtkWidget);
    vtkWidget->renderWindow()->Render();
#endif
}

void MeshWindow::addVegetationMesh(vtkSmartPointer<vtkPolyData> mesh, const QString& cellName) {
    if (!mesh || mesh->GetNumberOfPoints() == 0) {
        qDebug() << "[MeshWindow::addVegetationMesh] Keine gültigen Vegetation-Daten empfangen!";
        return;
    }
    
    qDebug() << "[MeshWindow::addVegetationMesh] Vegetation-Daten:" 
             << mesh->GetNumberOfPoints() << "Punkte," 
             << mesh->GetNumberOfCells() << "Zellen,"
             << (mesh->GetPolys() ? mesh->GetPolys()->GetNumberOfCells() : 0) << "Polygone";
    
    vegetationMeshes << mesh;
    
    // Wenn keine Zellen vorhanden sind, versuche Punkte direkt zu visualisieren
    if (mesh->GetNumberOfCells() == 0) {
        qDebug() << "[MeshWindow::addVegetationMesh] Keine Zellen - versuche direkte Punktvisualisierung";
        
        // Direkte Punktvisualisierung ohne vtkVertexGlyphFilter
        auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputData(mesh);
        
        auto actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(0.2, 0.8, 0.2); // Grün für Vegetation
        actor->GetProperty()->SetPointSize(3.0);
        actor->GetProperty()->SetRepresentationToPoints();
        actor->SetVisibility(true);
        
        vegetationActors << actor;
        renderer->AddActor(actor);
        
        // Mesh-Liste aktualisieren (falls vorhanden)
        if (meshList) {
            auto item = new QListWidgetItem(QString("Vegetation: %1 (Points)").arg(cellName));
            item->setCheckState(Qt::Checked);
            meshList->addItem(item);
        }
        
        renderer->GetRenderWindow()->Render();
        qDebug() << "[MeshWindow::addVegetationMesh] Vegetation als Punkte hinzugefügt";
        return;
    }
    
    // Original-Code für Meshes mit Polygonen
    if (!mesh->GetPolys() || mesh->GetPolys()->GetNumberOfCells() == 0) {
        qDebug() << "[MeshWindow::addVegetationMesh] Vegetation-Mesh hat keine gültigen Polys!";
        QMessageBox::warning(this, "Warning", "The vegetation mesh contains no valid polygons. The DBSCAN parameters may not be optimal.");
        return;
    }
    auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->SetInputData(mesh);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(0.8, 0.6, 0.1); // z.B. gelb-braun für Vegetation
    actor->SetVisibility(true);
    actor->GetProperty()->SetOpacity(0.8); // Optional: leicht transparent

    vegetationActors << actor;
    renderer->AddActor(actor);

    QListWidgetItem* item = new QListWidgetItem("Vegetation (Mesh) " + cellName, meshList);
    item->setCheckState(Qt::Checked);
    item->setData(Qt::UserRole, "vegetation");

    renderer->ResetCamera();
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    Q_ASSERT(vtkWidget);
    vtkWidget->renderWindow()->Render();
#endif
}

void MeshWindow::removeSelectedLayer() {
    auto items = meshList->selectedItems();
    for (auto* item : items) {
        QString type = item->data(Qt::UserRole).toString();
        int idx = meshList->row(item);
        qDebug() << "[MeshWindow::removeSelectedLayer] idx=" << idx << ", type=" << type;
        if (type == "terrain") {
            int t = 0;
            for (int i = 0; i < meshList->count(); ++i) {
                if (meshList->item(i)->data(Qt::UserRole).toString() == "terrain") {
                    if (i == idx && t < terrainActors.size()) {
                        terrainActors[t]->SetVisibility(false);
                        renderer->RemoveActor(terrainActors[t]);
                        terrainActors.removeAt(t);
                        terrainMeshes.removeAt(t);
                        break;
                    }
                    ++t;
                }
            }
        } else if (type == "buildings") {
            int b = 0;
            for (int i = 0; i < meshList->count(); ++i) {
                if (meshList->item(i)->data(Qt::UserRole).toString() == "buildings") {
                    if (i == idx && b < buildingActors.size()) {
                        buildingActors[b]->SetVisibility(false);
                        renderer->RemoveActor(buildingActors[b]);
                        buildingActors.removeAt(b);
                        buildingMeshes.removeAt(b);
                        break;
                    }
                    ++b;
                }
            }
        } else if (type == "vegetation") {
            int v = 0;
            for (int i = 0; i < meshList->count(); ++i) {
                if (meshList->item(i)->data(Qt::UserRole).toString() == "vegetation") {
                    if (i == idx && v < vegetationActors.size()) {
                        vegetationActors[v]->SetVisibility(false);
                        renderer->RemoveActor(vegetationActors[v]);
                        vegetationActors.removeAt(v);
                        vegetationMeshes.removeAt(v);
                        break;
                    }
                }
            }
        }
        delete meshList->takeItem(idx);
    }
#ifdef HAVE_QVTKOPENGLNATIVEWIDGET
    vtkWidget->renderWindow()->Render();
#endif
}

QStringList MeshWindow::getCellNames() const {
    QStringList cells;
    for (int i = 0; i < meshList->count(); ++i) {
        auto* item = meshList->item(i);
        if (item->checkState() == Qt::Checked || item->isSelected()) { // Sichtbar oder ausgewählt
            cells << item->text();
        }
    }
    return cells;
}

QList<vtkSmartPointer<vtkPolyData>> MeshWindow::getSelectedMeshes() const {
    QList<vtkSmartPointer<vtkPolyData>> meshes;
    int t = 0, b = 0, v = 0;
    qDebug() << "[MeshWindow::getSelectedMeshes] meshList count:" << meshList->count();
    qDebug() << "[MeshWindow::getSelectedMeshes] terrainMeshes.size()=" << terrainMeshes.size()
             << ", buildingMeshes.size()=" << buildingMeshes.size()
             << ", vegetationMeshes.size()=" << vegetationMeshes.size();
    for (int i = 0; i < meshList->count(); ++i) {
        auto* item = meshList->item(i);
        QString type = item->data(Qt::UserRole).toString();
        if (type.isEmpty()) {
            qWarning() << "[MeshWindow::getSelectedMeshes] WARN: Leerer Typ für Listeneintrag" << i << "-> wird ignoriert!";
            continue;
        }
        bool selected = (item->checkState() == Qt::Checked || item->isSelected());
        qDebug() << "[MeshWindow::getSelectedMeshes]  Item" << i << ": type=" << type << ", selected=" << selected;
        if (selected) {
            if (type == "terrain") {
                if (t < terrainMeshes.size()) {
                    meshes << terrainMeshes[t];
                    qDebug() << "[MeshWindow::getSelectedMeshes]    -> terrainMeshes[" << t << "] Punkte:" << (terrainMeshes[t] ? terrainMeshes[t]->GetNumberOfPoints() : -1);
                } else {
                    qWarning() << "[MeshWindow::getSelectedMeshes] WARN: Kein passender terrainMesh für Listeneintrag " << i << " (t=" << t << ")";
                }
            } else if (type == "buildings") {
                if (b < buildingMeshes.size()) {
                    meshes << buildingMeshes[b];
                    qDebug() << "[MeshWindow::getSelectedMeshes]    -> buildingMeshes[" << b << "] Punkte:" << (buildingMeshes[b] ? buildingMeshes[b]->GetNumberOfPoints() : -1);
                } else {
                    qWarning() << "[MeshWindow::getSelectedMeshes] WARN: Kein passender buildingMesh für Listeneintrag " << i << " (b=" << b << ")";
                }
            } else if (type == "vegetation") {
                if (v < vegetationMeshes.size()) {
                    meshes << vegetationMeshes[v];
                    qDebug() << "[MeshWindow::getSelectedMeshes]    -> vegetationMeshes[" << v << "] Punkte:" << (vegetationMeshes[v] ? vegetationMeshes[v]->GetNumberOfPoints() : -1);
                } else {
                    qWarning() << "[MeshWindow::getSelectedMeshes] WARN: Kein passender vegetationMesh für Listeneintrag " << i << " (v=" << v << ")";
                }
            }
        }
        // Zähler erhöhen, damit die Zuordnung zu den Mesh-Listen stimmt
        if (type == "terrain") ++t;
        else if (type == "buildings") ++b;
        else if (type == "vegetation") ++v;
    }
    qDebug() << "[MeshWindow::getSelectedMeshes] Rückgabe-Liste size:" << meshes.size();
    for (int i = 0; i < meshes.size(); ++i) {
        auto mesh = meshes[i];
        if (!mesh) {
            qWarning() << "[MeshWindow::getSelectedMeshes] Rückgabe: mesh[" << i << "] == nullptr!";
            continue;
        }
        qDebug() << "[MeshWindow::getSelectedMeshes] Rückgabe: mesh[" << i << "] ptr=" << mesh.GetPointer() << ", refCount=" << mesh->GetReferenceCount() << ", npts=" << mesh->GetNumberOfPoints();
    }
    return meshes;
}

QString MeshWindow::getWindowTitle() const {
    return windowTitle();
}

void MeshWindow::cleanupMeshList() {
    qDebug() << "[MeshWindow::cleanupMeshList] Vorher: meshList count:" << meshList->count();
    int removed = 0;
    for (int i = meshList->count() - 1; i >= 0; --i) {
        auto* item = meshList->item(i);
        QString type = item->data(Qt::UserRole).toString();
        if (type.isEmpty() || item->text().trimmed().isEmpty()) {
            qWarning() << "[MeshWindow::cleanupMeshList] Entferne ungültigen Listeneintrag" << i << ": text='" << item->text() << "', type='" << type << "'";
            delete meshList->takeItem(i);
            ++removed;
        }
    }
    qDebug() << "[MeshWindow::cleanupMeshList] Nachher: meshList count:" << meshList->count() << ", entfernt:" << removed;
}

void MeshWindow::setCellName(const QString& name) {
    cellName = name;
}

