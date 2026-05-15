#pragma once
#include <QDialog>
#include <QListWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QProgressBar>
#include <QDebug>

class DownloadDialog : public QDialog {
    Q_OBJECT
public:
    explicit DownloadDialog(QWidget* parent = nullptr);
    virtual ~DownloadDialog();

    void addFile(const QString& file);
    void enableClose();
    void setProgress(int value, int max);
    bool isCancelled() const;

signals:
    void cancelRequested();

private:
    QListWidget* listWidget;
    QPushButton* closeButton;
    QPushButton* cancelButton;
    QProgressBar* progressBar;
    bool cancelled = false;
};