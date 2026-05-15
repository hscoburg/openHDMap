#include "ExportDialog.h"
#include "SettingsDefaults.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QDialogButtonBox>
#include <QPluginLoader>
#include <QDir>
#include <QSettings>
#include <QCoreApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QFileDialog>
#include "../plugins/ExportPlugin/IExportPlugin.h"
#include "../plugins/ExportPlugin/PointCloudExportPlugin.h"
#include "../plugins/ExportPlugin/MeshExportPlugin.h"
#include "gui/MeshWindow.h"
#include <QApplication>

ExportDialog::ExportDialog(QWidget* parent)
    : QDialog(parent)
{
    qDebug() << "[ExportDialog::ExportDialog] Konstruktor aufgerufen";
    setWindowTitle("Export");
    setAttribute(Qt::WA_DeleteOnClose, false); // Dialog nicht automatisch löschen!
    auto* mainLayout = new QVBoxLayout(this);

    // Cell display (optional)
    auto* cellLabel = new QLabel(this);
    mainLayout->addWidget(cellLabel);

    // Export settings
    auto* exportLayout = new QFormLayout();
    mainLayout->addLayout(exportLayout);

    // Plugin selection
    pluginBox = new QComboBox(this);
    exportLayout->addRow(new QLabel("Export plugin:"), pluginBox);
    connect(pluginBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ExportDialog::onPluginChanged);

    // Central format selection
    formatBox = new QComboBox(this);
    exportLayout->addRow(new QLabel("File format:"), formatBox);
    connect(formatBox, &QComboBox::currentTextChanged, this, [this](const QString&){ /* ggf. weitere Logik */ });

    // Export directory selection
    exportDirEdit = new QLineEdit(this);
    exportDirEdit->setReadOnly(true);
    QSettings settings = SettingsDefaults::userSettings();
    const QString baseDir = settings.value(SettingsDefaults::Keys::WorkingDir,
                                           SettingsDefaults::defaultWorkingDir()).toString();
    QString defaultDir = QDir(baseDir).filePath("export");
    exportDirEdit->setText(defaultDir);
    auto* dirBtn = new QPushButton("Choose target directory", this);
    connect(dirBtn, &QPushButton::clicked, this, [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, "Choose export target directory", exportDirEdit->text());
        if (!dir.isEmpty()) exportDirEdit->setText(dir);
    });
    exportLayout->addRow(new QLabel("Export target directory:"), exportDirEdit);
    exportLayout->addRow("", dirBtn);

    // Settings widget placeholder
    currentSettingsWidget = nullptr;

    // Dialog buttons
    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    mainLayout->addWidget(buttonBox);
    connect(buttonBox->button(QDialogButtonBox::Ok), &QPushButton::clicked, this, &ExportDialog::onAcceptClicked);
    connect(buttonBox->button(QDialogButtonBox::Cancel), &QPushButton::clicked, this, &ExportDialog::reject);
}

ExportDialog::~ExportDialog() {
    qDebug() << "[ExportDialog] Destruktor aufgerufen! exportLayers.size()=" << exportLayers.size() << ", currentPlugin ptr:" << currentPlugin;
}

void ExportDialog::setAvailablePlugins(const QList<IExportPlugin*>& plugins) {
    availablePlugins = plugins;
    pluginBox->clear();

    QSettings settings = SettingsDefaults::userSettings();
    preferredPluginName = settings.value(SettingsDefaults::Keys::ExportDefaultPlugin,
                                         QStringLiteral("Mesh Export")).toString();
    preferredFormat = settings.value(SettingsDefaults::Keys::ExportDefaultFormat,
                                     QStringLiteral("OBJ")).toString();
    defaultFormatApplied = false;

    for (auto* plugin : availablePlugins) {
        pluginBox->addItem(plugin->pluginName());
    }
    if (!availablePlugins.isEmpty()) {
        int index = pluginBox->findText(preferredPluginName, Qt::MatchFixedString);
        if (index < 0) {
            index = 0;
            preferredPluginName = availablePlugins.first()->pluginName();
        }
        pluginBox->setCurrentIndex(index);
    }
}

void ExportDialog::setBatchMeshWindows(const QList<MeshWindow*>& meshWindows) {
    batchMeshWindows = meshWindows;
    batchMode = !batchMeshWindows.isEmpty();
}

