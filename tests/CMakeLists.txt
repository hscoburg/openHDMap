# Coverage-Flags für Tests
if(COVERAGE)
    message(STATUS "[Tests] Building with coverage flags")
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-g -O0 --coverage)
        add_link_options(--coverage)
    endif()
endif()

find_package(Qt5 COMPONENTS Test Widgets Network REQUIRED)
find_package(VTK REQUIRED)
find_package(GDAL REQUIRED)
find_package(PDAL REQUIRED)
find_package(OpenMP REQUIRED)

# Find mlpack using pkg-config since it doesn't provide CMake config
find_package(PkgConfig REQUIRED)
pkg_check_modules(MLPACK REQUIRED mlpack)

# Check mlpack version to determine API compatibility
execute_process(COMMAND pkg-config --modversion mlpack
    OUTPUT_VARIABLE MLPACK_VERSION_STRING
    OUTPUT_STRIP_TRAILING_WHITESPACE)
    
message(STATUS "[Tests] Found mlpack version: ${MLPACK_VERSION_STRING}")

# If mlpack version is < 4.0, use old API
if(MLPACK_VERSION_STRING VERSION_LESS "4.0")
    add_definitions(-DMLPACK_DBSCAN_OLD)
    message(STATUS "[Tests] Using old mlpack DBSCAN API (version < 4.0)")
else()
    message(STATUS "[Tests] Using new mlpack DBSCAN API (version >= 4.0)")
endif()
# include(${VTK_USE_FILE})  # entfernt, da veraltet

add_executable(point_utilsTest point_utilsTest.cpp ${CMAKE_SOURCE_DIR}/src/core/point_utils.cpp)
target_link_libraries(point_utilsTest Qt5::Test Qt5::Widgets)
target_include_directories(point_utilsTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME point_utilsTest COMMAND point_utilsTest)

add_executable(dbscan_utilsTest dbscan_utilsTest.cpp ${CMAKE_SOURCE_DIR}/src/core/dbscan_utils.cpp)
target_link_libraries(dbscan_utilsTest
    Qt5::Test
    Qt5::Widgets
    OpenMP::OpenMP_CXX
    ${MLPACK_LIBRARIES}
)
target_include_directories(dbscan_utilsTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${MLPACK_INCLUDE_DIRS})
add_test(NAME dbscan_utilsTest COMMAND dbscan_utilsTest)

add_executable(mesh_utilsTest mesh_utilsTest.cpp ${CMAKE_SOURCE_DIR}/src/core/mesh_utils.cpp ${CMAKE_SOURCE_DIR}/src/utils/SettingsDefaults.cpp)
target_link_libraries(mesh_utilsTest Qt5::Test Qt5::Widgets ${VTK_LIBRARIES})
target_include_directories(mesh_utilsTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME mesh_utilsTest COMMAND mesh_utilsTest)

add_executable(parse_functionsTest parse_functionsTest.cpp ${CMAKE_SOURCE_DIR}/src/core/parse_functions.cpp ${CMAKE_SOURCE_DIR}/src/core/point_utils.cpp ${CMAKE_SOURCE_DIR}/src/core/dbscan_utils.cpp ${CMAKE_SOURCE_DIR}/src/core/mesh_utils.cpp ${CMAKE_SOURCE_DIR}/src/utils/SettingsDefaults.cpp)
target_link_libraries(parse_functionsTest
    Qt5::Test
    Qt5::Widgets
    ${VTK_LIBRARIES}
    GDAL::GDAL
    ${PDAL_LIBRARIES}
    OpenMP::OpenMP_CXX
    ${MLPACK_LIBRARIES}
)
target_include_directories(parse_functionsTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS} ${MLPACK_INCLUDE_DIRS})
add_test(NAME parse_functionsTest COMMAND parse_functionsTest)

add_executable(OpenDataBayernDownloaderTest OpenDataBayernDownloaderTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/OpenDataBayernDownloader.cpp ${CMAKE_SOURCE_DIR}/src/utils/DownloadDialog.cpp)
target_link_libraries(OpenDataBayernDownloaderTest Qt5::Test Qt5::Widgets Qt5::Network)
target_include_directories(OpenDataBayernDownloaderTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME OpenDataBayernDownloaderTest COMMAND OpenDataBayernDownloaderTest)

