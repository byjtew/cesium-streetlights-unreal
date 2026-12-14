# Cesium Street-lights for Unreal

A plugin extension for the [Cesium for Unreal](https://github.com/CesiumGS/cesium-unreal) plugin that enables users to create and manage street-lighting from OpenStreetMap data.

![Picture of Zurich at night](Resources/ZurichAtNight.png)

> [!WARNING]
> This plugin is in **beta**. It has only had limited testing, on a handful of cities and setups, and is not guaranteed to be free of bugs.
> Please report the ones you find in the [issues](https://github.com/byjtew/cesium-streetlights-unreal/issues).

## Features

- ✅ Streetlights placed along roads read from a swappable data-source (C++ or Blueprint), tunnels left out.
- ✅ Ground heights sampled from a swappable height-sampler (C++ or Blueprint), a Cesium tileset by default.
- ✅ Bakes kept in a data asset (`CSLD_*`) that volumes of several levels can share.
- ✅ Light styles kept in a data asset (`CSLS_*`): colour or temperature, intensity, radius and height, per road class.
- ✅ Rendered with Niagara in cells, culled by on-screen size with a fade in and out.
- ⌛ Independent height adjustment per street-light.

## Data-sources:
- ✅ [Overture Maps](https://overturemaps.org/), downloaded for the baked area (Windows only for now)
- ✅ GeoJSON files exported from Overture or OpenStreetMap (for example `overturemaps download --bbox=<west,south,east,north> -f geojson --type=segment -o roads.geojson`)
- ✅ Your own, by subclassing `CesiumStreetlightsDataSource`

### Editor specific

- ✅ Bake streetlights from `Tools > Cesium Streetlights`, or from the `Open Baker` button of a `CesiumStreetlightsVolume`.
- ✅ Baked area given as a radius around coordinates, as a radius around an Overture or OpenStreetMap link, or as a bounding box.

### Runtime specific

- ✅ Streetlights shown around every view Cesium loads tiles for: player cameras, scene captures and cameras of the Cesium camera manager.
- ⌛ Baking outside of the editor.

## Installation from a release

You can simply download the latest release and copy the `CesiumStreetlightsForUnreal` folder into the `Plugins` folder of your Unreal project/engine.

[Cesium for Unreal](https://github.com/CesiumGS/cesium-unreal) must be installed: this plugin does not load without it.

Releases are precompiled for Unreal Engine 5.8, no C++ build is required:

| Platform | Editor | Packaged game |
|----------|--------|---------------|
| Windows  | ✅     | ✅            |
| Linux    | ❌     | ✅            |

Linux games are packaged from a Windows editor. Opening the plugin in a Linux editor requires compiling it there.

### Unreal Engine 5.9

The plugin compiles on Unreal Engine 5.9 without any change, but there is no precompiled release for it yet: Cesium for Unreal has no 5.9 release either, so both have to be compiled from source there.

## Installation from Fab

> [!NOTE]
> Not available yet.

## Screenshots

![Zurich at night](Resources/ZurichAtNight.jpg)

![Manhattan at night](Resources/ManhattanAtNight.jpg)

## License

See the [MIT LICENCE](LICENSE.md) file for details.
