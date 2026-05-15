#include "DownloadDialog.h"
#include <QMetaObject>

DownloadDialog::DownloadDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Download in progress...");
    setMinimumSize(400, 300);
    QVBoxLayout* layout = new QVBoxLayout(this);
    listWidget = new QListWidget(this);
    layout->addWidget(listWidget);

    progressBar = new QProgressBar(this);
    progressBar->setMinimum(0);
    progressBar->setValue(0);
    layout->addWidget(progressBar);

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    cancelButton = new QPushButton("Cancel", this);
    closeButton = new QPushButton("Close", this);
    closeButton->setEnabled(false);
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(closeButton);
    layout->addLayout(buttonLayout);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, [this]() {
        cancelled = true;
        emit cancelRequested();
    });
}

DownloadDialog::~DownloadDialog() {
    //qDebug() << "DownloadDialog wurde zerstört!";
}

void DownloadDialog::addFile(const QString& file) {
    listWidget->addItem(file);
}

void DownloadDialog::enableClose() {
    closeButton->setEnabled(true);
    cancelButton->setEnabled(false);
}

void DownloadDialog::setProgress(int value, int max) {
    // Schedule UI updates to main thread
    QMetaObject::invokeMethod(this, [this, value, max]() {
        progressBar->setMaximum(max);
        progressBar->setValue(value);
        qDebug() << "[DownloadDialog] Progress update:" << value << "/" << max;
        
        // Enable close button when finished
        if (value >= max) {
            enableClose();
        }
    }, Qt::QueuedConnection);
}

bool DownloadDialog::isCancelled() const { return cancelled; }