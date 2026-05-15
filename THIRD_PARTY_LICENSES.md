# Third-Party and Data Licenses

This file documents major third-party components, web assets, and external data sources used by openHDMap.
It is informational and does not replace the original license texts or terms of service of the respective upstream projects.

## Scope

The current release archive of openHDMap contains the openHDMap binaries, plugins, and project documentation.
The repository and future release materials may also include demo videos and screenshots for documentation and presentation purposes.
The current release archive does not bundle the full source or license texts of all system libraries listed below.
Most native dependencies are expected to be provided by the target system or container image.

## Web Assets Referenced by the Application

The embedded map view in `src/gui/map.html` references the following third-party web assets at runtime:

- Leaflet 1.7.1, loaded from `unpkg.com`, licensed under BSD 2-Clause
- Proj4js 2.9.0, loaded from `cdnjs.cloudflare.com`, licensed under MIT
- `qwebchannel.js`, provided by Qt WebChannel and covered by the applicable Qt license terms

These assets are not copied into the current release archive. If you decide to vendor them locally in the future, include their license texts in the distributed package.

The optional satellite background layer is retrieved at runtime from NASA GIBS and is not bundled into the release archive.

## Build and Runtime Dependencies

The project builds against or links to these major native dependencies:

- Qt 5 modules: Core, Widgets, Network, Gui, WebEngineWidgets, WebChannel, Concurrent, and Test. Open-source licensing depends on the exact Qt build and modules in use. In practice, this is typically LGPL v3 or GPL/commercial licensing, depending on the Qt distribution and deployment model. If you redistribute Qt libraries with openHDMap, review and satisfy the applicable Qt obligations.
- CMake: BSD 3-Clause
- GDAL: X/MIT-style license
- PROJ: X/MIT-style license
- PDAL: BSD 3-Clause
- VTK: BSD 3-Clause
- Eigen3: MPL 2.0
- mlpack: BSD 3-Clause
- Armadillo: Apache License 2.0
- Boost.Serialization: Boost Software License 1.0
- unzip: Info-ZIP license
- Docker: Apache License 2.0

Notes:

- Docker is a development and packaging aid. It is not part of the application release archive.
- Compiler toolchains and runtime libraries may add their own redistribution terms depending on how binaries are produced and shipped.

## External Tile Services and Online Sources

The application UI references or exposes third-party online services that carry separate attribution and usage obligations:

- OpenStreetMap tiles and data: map tiles shown via `tile.openstreetmap.org` require visible attribution to OpenStreetMap contributors and are also subject to the tile usage policy of the OpenStreetMap Foundation. This is separate from the ODbL terms on the underlying OSM data.
- NASA GIBS imagery tiles: the optional satellite layer in `src/gui/map.html` uses NASA ESDIS GIBS WMTS imagery. The current configuration uses `MODIS_Terra_CorrectedReflectance_TrueColor` in Web Mercator. NASA GIBS publishes public standards-based access and specific guidance for high-volume downloading; if usage grows beyond normal interactive application traffic, review the service guidance before release operations or bulk use.

Demo videos, screenshots, cached tiles, and derived map products may depict or incorporate content from these services. If you redistribute such material, verify the service-specific conditions and preserve any required attribution.

## Downloaded Geodata Sources

openHDMap plugins can download or process data from third-party geodata providers. Those datasets are not relicensed under Apache-2.0.

- OpenStreetMap data: ODbL 1.0
- Open Data Bayern: dataset-specific terms, typically attribution-based and provider-specific

The exact obligations can vary by source dataset and by the way you redistribute processed outputs.

This also applies to demo videos or presentation material that show derived map outputs generated from third-party datasets.

## Practical Redistribution Guidance

If you publish source releases, binary releases, or container images based on openHDMap:

- keep `LICENSE` and this file with the release materials
- preserve any required in-application attributions for map and data providers
- include upstream license texts for any third-party components you actually bundle
- review Qt obligations before shipping Qt libraries or a fully self-contained desktop bundle
- review the terms of every downloaded dataset before redistributing raw or derived data

Typical attribution examples include:

- "Contains data from OpenStreetMap contributors"
- source attribution for the specific Bayern data provider used for the downloaded dataset

## Separation of Code and Data Licensing

The openHDMap source code is licensed under Apache-2.0.
Downloaded datasets, online services, tiles, demo media, and derived outputs may remain subject to separate third-party terms.