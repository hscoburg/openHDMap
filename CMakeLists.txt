cmake_minimum_required(VERSION 3.10)

# Coverage-Option
option(COVERAGE "Enable coverage flags" OFF)
if(COVERAGE)
    message(STATUS "Building with coverage flags")
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-g -O0 --coverage)
        add_link_options(--coverage)
    endif()
endif()

project(openHDMap VERSION 0.1)

set(OPENHDMAP_VERSION "${PROJECT_VERSION}")

set(CMAKE_CXX_STANDARD 17)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt Bibliotheken finden
find_package(Qt5 COMPONENTS Core Widgets Network Gui REQUIRED)
find_package(Qt5 COMPONENTS WebEngineWidgets REQUIRED)
find_package(Qt5 COMPONENTS WebChannel REQUIRED)
find_package(Qt5 COMPONENTS Concurrent REQUIRED)

# PROJ detection: erst modern, dann fallback für ältere Systeme
find_package(PROJ QUIET)
if(NOT PROJ_FOUND)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PROJ IMPORTED_TARGET proj)
    if(NOT PROJ_FOUND)
        message(FATAL_ERROR "PROJ nicht gefunden!")
    endif()
    set(PROJ_INCLUDE_DIRS ${PROJ_INCLUDE_DIRS})
    set(PROJ_LIBRARIES ${PROJ_LIBRARIES})
else()
    set(PROJ_INCLUDE_DIRS ${PROJ_INCLUDE_DIRS} ${PROJ_INCLUDE_DIR})
    set(PROJ_LIBRARIES PROJ::proj)
endif()

