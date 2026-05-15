#include "utils/SettingsDialog.h"
#include "utils/SettingsDefaults.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFileDialog>
#include <QSettings>
#include <QComboBox>
#include <QFormLayout>

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("Settings");
    auto* mainLayout = new QVBoxLayout(this);
    QSettings settings = SettingsDefaults::userSettings();
    SettingsDefaults::ensureDefaults(settings);

    // Working directory
    auto* dirLayout = new QHBoxLayout();
    dirLayout->addWidget(new QLabel("Working directory:"));
    workingDirEdit = new QLineEdit(this);
    dirLayout->addWidget(workingDirEdit);
    workingDirButton = new QPushButton("...", this);
    dirLayout->addWidget(workingDirButton);
    mainLayout->addLayout(dirLayout);
    connect(workingDirButton, &QPushButton::clicked, this, &SettingsDialog::chooseWorkingDir);

    // DBSCAN options - enabled by default
    dbscanCheckBox = new QCheckBox("Vegetation: use DBSCAN surface filter", this);
    dbscanCheckBox->setChecked(settings.value(SettingsDefaults::Keys::VegetationDbscanEnabled,
                                              SettingsDefaults::Vegetation::dbscanEnabled()).toBool());
    mainLayout->addWidget(dbscanCheckBox);

    auto* epsLayout = new QHBoxLayout();
    epsLayout->addWidget(new QLabel("DBSCAN eps:"));
    epsSpinBox = new QDoubleSpinBox(this);
    epsSpinBox->setRange(0.1, 100.0);
    epsSpinBox->setSingleStep(0.1);
    epsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDbscanEps,
                                        SettingsDefaults::Vegetation::dbscanEps()).toDouble());
    epsLayout->addWidget(epsSpinBox);
    mainLayout->addLayout(epsLayout);

    auto* minPointsLayout = new QHBoxLayout();
    minPointsLayout->addWidget(new QLabel("DBSCAN min_points:"));
    minPointsSpinBox = new QSpinBox(this);
    minPointsSpinBox->setRange(1, 100);
    minPointsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDbscanMinPoints,
                                              SettingsDefaults::Vegetation::dbscanMinPoints()).toInt());
    minPointsLayout->addWidget(minPointsSpinBox);
    mainLayout->addLayout(minPointsLayout);

    // Terrain batch size
    auto* batchSizeLayout = new QHBoxLayout();
    batchSizeLayout->addWidget(new QLabel("Terrain batch size:"));
    batchSizeSpinBox = new QSpinBox(this);
    batchSizeSpinBox->setRange(1, 100);
    batchSizeSpinBox->setValue(settings.value(SettingsDefaults::Keys::TerrainBatchSize,
                                              SettingsDefaults::Terrain::batchSize()).toInt());
    batchSizeSpinBox->setToolTip("Number of terrain tiles processed in parallel (default: 20)");
    batchSizeLayout->addWidget(batchSizeSpinBox);
    mainLayout->addLayout(batchSizeLayout);

    // WorkerPool thread count
    auto* threadCountLayout = new QHBoxLayout();
    threadCountLayout->addWidget(new QLabel("WorkerPool threads:"));
    threadCountSpinBox = new QSpinBox(this);
    threadCountSpinBox->setRange(1, 64);
    threadCountSpinBox->setValue(settings.value(SettingsDefaults::Keys::WorkerPoolMaxThreads,
                                                SettingsDefaults::WorkerPool::maxThreads()).toInt());
    threadCountSpinBox->setToolTip("Maximum number of parallel processing threads (default: 16)");
    threadCountLayout->addWidget(threadCountSpinBox);
    mainLayout->addLayout(threadCountLayout);

    // Delaunay3D settings
    auto* delaunayLabel = new QLabel("Delaunay3D settings", this);
    mainLayout->addWidget(delaunayLabel);

    auto* delaunayAlphaLayout = new QHBoxLayout();
    delaunayAlphaLayout->addWidget(new QLabel("Delaunay Alpha:"));
    delaunayAlphaSpinBox = new QDoubleSpinBox(this);
    delaunayAlphaSpinBox->setRange(0.0, 100.0);
    delaunayAlphaSpinBox->setDecimals(3);
    delaunayAlphaSpinBox->setSingleStep(0.1);
    delaunayAlphaSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDelaunayAlpha,
                                                  SettingsDefaults::Vegetation::delaunayAlpha()).toDouble());
    delaunayAlphaLayout->addWidget(delaunayAlphaSpinBox);
    mainLayout->addLayout(delaunayAlphaLayout);

    auto* delaunayToleranceLayout = new QHBoxLayout();
    delaunayToleranceLayout->addWidget(new QLabel("Delaunay Tolerance:"));
    delaunayToleranceSpinBox = new QDoubleSpinBox(this);
    delaunayToleranceSpinBox->setRange(0.0, 1.0);
    delaunayToleranceSpinBox->setDecimals(4);
    delaunayToleranceSpinBox->setSingleStep(0.001);
    delaunayToleranceSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDelaunayTolerance,
                                                      SettingsDefaults::Vegetation::delaunayTolerance()).toDouble());
    delaunayToleranceLayout->addWidget(delaunayToleranceSpinBox);
    mainLayout->addLayout(delaunayToleranceLayout);

    auto* delaunayOffsetLayout = new QHBoxLayout();
    delaunayOffsetLayout->addWidget(new QLabel("Delaunay Offset:"));
    delaunayOffsetSpinBox = new QDoubleSpinBox(this);
    delaunayOffsetSpinBox->setRange(0.0, 10.0);
    delaunayOffsetSpinBox->setDecimals(2);
    delaunayOffsetSpinBox->setSingleStep(0.1);
    delaunayOffsetSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDelaunayOffset,
                                                   SettingsDefaults::Vegetation::delaunayOffset()).toDouble());
    delaunayOffsetLayout->addWidget(delaunayOffsetSpinBox);
    mainLayout->addLayout(delaunayOffsetLayout);

    // Vegetation filters
    auto* vegFilterLabel = new QLabel("Vegetation filters", this);
    mainLayout->addWidget(vegFilterLabel);

    // Classification
    auto* classLayout = new QHBoxLayout();
    classLayout->addWidget(new QLabel("Classification (e.g. 20,22):"));
    classEdit = new QLineEdit(this);
    classEdit->setText(settings.value(SettingsDefaults::Keys::VegetationClassification,
                                      SettingsDefaults::Vegetation::classification()).toString());
    classLayout->addWidget(classEdit);
    mainLayout->addLayout(classLayout);

    // min/max Returns
    auto* returnsLayout = new QHBoxLayout();
    returnsLayout->addWidget(new QLabel("Min Returns:"));
    minReturnsSpinBox = new QSpinBox(this);
    minReturnsSpinBox->setRange(1, 10);
    minReturnsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationMinReturns,
                                               SettingsDefaults::Vegetation::minReturns()).toInt());
    returnsLayout->addWidget(minReturnsSpinBox);

    returnsLayout->addWidget(new QLabel("Max Returns:"));
    maxReturnsSpinBox = new QSpinBox(this);
    maxReturnsSpinBox->setRange(1, 10);
    maxReturnsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationMaxReturns,
                                               SettingsDefaults::Vegetation::maxReturns()).toInt());
    returnsLayout->addWidget(maxReturnsSpinBox);
    mainLayout->addLayout(returnsLayout);

    // min/max Intensity
    auto* intensityLayout = new QHBoxLayout();
    intensityLayout->addWidget(new QLabel("Min Intensity:"));
    minIntensitySpinBox = new QSpinBox(this);
    minIntensitySpinBox->setRange(0, 10000);
    minIntensitySpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationMinIntensity,
                                                 SettingsDefaults::Vegetation::minIntensity()).toInt());
    intensityLayout->addWidget(minIntensitySpinBox);

    intensityLayout->addWidget(new QLabel("Max Intensity:"));
    maxIntensitySpinBox = new QSpinBox(this);
    maxIntensitySpinBox->setRange(0, 100000);
    maxIntensitySpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationMaxIntensity,
                                                 SettingsDefaults::Vegetation::maxIntensity()).toInt());
    intensityLayout->addWidget(maxIntensitySpinBox);
    mainLayout->addLayout(intensityLayout);

    // Export settings
    auto* exportLayout = new QFormLayout();
    mainLayout->addLayout(exportLayout);

    // Export type
    exportTypeBox = new QComboBox(this);
    exportTypeBox->addItem(tr("Mesh Export"), QStringLiteral("Mesh Export"));
    exportTypeBox->addItem(tr("PointCloud Export"), QStringLiteral("PointCloud Export"));
    exportLayout->addRow(new QLabel(tr("Export type:")), exportTypeBox);

    // File format
    formatBox = new QComboBox(this);
    formatBox->addItem(QStringLiteral("OBJ"));
    formatBox->addItem(QStringLiteral("STL"));
    formatBox->addItem(QStringLiteral("PLY"));
    formatBox->addItem(QStringLiteral("LAS"));
    formatBox->addItem(QStringLiteral("XYZ"));
    exportLayout->addRow(new QLabel(tr("File format:")), formatBox);

    // Voxel size (point cloud only)
    voxelSizeSpin = new QDoubleSpinBox(this);
    voxelSizeSpin->setRange(0.01, 100.0);
    voxelSizeSpin->setValue(SettingsDefaults::PointCloudExport::voxelSize());
    exportLayout->addRow(new QLabel("Voxel size:"), voxelSizeSpin);

    // Visibility depends on export type
    connect(exportTypeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx){
        const QVariant data = exportTypeBox->itemData(idx);
        const bool isPointCloud = data.toString().contains(QStringLiteral("PointCloud"), Qt::CaseInsensitive);
        voxelSizeSpin->setVisible(isPointCloud);
    });

    // Load values from settings
    workingDirEdit->setText(settings.value(SettingsDefaults::Keys::WorkingDir,
                                           SettingsDefaults::defaultWorkingDir()).toString());
    dbscanCheckBox->setChecked(settings.value(SettingsDefaults::Keys::VegetationDbscanEnabled,
                                              SettingsDefaults::Vegetation::dbscanEnabled()).toBool());
    epsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDbscanEps,
                                        SettingsDefaults::Vegetation::dbscanEps()).toDouble());
    minPointsSpinBox->setValue(settings.value(SettingsDefaults::Keys::VegetationDbscanMinPoints,
                                              SettingsDefaults::Vegetation::dbscanMinPoints()).toInt());
    voxelSizeSpin->setValue(settings.value(SettingsDefaults::Keys::PointCloudVoxelSize,
                                           SettingsDefaults::PointCloudExport::voxelSize()).toDouble());

    const QString defaultExportPlugin = settings.value(SettingsDefaults::Keys::ExportDefaultPlugin,
                                                       QStringLiteral("Mesh Export")).toString();
    int pluginIdx = exportTypeBox->findData(defaultExportPlugin);
    if (pluginIdx < 0) {
        pluginIdx = exportTypeBox->findText(defaultExportPlugin, Qt::MatchFixedString);
    }
    if (pluginIdx >= 0) {
        exportTypeBox->setCurrentIndex(pluginIdx);
    }

    const QString defaultExportFormat = settings.value(SettingsDefaults::Keys::ExportDefaultFormat,
                                                       QStringLiteral("OBJ")).toString();
    int formatIdx = formatBox->findText(defaultExportFormat, Qt::MatchFixedString);
    if (formatIdx >= 0) {
        formatBox->setCurrentIndex(formatIdx);
    }

    const bool isPointCloud = exportTypeBox->currentData().toString().contains(QStringLiteral("PointCloud"), Qt::CaseInsensitive);
    voxelSizeSpin->setVisible(isPointCloud);

    // OK/Cancel
    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    mainLayout->addWidget(buttonBox);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
}