add_executable(ExportPluginTest ExportPluginTest.cpp)
target_link_libraries(ExportPluginTest Qt5::Test Qt5::Widgets)
target_include_directories(ExportPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME ExportPluginTest COMMAND ExportPluginTest)

add_executable(MainWindowTest MainWindowTest.cpp ${CMAKE_SOURCE_DIR}/src/gui/MainWindow.cpp)
target_link_libraries(MainWindowTest PUBLIC Qt5::Test Qt5::Widgets Qt5::Network Qt5::WebEngineWidgets Qt5::WebChannel ${VTK_LIBRARIES} openHDMapLib test_resources)
target_include_directories(MainWindowTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME MainWindowTest COMMAND MainWindowTest)

add_custom_command(TARGET MainWindowTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/src/gui/map.html
        $<TARGET_FILE_DIR:MainWindowTest>/map.html
)

qt5_add_resources(TEST_RESOURCES ../resources/resources.qrc)
add_library(test_resources STATIC ${TEST_RESOURCES})

add_executable(MeshWindowTest MeshWindowTest.cpp ${CMAKE_SOURCE_DIR}/src/gui/MeshWindow.cpp)
target_link_libraries(MeshWindowTest Qt5::Test Qt5::Widgets ${VTK_LIBRARIES})
target_include_directories(MeshWindowTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME MeshWindowTest COMMAND MeshWindowTest)

add_executable(UtilsTest UtilsTest.cpp ${CMAKE_SOURCE_DIR}/src/utils/Bridge.cpp ${CMAKE_SOURCE_DIR}/src/utils/DownloadDialog.cpp ${CMAKE_SOURCE_DIR}/src/utils/SettingsDialog.cpp ${CMAKE_SOURCE_DIR}/src/utils/SettingsDefaults.cpp ${CMAKE_SOURCE_DIR}/src/utils/ExportDialog.cpp ${CMAKE_SOURCE_DIR}/src/gui/MeshWindow.cpp)
target_link_libraries(UtilsTest Qt5::Test Qt5::Widgets Qt5::Network ${VTK_LIBRARIES})
target_include_directories(UtilsTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME UtilsTest COMMAND UtilsTest)

add_executable(PointCloudExportPluginTest PointCloudExportPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/ExportPlugin/PointCloudExportPlugin.cpp ${CMAKE_SOURCE_DIR}/src/utils/SettingsDefaults.cpp)
target_link_libraries(PointCloudExportPluginTest Qt5::Test Qt5::Widgets Qt5::Concurrent ${VTK_LIBRARIES})
target_include_directories(PointCloudExportPluginTest PRIVATE ${CMAKE_BINARY_DIR}/src/plugins/ExportPlugin ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME PointCloudExportPluginTest COMMAND PointCloudExportPluginTest)

add_executable(MeshExportPluginTest MeshExportPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/ExportPlugin/MeshExportPlugin.cpp)
target_link_libraries(MeshExportPluginTest Qt5::Test Qt5::Widgets ${VTK_LIBRARIES})
target_include_directories(MeshExportPluginTest PRIVATE ${CMAKE_BINARY_DIR}/src/plugins/ExportPlugin ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME MeshExportPluginTest COMMAND MeshExportPluginTest)

add_executable(DownloadPluginManagerTest DownloadPluginManagerTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/DownloadPluginManager.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/IDownloadPlugin.cpp)
target_link_libraries(DownloadPluginManagerTest Qt5::Test Qt5::Widgets)
target_include_directories(DownloadPluginManagerTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME DownloadPluginManagerTest COMMAND DownloadPluginManagerTest)

