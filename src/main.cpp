#include <QApplication>
#include <QMainWindow>
#include "gui/MainWindow.h"
#include "utils/SettingsDefaults.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    
    // Initialisiere Qt Ressourcen
    Q_INIT_RESOURCE(resources);
    
    // Setze Organisation und Anwendungsname für QSettings
    QApplication::setOrganizationName("openHDMap");
    QApplication::setApplicationName("openHDMap");
    SettingsDefaults::ensureGlobalDefaults();

    MainWindow mainWindow;
    mainWindow.show();

    return app.exec();
}