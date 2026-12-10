find_package(Qt5 REQUIRED COMPONENTS Core Widgets Network)

function(generate_plugin_metadata source_json output_json)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/${source_json}" plugin_metadata)
    string(REPLACE "\"version\": \"1.0\"" "\"version\": \"${OPENHDMAP_VERSION}\"" plugin_metadata "${plugin_metadata}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${output_json}" "${plugin_metadata}")
endfunction()

add_library(DownloadPluginInterface OBJECT
    IDownloadPlugin.cpp
    IDownloadPlugin.h
)
set_target_properties(DownloadPluginInterface PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(DownloadPluginInterface PRIVATE Qt5::Core Qt5::Widgets)

generate_plugin_metadata(OpenDataBayernDownloadPlugin.json OpenDataBayernDownloadPlugin.metadata.json)

add_library(OpenDataBayernDownloadPlugin SHARED
    OpenDataBayernDownloadPlugin.cpp
    OpenDataBayernDownloadPlugin.h
    OpenDataBayernDownloader.cpp
    OpenDataBayernDownloader.h
)
target_link_libraries(OpenDataBayernDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network openHDMapLib
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataBayernDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
    ${CMAKE_SOURCE_DIR}/src/utils
    ${VTK_INCLUDE_DIRS}
)

generate_plugin_metadata(OpenDataNRWDownloadPlugin.json OpenDataNRWDownloadPlugin.metadata.json)

add_library(OpenDataNRWDownloadPlugin SHARED
    OpenDataNRWDownloadPlugin.cpp
    OpenDataNRWDownloadPlugin.h
    OpenDataNRWTiles.h
    TileFileDownloader.cpp
    TileFileDownloader.h
)
target_link_libraries(OpenDataNRWDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataNRWDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
)

generate_plugin_metadata(OpenDataBWDownloadPlugin.json OpenDataBWDownloadPlugin.metadata.json)

find_package(Qt5 REQUIRED COMPONENTS Concurrent)
add_library(OpenDataBWDownloadPlugin SHARED
    OpenDataBWDownloadPlugin.cpp
    OpenDataBWDownloadPlugin.h
    OpenDataBWArchive.cpp
    OpenDataBWArchive.h
    XyzToGeoTiff.cpp
    XyzToGeoTiff.h
    OpenDataBWTiles.h
    TileFileDownloader.cpp
    TileFileDownloader.h
)
target_link_libraries(OpenDataBWDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network Qt5::Concurrent GDAL::GDAL
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataBWDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
)

generate_plugin_metadata(OpenDataNIDownloadPlugin.json OpenDataNIDownloadPlugin.metadata.json)

add_library(OpenDataNIDownloadPlugin SHARED
    OpenDataNIDownloadPlugin.cpp
    OpenDataNIDownloadPlugin.h
    OpenDataNITiles.h
    TileFileDownloader.cpp
    TileFileDownloader.h
)
target_link_libraries(OpenDataNIDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataNIDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
)

generate_plugin_metadata(OpenDataSHDownloadPlugin.json OpenDataSHDownloadPlugin.metadata.json)

add_library(OpenDataSHDownloadPlugin SHARED
    OpenDataSHDownloadPlugin.cpp
    OpenDataSHDownloadPlugin.h
    OpenDataSHTiles.h
    XyzToGeoTiff.cpp
    XyzToGeoTiff.h
    TileFileDownloader.cpp
    TileFileDownloader.h
)
target_link_libraries(OpenDataSHDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network Qt5::Concurrent GDAL::GDAL
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataSHDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
)

generate_plugin_metadata(OpenDataSTDownloadPlugin.json OpenDataSTDownloadPlugin.metadata.json)

add_library(OpenDataSTDownloadPlugin SHARED
    OpenDataSTDownloadPlugin.cpp
    OpenDataSTDownloadPlugin.h
    OpenDataSTTiles.h
    XyzToGeoTiff.cpp
    XyzToGeoTiff.h
    TileFileDownloader.cpp
    TileFileDownloader.h
)
target_link_libraries(OpenDataSTDownloadPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Network Qt5::Concurrent GDAL::GDAL
    $<TARGET_OBJECTS:DownloadPluginInterface>
)
target_include_directories(OpenDataSTDownloadPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins/DownloadPlugin
)

set(DOWNLOAD_PLUGIN_OUTPUT_DIR ${CMAKE_BINARY_DIR}/plugins/download)

set_target_properties(OpenDataBayernDownloadPlugin OpenDataNRWDownloadPlugin OpenDataBWDownloadPlugin OpenDataNIDownloadPlugin
                      OpenDataSHDownloadPlugin OpenDataSTDownloadPlugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${DOWNLOAD_PLUGIN_OUTPUT_DIR}
)
install(TARGETS OpenDataBayernDownloadPlugin OpenDataNRWDownloadPlugin OpenDataBWDownloadPlugin OpenDataNIDownloadPlugin
                OpenDataSHDownloadPlugin OpenDataSTDownloadPlugin
        DESTINATION plugins/download)