add_executable(IDownloadPluginTest IDownloadPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/IDownloadPlugin.cpp)
target_link_libraries(IDownloadPluginTest Qt5::Test Qt5::Widgets)
target_include_directories(IDownloadPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(IDownloadPluginTest PRIVATE OPENHDMAP_DOWNLOAD_PLUGIN_DIR="${CMAKE_BINARY_DIR}/plugins/download")
add_dependencies(IDownloadPluginTest OpenDataBayernDownloadPlugin OpenDataNRWDownloadPlugin OpenDataBWDownloadPlugin
                 OpenDataNIDownloadPlugin OpenDataSHDownloadPlugin OpenDataSTDownloadPlugin)
add_test(NAME IDownloadPluginTest COMMAND IDownloadPluginTest)

add_executable(IExportPluginTest IExportPluginTest.cpp)
target_link_libraries(IExportPluginTest Qt5::Test Qt5::Widgets ${VTK_LIBRARIES})
target_include_directories(IExportPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${VTK_INCLUDE_DIRS})
add_test(NAME IExportPluginTest COMMAND IExportPluginTest)

add_executable(OpenDataBayernDownloadPluginTest OpenDataBayernDownloadPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/OpenDataBayernDownloadPlugin.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/OpenDataBayernDownloader.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/IDownloadPlugin.cpp ${CMAKE_SOURCE_DIR}/src/utils/DownloadDialog.cpp)
target_link_libraries(OpenDataBayernDownloadPluginTest Qt5::Test Qt5::Widgets Qt5::Network)
target_include_directories(OpenDataBayernDownloadPluginTest PRIVATE ${CMAKE_BINARY_DIR}/src/plugins/DownloadPlugin ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin)
add_test(NAME OpenDataBayernDownloadPluginTest COMMAND OpenDataBayernDownloadPluginTest)

add_executable(OpenDataNRWDownloadPluginTest OpenDataNRWDownloadPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/OpenDataNRWDownloadPlugin.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/TileFileDownloader.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/IDownloadPlugin.cpp)
target_link_libraries(OpenDataNRWDownloadPluginTest Qt5::Test Qt5::Widgets Qt5::Network)
target_include_directories(OpenDataNRWDownloadPluginTest PRIVATE ${CMAKE_BINARY_DIR}/src/plugins/DownloadPlugin ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin)
add_test(NAME OpenDataNRWDownloadPluginTest COMMAND OpenDataNRWDownloadPluginTest)

add_executable(OpenDataBWDownloadPluginTest OpenDataBWDownloadPluginTest.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/OpenDataBWArchive.cpp ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin/XyzToGeoTiff.cpp)
target_link_libraries(OpenDataBWDownloadPluginTest Qt5::Test Qt5::Core GDAL::GDAL)
target_include_directories(OpenDataBWDownloadPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin)
add_test(NAME OpenDataBWDownloadPluginTest COMMAND OpenDataBWDownloadPluginTest)

add_executable(OpenDataNIDownloadPluginTest OpenDataNIDownloadPluginTest.cpp)
target_link_libraries(OpenDataNIDownloadPluginTest Qt5::Test Qt5::Core)
target_include_directories(OpenDataNIDownloadPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME OpenDataNIDownloadPluginTest COMMAND OpenDataNIDownloadPluginTest)

add_executable(OpenDataSHDownloadPluginTest OpenDataSHDownloadPluginTest.cpp)
target_link_libraries(OpenDataSHDownloadPluginTest Qt5::Test Qt5::Core Qt5::Network)
target_include_directories(OpenDataSHDownloadPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME OpenDataSHDownloadPluginTest COMMAND OpenDataSHDownloadPluginTest)

add_executable(OpenDataSTDownloadPluginTest OpenDataSTDownloadPluginTest.cpp)
target_link_libraries(OpenDataSTDownloadPluginTest Qt5::Test Qt5::Core)
target_include_directories(OpenDataSTDownloadPluginTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME OpenDataSTDownloadPluginTest COMMAND OpenDataSTDownloadPluginTest)

# VS Code installed via Snap can inject GTK_PATH pointing at Snap-provided GTK
# modules. Qt-based tests then load incompatible system libraries and fail before
# the test code runs, so keep GTK_PATH empty for all CTest invocations.
set_tests_properties(
    point_utilsTest
    dbscan_utilsTest
    mesh_utilsTest
    parse_functionsTest
    OpenDataBayernDownloaderTest
    ExportPluginTest
    MainWindowTest
    MeshWindowTest
    UtilsTest
    PointCloudExportPluginTest
    MeshExportPluginTest
    DownloadPluginManagerTest
    IDownloadPluginTest
    IExportPluginTest
    OpenDataBayernDownloadPluginTest
    OpenDataNRWDownloadPluginTest
    OpenDataBWDownloadPluginTest
    OpenDataNIDownloadPluginTest
    OpenDataSHDownloadPluginTest
    OpenDataSTDownloadPluginTest
    PROPERTIES ENVIRONMENT "GTK_PATH="
)
