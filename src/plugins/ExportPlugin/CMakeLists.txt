cmake_minimum_required(VERSION 3.10)
project(ExportPlugins)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)

function(generate_plugin_metadata source_json output_json)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/${source_json}" plugin_metadata)
    string(REPLACE "\"version\": \"1.0\"" "\"version\": \"${OPENHDMAP_VERSION}\"" plugin_metadata "${plugin_metadata}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${output_json}" "${plugin_metadata}")
endfunction()

find_package(Qt5 COMPONENTS Core Widgets Concurrent REQUIRED)
find_package(VTK REQUIRED)
find_package(GDAL REQUIRED)
find_package(PDAL REQUIRED)

set(EXPORT_PLUGIN_OUTPUT_DIR ${CMAKE_BINARY_DIR}/plugins/export)

generate_plugin_metadata(PointCloudExportPlugin.json PointCloudExportPlugin.metadata.json)
generate_plugin_metadata(MeshExportPlugin.json MeshExportPlugin.metadata.json)

# PointCloudExportPlugin
add_library(PointCloudExportPlugin SHARED PointCloudExportPlugin.cpp PointCloudExportPlugin.h)
target_link_libraries(PointCloudExportPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Concurrent openHDMapLib
    ${VTK_LIBRARIES}
    ${GDAL_LIBRARY}
    ${PDAL_LIBRARIES}
)
target_include_directories(PointCloudExportPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins
    ${CMAKE_SOURCE_DIR}/src/utils
    ${VTK_INCLUDE_DIRS}
)
set_target_properties(PointCloudExportPlugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${EXPORT_PLUGIN_OUTPUT_DIR}
)
install(TARGETS PointCloudExportPlugin DESTINATION plugins/export)

# MeshExportPlugin
add_library(MeshExportPlugin SHARED MeshExportPlugin.cpp MeshExportPlugin.h)
target_link_libraries(MeshExportPlugin
    PRIVATE Qt5::Core Qt5::Widgets Qt5::Concurrent openHDMapLib
    ${VTK_LIBRARIES}
    ${GDAL_LIBRARY}
    ${PDAL_LIBRARIES}
)
target_include_directories(MeshExportPlugin PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugins
    ${CMAKE_SOURCE_DIR}/src/utils
    ${VTK_INCLUDE_DIRS}
)
set_target_properties(MeshExportPlugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${EXPORT_PLUGIN_OUTPUT_DIR}
)
install(TARGETS MeshExportPlugin DESTINATION plugins/export)