# Plugin Architecture

This document describes how the openHDMap plugin system is structured, how plugins are discovered at runtime, and what a new plugin has to implement.

## Overview

openHDMap uses Qt's shared-library plugin mechanism for two extension points:

- Download plugins in `plugins/download`
- Export plugins in `plugins/export`

Both plugin families are built as shared libraries, loaded at runtime with `QPluginLoader`, and accessed through small C++ interfaces.

The plugin system is intentionally narrow:

- Download plugins are responsible for acquiring raw source data for selected map tiles.
- Export plugins are responsible for writing already processed geometry or point clouds to external formats.

The main application keeps the workflow orchestration, GUI state, processing pipeline, and settings storage outside of the plugins.

## Runtime Discovery

Plugin discovery is based on the executable location:

- Download plugins are loaded from `QCoreApplication::applicationDirPath() + "/plugins/download"`.
- Export plugins are loaded from `QCoreApplication::applicationDirPath() + "/plugins/export"`.

This means a packaged build, a local build, and a Docker run all use the same runtime rule: the plugin `.so` files must be placed in the expected subdirectory next to the application binary.

### Download Plugin Loading

`DownloadPluginManager` scans the download directory, creates one `QPluginLoader` per file, instantiates the plugin object, and keeps both:

- the typed `IDownloadPlugin*` instance for application use
- the `QPluginLoader*` so the shared library stays loaded for the manager lifetime

If a library does not implement the required interface, the manager logs the Qt loader error and skips it.

### Export Plugin Loading

`ExportPluginHandler` performs the same pattern for export plugins, but currently filters files with the suffix `*ExportPlugin.so` before attempting to load them.

Loaded plugins are exposed to the UI through `getPlugins()` and can also be selected by name with `getPluginByName()`.

## Interface Contracts

### Download Plugins

Download plugins implement `IDownloadPlugin` and inherit from `QObject`.

Required responsibilities:

- provide a display name through `pluginName()`
- optionally expose a settings widget through `settingsWidget()`
- download raw data into the current working directory through `downloadData()`
- support cancellation through `cancelDownloads()`
- optionally name the LAZ classes that hold vegetation through `vegetationClassification()`; the classes differ between federal states (Bayern `20`, NRW `1,20`). An empty value means the global setting `vegetation/classification` applies.
- store the raw data per 1 km cell as `MapData_raw/gtiff/<x>_<y>.tif`, `MapData_raw/laz/<x>_<y>.laz` and `MapData_raw/glm/<x>_<y>.gml`; buildings may instead be stored per 2 km tile under the even coordinates (`glm/<x even>_<y even>.gml`, as for Bayern)

The interface also defines two signals used by the application workflow:

- `statusMessage(const QString&)` for progress or user-visible updates
- `downloadFinished(const QStringList&, bool)` for job completion

`IDownloadPlugin` also provides shared helper behavior:

- `loadCoveredCellsFromJson()` loads a `coveredCells` set from JSON metadata
- `isCellCovered()` maps a longitude/latitude cell to the internal `x_y` tile key and checks whether the plugin covers that tile

The manager uses `isCellCovered()` in `pluginForCell()` to route a requested cell to the responsible regional plugin.

This is how the application can support multiple data providers without hardcoding provider-specific selection logic into the main window.

### Export Plugins

Export plugins implement `IExportPlugin`.

Required responsibilities:

- provide a display name through `pluginName()`
- declare supported output formats through `supportedFormats()`
- optionally expose a plugin-specific settings widget through `settingsWidget()`
- load and save their own settings via `loadSettings()` and `saveSettings()`
- export one logical cell worth of processed VTK layers through `exportData()`

`exportData()` receives:

- a list of `vtkPolyData` layers prepared by the main application
- the current cell name
- an option map for cross-plugin selections such as output format
- the target output directory

This keeps the export extension point focused on serialization and format-specific transformation instead of re-running the full processing pipeline.

## Qt Metadata and Interface IDs

Each plugin is a Qt plugin and therefore declares metadata in the implementation class.

Download plugins use:

- `Q_PLUGIN_METADATA(IID "openHDMap.DownloadPlugin" FILE "...metadata.json")`
- `Q_INTERFACES(IDownloadPlugin)`

Export plugins use:

- `Q_PLUGIN_METADATA(IID "openHDMap.ExportPlugin" FILE "...json" or "...metadata.json")`
- `Q_INTERFACES(IExportPlugin)`

The corresponding interface IDs are declared with `Q_DECLARE_INTERFACE(...)` in the interface headers. Qt uses these IDs during `qobject_cast` to verify that the loaded object implements the expected plugin contract.

## Build Integration

The plugin build is split by plugin family.

### Download Plugins

`src/plugins/DownloadPlugin/CMakeLists.txt` builds:

- an object library `DownloadPluginInterface` containing the shared `IDownloadPlugin` implementation
- one shared library per concrete download plugin

The download plugin libraries are written to:

- `${CMAKE_BINARY_DIR}/plugins/download`

They are also installed to:

- `plugins/download`

### Export Plugins

`src/plugins/ExportPlugin/CMakeLists.txt` builds one shared library per export plugin and writes them to:

- `${CMAKE_BINARY_DIR}/plugins/export`

They are also installed to:

- `plugins/export`

### Versioned Metadata Files

Both plugin families use a small CMake helper named `generate_plugin_metadata(...)`.

That helper reads the source JSON metadata file, replaces the placeholder version `1.0` with `${OPENHDMAP_VERSION}`, and writes the generated metadata file into the build directory.

As a result, plugin metadata stays aligned with the application version without editing each JSON file manually during a release.

## Application Integration

### Download Flow

The download side is orchestrated from the main window:

- the application creates a `DownloadPluginManager`
- the manager loads all available download plugins at startup
- for each requested tile, the application asks `pluginForCell(lon, lat)` which plugin covers that cell
- the selected plugin downloads source data into the working directory and emits progress/status updates

This keeps provider-specific URL rules, request handling, and post-download conversion inside the plugin.

### Export Flow

The export side is mediated through `ExportPluginHandler` and `ExportDialog`:

- `ExportPluginHandler` loads the available export plugins
- `ExportDialog` presents the plugin names to the user
- when a plugin is selected, the dialog asks the plugin for its settings widget
- the dialog loads and saves plugin-specific settings through the interface
- on confirmation, the dialog passes prepared layer data and generic options to `exportData()`

The export plugin therefore owns format-specific UI and file-writing behavior, while the dialog owns generic interaction such as plugin selection, output directory selection, and common format handling.

## Current In-Tree Plugins

Download plugins:

- `OpenDataBayernDownloadPlugin`: DGM1, LAZ and LoD2 from Open Data Bayern
- `OpenDataNRWDownloadPlugin`: DGM1, LAZ and LoD2 from OpenGeodata.NRW (1 km tiles; DGM1 file names are resolved from the portal index)
- `OpenDataBWDownloadPlugin`: DGM1 and LoD2 from the LGL Open GeoData portal Baden-Württemberg (2 km ZIP archives, DGM1 XYZ converted to GeoTIFF); no point clouds, so no vegetation
- `OpenDataNIDownloadPlugin`: DGM1 and LoD2 from OpenGeoData Niedersachsen (DGM1 located through the LGLN STAC API); no point clouds, so no vegetation
- `OpenDataSHDownloadPlugin`: DGM1 (XYZ converted to GeoTIFF) and LoD2 from the Schleswig-Holstein download portal; the server does not send its intermediate certificate, so the plugin adds the public D-TRUST intermediate to the CA list (verification still ends at a system root); no point clouds, so no vegetation
- `OpenDataSTDownloadPlugin`: DGM1 and LoD2 from the LVermGeo Sachsen-Anhalt geodata portal. DGM1 is requested per 1 km cell from the WCS (the grid lies on whole metres, so the cell is returned without resampling); the GeoTIFF part of the multipart answer is stored with EPSG:25832 and NoData 0 (the service returns 0 outside the state). LoD2 comes as 2 km CityGML tiles through the portal's map downloader (tile id from the download page, then a prepared ZIP). No statewide point clouds, so no vegetation

`TileFileDownloader` is a shared helper for plugins that download a list of tile files; `convertXyzToGeoTiff()` converts XYZ rasters (pixel centres) to GeoTIFF with EPSG:25832; `convertRasterToGeoTiff()` does the same for other GDAL raster formats and can set a NoData value. The terrain mesh skips NoData pixels.

Export plugins:

- `MeshExportPlugin`
- `PointCloudExportPlugin`

These plugins are good reference implementations for adding another region-specific downloader or another export target.

## How To Add a New Plugin

### Add a New Download Plugin

1. Create a new class derived from `IDownloadPlugin`.
2. Add `Q_OBJECT`, `Q_PLUGIN_METADATA(...)`, and `Q_INTERFACES(IDownloadPlugin)`.
3. Implement the required interface methods.
4. Provide or generate a JSON metadata file.
5. If the plugin only covers certain map cells, populate `coveredCells` so `pluginForCell()` can route requests correctly.
6. Add the shared library target to `src/plugins/DownloadPlugin/CMakeLists.txt` and output it to `${CMAKE_BINARY_DIR}/plugins/download`.

### Add a New Export Plugin

1. Create a new class implementing `IExportPlugin`.
2. Add `Q_PLUGIN_METADATA(...)` and `Q_INTERFACES(IExportPlugin)`.
3. Implement the export logic, supported formats, and optional settings widget.
4. Wire plugin-specific settings through `loadSettings()` and `saveSettings()`.
5. Add the shared library target to `src/plugins/ExportPlugin/CMakeLists.txt` and output it to `${CMAKE_BINARY_DIR}/plugins/export`.

## Design Boundaries

The current architecture deliberately keeps plugins focused:

- A download plugin should not decide global application workflow.
- An export plugin should not own preprocessing that belongs to the central map-generation pipeline.
- Shared user settings stay in the application's `QSettings` store, while plugin-specific settings are read and written through the plugin interface.
- Plugin discovery is filesystem-based and local; there is no remote marketplace, dependency resolver, or sandboxing layer.

This keeps the plugin model simple, predictable, and easy to debug in a native desktop build.