void ExportDialog::onPluginChanged(int idx) {
    qDebug() << "[ExportDialog::onPluginChanged] idx=" << idx;
    if (currentSettingsWidget) {
        // Entferne das alte Widget aus dem Layout
        layout()->removeWidget(currentSettingsWidget);
        delete currentSettingsWidget;
        currentSettingsWidget = nullptr;
    }
    if (idx < 0 || idx >= availablePlugins.size()) return;
    currentPlugin = availablePlugins[idx];
    qDebug() << "[ExportDialog::onPluginChanged] currentPlugin=" << currentPlugin->pluginName();

    // Settings-Widget anzeigen
    qDebug() << "[ExportDialog::onPluginChanged] Rufe settingsWidget() auf ...";
    QWidget* settings = nullptr;
    try {
        settings = currentPlugin->settingsWidget(this);
    } catch (...) {
        qWarning() << "[ExportDialog::onPluginChanged] Exception in settingsWidget()!";
        settings = nullptr;
    }
    if (settings) {
        qDebug() << "[ExportDialog::onPluginChanged] settingsWidget() erfolgreich.";
        // Füge das Widget direkt vor den Buttons ein
        QVBoxLayout* mainLayout = qobject_cast<QVBoxLayout*>(layout());
        if (mainLayout) {
            int buttonIdx = mainLayout->count() - 1;
            mainLayout->insertWidget(buttonIdx, settings);
        } else {
            layout()->addWidget(settings);
        }
        currentSettingsWidget = settings;
        // Fenstergröße automatisch anpassen
        adjustSize();
    }

    // Load plugin settings
    QSettings s = SettingsDefaults::userSettings();
    loadPluginSettings(currentPlugin);

    // Update central format selection
    formatBox->clear();
    if (currentPlugin) {
        const QStringList formats = currentPlugin->supportedFormats();
        formatBox->addItems(formats);
        int targetIndex = 0;
        if (!defaultFormatApplied && currentPlugin->pluginName() == preferredPluginName) {
            const int preferredIdx = formatBox->findText(preferredFormat, Qt::MatchFixedString);
            if (preferredIdx >= 0) {
                targetIndex = preferredIdx;
            }
            defaultFormatApplied = true;
        }
        if (formatBox->count() > 0) {
            formatBox->setCurrentIndex(targetIndex);
        }
    }
}

void ExportDialog::loadPluginSettings(IExportPlugin* plugin) {
    QSettings s = SettingsDefaults::userSettings();
    plugin->loadSettings(s);
}

void ExportDialog::savePluginSettings(IExportPlugin* plugin) {
    QSettings s = SettingsDefaults::userSettings();
    plugin->saveSettings(s);
}

void ExportDialog::setCellNames(const QStringList& cells) {
    qDebug() << "[ExportDialog::setCellNames] called. cells=" << cells;
    cellNames = cells;
    // Optional: Anzeige aktualisieren
    // Beispiel: findChild<QLabel*>()->setText("Zellen: " + cells.join(", "));
}

QStringList ExportDialog::getCellNames() const {
    return cellNames;
}

void ExportDialog::setLayers(const QList<vtkSmartPointer<vtkPolyData>>& layers) {
    exportLayers = layers;
}

void ExportDialog::setCellName(const QString& cellName) {
    exportCellName = cellName;
}

bool ExportDialog::exportWasSuccessful() const {
    return exportSuccess;
}

void ExportDialog::onAcceptClicked() {
    if (!currentPlugin) {
        QMessageBox::warning(this, "Export", "Please select an export plugin.");
        return;
    }

    savePluginSettings(currentPlugin);

    QVariantMap options;
    const QString format = formatBox->currentText();
    if (!format.isEmpty()) {
        options.insert("format", format);
    }

    const QString pluginName = currentPlugin->pluginName();
    QSettings settings = SettingsDefaults::userSettings();
    if (pluginName.contains("PointCloud", Qt::CaseInsensitive)) {
        const double voxelSize = settings.value(SettingsDefaults::Keys::PointCloudVoxelSize,
                                                SettingsDefaults::PointCloudExport::voxelSize()).toDouble();
        const bool surfaceSampling = settings.value(SettingsDefaults::Keys::PointCloudSurfaceSampling,
                                                    SettingsDefaults::PointCloudExport::surfaceSamplingEnabled()).toBool();
        options.insert("voxelSize", voxelSize);
        options.insert("surfaceSampling", surfaceSampling);
    }

    options.insert("targetDir", exportDirEdit->text());

    settings.setValue(SettingsDefaults::Keys::ExportDefaultPlugin, pluginName);
    if (!format.isEmpty()) {
        settings.setValue(SettingsDefaults::Keys::ExportDefaultFormat, format);
    }

    if (batchMode && !batchMeshWindows.isEmpty()) {
        emit batchExportRequested(currentPlugin, batchMeshWindows, options);
        close();
        return;
    }

    if (exportLayers.isEmpty() || exportCellName.isEmpty()) {
        QMessageBox::warning(this, "Export", "No layers or cell ID were provided for export.");
        return;
    }

    bool hasValidMesh = false;
    for (const auto& mesh : exportLayers) {
        if (mesh && mesh->GetNumberOfPoints() > 0) {
            hasValidMesh = true;
            break;
        }
    }
    if (!hasValidMesh) {
        QMessageBox::warning(this, "Export", "All layers are empty or invalid.");
        return;
    }

    emit exportRequested(currentPlugin, exportLayers, exportCellName, options);
    exportSuccess = false;
    close();
}