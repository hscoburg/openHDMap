#pragma once

#include <QDialog>
#include <QString>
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
#include <QDialogButtonBox> // <-- Diese Zeile hinzufügen!
#include <QComboBox>

class QCheckBox;
class QDoubleSpinBox;
class QSpinBox;
class QLineEdit;
class QPushButton;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);

    void setWorkingDir(const QString& dir);
    QString getWorkingDir() const;

    // Getter für Export-Einstellungen
    QString getExportType() const;
    QString getExportFormat() const;
    double getVoxelSize() const;

public slots:
    void accept() override;

private slots:
    void chooseWorkingDir();

private:
    QLineEdit* workingDirEdit;
    QPushButton* workingDirButton;
    QCheckBox* dbscanCheckBox;
    QDoubleSpinBox* epsSpinBox;
    QSpinBox* minPointsSpinBox;
    QSpinBox* batchSizeSpinBox;
    QSpinBox* threadCountSpinBox;

    QDoubleSpinBox* delaunayAlphaSpinBox;
    QDoubleSpinBox* delaunayToleranceSpinBox;
    QDoubleSpinBox* delaunayOffsetSpinBox;
    QCheckBox* delaunayBoundingCheckBox;

    QLineEdit* classEdit;
    QSpinBox* minReturnsSpinBox;
    QSpinBox* maxReturnsSpinBox;
    QSpinBox* minIntensitySpinBox;
    QSpinBox* maxIntensitySpinBox;

    // NEU: Export-Einstellungen
    QComboBox* exportTypeBox;
    QComboBox* formatBox;
    QDoubleSpinBox* voxelSizeSpin;
};