void SettingsDialog::chooseWorkingDir() {
    QString dir = QFileDialog::getExistingDirectory(this, "Choose working directory", workingDirEdit->text());
    if (!dir.isEmpty())
        workingDirEdit->setText(dir);
}

void SettingsDialog::setWorkingDir(const QString& dir) {
    workingDirEdit->setText(dir);
}

QString SettingsDialog::getWorkingDir() const {
    return workingDirEdit->text();
}

QString SettingsDialog::getExportType() const {
    return exportTypeBox->currentText();
}

QString SettingsDialog::getExportFormat() const {
    return formatBox->currentText();
}

double SettingsDialog::getVoxelSize() const {
    return voxelSizeSpin->value();
}

void SettingsDialog::accept() {
    QSettings settings = SettingsDefaults::userSettings();
    settings.setValue(SettingsDefaults::Keys::WorkingDir, workingDirEdit->text());
    settings.setValue(SettingsDefaults::Keys::VegetationDbscanEnabled, dbscanCheckBox->isChecked());
    settings.setValue(SettingsDefaults::Keys::VegetationDbscanEps, epsSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationDbscanMinPoints, minPointsSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::TerrainBatchSize, batchSizeSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::WorkerPoolMaxThreads, threadCountSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationDelaunayAlpha, delaunayAlphaSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationDelaunayTolerance, delaunayToleranceSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationDelaunayOffset, delaunayOffsetSpinBox->value());

    // Neue Filter speichern
    settings.setValue(SettingsDefaults::Keys::VegetationClassification, classEdit->text());
    settings.setValue(SettingsDefaults::Keys::VegetationMinReturns, minReturnsSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationMaxReturns, maxReturnsSpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationMinIntensity, minIntensitySpinBox->value());
    settings.setValue(SettingsDefaults::Keys::VegetationMaxIntensity, maxIntensitySpinBox->value());
    settings.setValue(SettingsDefaults::Keys::PointCloudVoxelSize, voxelSizeSpin->value());
    settings.setValue(SettingsDefaults::Keys::ExportDefaultPlugin,
                      exportTypeBox->currentData().toString());
    settings.setValue(SettingsDefaults::Keys::ExportDefaultFormat, formatBox->currentText());

    QDialog::accept();
}