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

set(DOWNLOAD_PLUGIN_OUTPUT_DIR ${CMAKE_BINARY_DIR}/plugins/download)

set_target_properties(OpenDataBayernDownloadPlugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${DOWNLOAD_PLUGIN_OUTPUT_DIR}
)
install(TARGETS OpenDataBayernDownloadPlugin DESTINATION plugins/download)
