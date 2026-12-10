# Changelog

## 0.2 - unreleased

### Added

- Download plugins for further German states (DGM1 terrain and LoD2 buildings):
  - `OpenDataNRWDownloadPlugin` (Nordrhein-Westfalen, also LAZ point clouds for vegetation)
  - `OpenDataBWDownloadPlugin` (Baden-Württemberg)
  - `OpenDataNIDownloadPlugin` (Niedersachsen)
  - `OpenDataSHDownloadPlugin` (Schleswig-Holstein)
  - `OpenDataSTDownloadPlugin` (Sachsen-Anhalt, DGM1 via WCS)
- Download plugins can declare the LAZ vegetation classes of their data.

### Fixed

- Terrain meshes from GeoTIFF were shifted by half a pixel.
- Terrain meshes skip NoData pixels instead of dropping them to zero height.
- Mesh (OBJ, PLY) and point cloud (PLY) exports keep UTM coordinates in double
  precision; before, coordinates were rounded to about 0.5 m.
- The test suite builds in any build directory, not only in `build/`.

## 0.1 - 2026-05-11

- Initial public release of openHDMap.