# VTK, GDAL, PDAL finden
find_package(VTK REQUIRED)
find_package(GDAL REQUIRED)
find_package(PDAL REQUIRED)
find_package(OpenMP REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(OpenGL REQUIRED)

# Find mlpack using pkg-config since it doesn't provide CMake config
find_package(PkgConfig REQUIRED)
pkg_check_modules(MLPACK REQUIRED mlpack)

# Check mlpack version to determine API compatibility
execute_process(COMMAND pkg-config --modversion mlpack
    OUTPUT_VARIABLE MLPACK_VERSION_STRING
    OUTPUT_STRIP_TRAILING_WHITESPACE)
    
message(STATUS "Found mlpack version: ${MLPACK_VERSION_STRING}")

# If mlpack version is < 4.0, use old API
if(MLPACK_VERSION_STRING VERSION_LESS "4.0")
    add_definitions(-DMLPACK_DBSCAN_OLD)
    message(STATUS "Using old mlpack DBSCAN API (version < 4.0)")
else()
    message(STATUS "Using new mlpack DBSCAN API (version >= 4.0)")
endif()

# VTK-Qt-Widget detection: Nur für Ubuntu 22.04 (VTK7)
if(VTK_VERSION VERSION_LESS 8)
    # Nur unter Ubuntu 22.04: QVTKOpenGLNativeWidget.h ist in libvtk7-qt-dev
    set(HAVE_QVTKOPENGLNATIVEWIDGET TRUE)
    add_definitions(-DHAVE_QVTKOPENGLNATIVEWIDGET)
else()
    # Unter Ubuntu 24.04: Header nicht vorhanden, ggf. alternativen Code verwenden
    set(HAVE_QVTKOPENGLNATIVEWIDGET TRUE)
    add_definitions(-DHAVE_QVTKOPENGLNATIVEWIDGET)
endif()



message(STATUS "PDAL_INCLUDE_DIRS: ${PDAL_INCLUDE_DIRS}")
message(STATUS "PDAL_LIBRARIES: ${PDAL_LIBRARIES}")

# Include-Verzeichnisse
include_directories(
    src
    src/gui
    src/core
    src/plugins
    src/utils
    /usr/include/x86_64-linux-gnu/qt5/QtWebEngineWidgets
    /usr/include/x86_64-linux-gnu/qt5/QtWebChannel
    ${GDAL_INCLUDE_DIR}
    ${PDAL_INCLUDE_DIRS}
    ${MLPACK_INCLUDE_DIRS}
    ${EIGEN3_INCLUDE_DIR}
    ${VTK_INCLUDE_DIRS}
    ${Qt5Core_INCLUDE_DIRS}
    ${PROJ_INCLUDE_DIRS}
)

# Quellen für die gemeinsame Bibliothek (ohne Export-Plugins)
set(SOURCES
    src/gui/MainWindow.cpp
    src/gui/MeshWindow.cpp
    src/gui/JobMonitorWidget.cpp
    src/utils/SettingsDialog.cpp
    src/utils/SettingsDefaults.cpp
    src/utils/Bridge.cpp
    src/utils/DownloadDialog.cpp
    src/utils/ExportDialog.cpp
    src/core/point_utils.cpp
    src/core/dbscan_utils.cpp
    src/core/mesh_utils.cpp
    src/core/parse_functions.cpp
    src/core/WorkerPool.cpp
    src/core/ExportPluginHandler.cpp
    src/plugins/DownloadPlugin/OpenDataBayernDownloader.cpp
    src/plugins/DownloadPlugin/DownloadPluginManager.cpp
    src/plugins/DownloadPlugin/IDownloadPlugin.cpp
)

add_library(openHDMapLib STATIC ${SOURCES})

target_link_libraries(openHDMapLib
    PRIVATE
        ${GDAL_LIBRARY}
        ${PDAL_LIBRARIES}
        ${VTK_LIBRARIES}
        Qt5::Widgets
        Qt5::Network
        Qt5::Gui
        Qt5::Concurrent
        armadillo
        ${MLPACK_LIBRARIES}
        boost_serialization
        OpenMP::OpenMP_CXX
)

target_include_directories(openHDMapLib PUBLIC /usr/local/include ${VTK_INCLUDE_DIRS} ${PROJ_INCLUDE_DIRS} ${MLPACK_INCLUDE_DIRS})

# Header-Dateien für MOC-Verarbeitung
set(HEADERS
    src/gui/MainWindow.h
    src/utils/Bridge.h
    src/utils/DownloadDialog.h
    src/utils/SettingsDialog.h
    src/gui/MeshWindow.h
    src/gui/JobMonitorWidget.h
    src/plugins/DownloadPlugin/OpenDataBayernDownloader.h
    src/utils/ExportDialog.h
    src/core/WorkerPool.h
    src/core/point_utils.h
    src/core/dbscan_utils.h
    src/core/mesh_utils.h
    src/plugins/ExportPlugin/IExportPlugin.h
)

qt5_wrap_cpp(MOC_SOURCES ${HEADERS})

# Kompiliere Qt Ressourcen
qt5_add_resources(APP_RESOURCES resources/resources.qrc)

target_sources(openHDMapLib PRIVATE ${MOC_SOURCES} ${APP_RESOURCES})

# Export-Plugins als Subprojekt bauen
add_subdirectory(src/plugins/ExportPlugin)
# Download-Plugins als Subprojekt bauen
add_subdirectory(src/plugins/DownloadPlugin)

# Hauptanwendung
add_executable(openHDMap src/main.cpp)
target_link_libraries(openHDMap
    PRIVATE
        openHDMapLib
        Qt5::WebEngineWidgets
        Qt5::WebChannel
        Qt5::Gui
        Qt5::Core
        Qt5::Widgets
        Qt5::Concurrent
        armadillo
        boost_serialization
        ${VTK_LIBRARIES}
)

target_include_directories(openHDMap PRIVATE /usr/local/include ${VTK_INCLUDE_DIRS} ${PROJ_INCLUDE_DIRS})

# map.html nach Build kopieren
add_custom_command(TARGET openHDMap POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_SOURCE_DIR}/src/gui/map.html
    $<TARGET_FILE_DIR:openHDMap>/map.html
)

# Plugins nach Build ins plugins/-Verzeichnis kopieren (falls nicht schon durch LIBRARY_OUTPUT_DIRECTORY erledigt)
add_custom_command(TARGET openHDMap POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:openHDMap>/plugins
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:PointCloudExportPlugin> $<TARGET_FILE_DIR:openHDMap>/plugins/
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:MeshExportPlugin> $<TARGET_FILE_DIR:openHDMap>/plugins/
)

# Enable testing
enable_testing()
add_subdirectory(tests)