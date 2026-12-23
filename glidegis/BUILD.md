# Building GlideGIS

[Project](../README.md) · [Deutsch](README.de.md) · [Performance notes](PERFORMANCE.md) · [Roadmap](../ROADMAP.md)

## 1. Build the application from the fork

This is a QGIS source tree based on `final-3_44_17`. Use the compiler and dependencies for **QGIS 3.44**, including Qt 5 for the configuration tested here. Clone the fork, then follow [INSTALL.md](../INSTALL.md) for your operating system. On Windows see section 4.1 for Visual Studio and OSGeo4W setup. When that guide asks you to check out the upstream source, keep this fork checked out instead.

```sh
git clone --single-branch https://github.com/Kosello/raster-flow-ltr.git GlideGIS
cd GlideGIS
git rev-parse HEAD
```

With CMake, the platform dependencies and the QGIS development environment already configured, use a separate build directory. These commands illustrate a Qt 5 build. Supply the platform-specific generator, toolchain and dependency paths described in the upstream guide where needed.

```sh
cmake -S . -B build-glidegis -DBUILD_WITH_QT6=OFF -DENABLE_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-glidegis --config Release --parallel 4
ctest --test-dir build-glidegis -C Release --output-on-failure
```

Use a dedicated installation prefix and test profile. Keep the executable, QGIS libraries, Qt, GDAL, providers and Python bindings from a compatible build together. For a full source build the optimized joins are already in `src/analysis/processing`. The add-on below is optional.

### Windows desktop

The Windows target is still named `qgis` in CMake. It produces `bin/GlideGIS.exe`. The QGIS shared libraries, Python modules, Processing IDs and file formats keep their upstream names. The executable contains the [GlideGIS icon](../src/app/glidegis.ico). The welcome page and About dialog use light and dark variants of the [wordmark](../images/icons/glidegis-wordmark.svg).

For the portable Windows layout, configure the install prefix to a new `GlideGIS/install` directory before building, then install the Release build. Put the matching x64 OSGeo4W runtime in `GlideGIS/osgeo` and copy [Start GlideGIS.cmd](windows/Start%20GlideGIS.cmd) into the parent `GlideGIS` directory. The launcher expects Qt 5, Python 3.12, GDAL, PROJ and GRASS 8.6. Use a short writable path. Start with `Start GlideGIS.cmd` so the runtime paths and the separate `Daten/profiles/GlideGIS` profile are set for the child process. The optional pilot below uses a different layout.

To check a build, start the launcher with a clean profile. Check the icon, splash, window title, welcome page and Help → About GlideGIS. Load a copy of a project, zoom and pan. The project name should appear alongside GlideGIS. Check the reported QGIS version and the plugin and data paths before comparing performance.

### GlideGIS desktop checks on Windows x64

The renamed desktop was built in Release mode with Qt 5.15.13 and tested with the German interface. The portable launcher used a separate profile. A second run from an extracted ZIP used a different directory with spaces in its path. Both runs loaded the packaged core and Python runtime, opened all 25 layers of the synthetic project, and produced distinct images for the initial view, zoom and pan. The checks covered the window title, wordmark, splash resource, Help menu and About dialog. All 11 icon images in the Windows icon file were found in the executable.

The rendering fixtures matched all 56 reference images and metadata records, the 24 cancellation checks passed, and the 254 join checks passed. These targeted checks do not resolve the earlier CTest failures described below.

## Validation scope

The pilot was developed against the 3.44.17 x64 Windows runtime with Qt 5.15.13, GDAL 3.13.4, MSVC 14.44 and the Windows 10.0.26100 SDK. The pilot used a locally rebuilt core and a separately compiled Processing provider. All 27 core files and three modified analysis files were checked against that source set before publication. The fork adds dated source notices.

A later clean checkout of [9b41d28](https://github.com/Kosello/raster-flow-ltr/commit/9b41d28ed56ddba2134ff37f730e24dbf6356316) built and installed locally with CMake and Ninja in Release mode on Windows x64. The build included Desktop, PyQGIS, Processing, 3D and tests. QGIS Server was disabled.

| Local check | Result |
| --- | --- |
| [Preview and cancellation fixtures](tests) | All 56 image and metadata comparisons matched the earlier pilot references. All 24 cancellation checks passed. |
| Joins | 254 checks passed with the optimized native algorithms and the separately built Windows provider. The reference comparison accounts for the intentional match-count correction. |
| Offscreen desktop | Opened the synthetic 25-layer map with all twelve GeoTIFFs, zoomed, panned and exited. |
| Selected CTest entries | **132 passed, 33 failed** out of 165, including a source-tree status check. The full upstream suite was not run. |

Some tests also failed against stock QGIS. The official Windows binary looked for some reference images at a build-time path missing on the test machine. A comparable unmodified build is needed to classify the remaining failures. Linux, macOS and Qt 6 builds remain unverified. See the [roadmap](../ROADMAP.md) for the next checks.

## 2. Run the synthetic canvas checks

Use a Python 3.9+ environment configured for the build you intend to test. Importing `qgis.core` must resolve to that build. On Windows an OSGeo4W shell configured for the selected QGIS runtime is one option. Check the module location and version first.

```sh
python -c "from qgis.core import Qgis; import qgis.core; print(Qgis.QGIS_VERSION, qgis.core.__file__)"
python glidegis/tests/preview_frames.py after.json
python glidegis/tests/preview_stress.py stress.json
```

Each script creates a temporary profile, uses generated in-memory layers and expects a **new output filename**. Keep assertions enabled. Use a separate process for each run. To compare against another build, run the same `preview_frames.py` with that build's Python environment and `before.json` as the output. Use the same Qt, fonts and platform backend.

```sh
python glidegis/tests/compare.py before.json after.json
```

The comparator checks seven scenes with eight image and metadata records each. Timings are excluded from the equality check. The stress test interrupts overlapping renders and checks recovery at 200% scale. These tests use small generated fixtures. They do not generate the 10.81 GB benchmark project.

## 3. Optional Windows pilot

The [pilot plugin](windows/ltr_pilot) was used to compare the optimized joins with the original native algorithms on Windows. The loader requires QGIS 3.44.17, 64-bit Windows and Qt 5.15.13. It checks the SHA-256 of the companion DLL before loading it. Build the DLL locally with the supplied [PowerShell script](windows/build-provider.ps1).

The script expects one toolchain directory with the following subdirectories, matching the pilot layout. Populate these from your own licensed development tools and the OSGeo4W development packages. No dependencies are downloaded by the script.

| Relative directory | Required contents |
| --- | --- |
| `msvc` | MSVC toolset root containing `bin/Hostx64/x64/cl.exe`, `include` and `lib/x64` |
| `sdk/Include/10.0.26100.0` | SDK headers for UCRT, shared, UM and WinRT |
| `sdk/um/x64`, `sdk/ucrt/x64` | Libraries from the matching Windows SDK version |
| `osgeo` | OSGeo4W development root with `include`, `apps/qgis-ltr` and `apps/Qt5`, including headers and import libraries |

From the repository root in PowerShell, choose a **new** output directory.

```powershell
.\glidegis\windows\build-provider.ps1 -ToolchainRoot D:\Toolchain -OutputDirectory D:\Build\pilot
```

The script compiles `provider.cpp` with the two join implementations from the fork. It creates `ltr_pilot` under the output directory and pins the freshly built DLL digest in that output copy. Copy just that generated plugin directory to the `python/plugins` directory of a disposable QGIS profile. Enable “GlideGIS performance pilot” in the plugin manager. Confirm that the `ltrjoins` provider appears and disappears when unloaded. The two-thread option is off by default. The canvas fill optimization is selected at startup for a device pixel ratio of 2 or greater and checks viewport eligibility.

[windows/start.cmd](windows/start.cmd) is a launcher template for an existing compatible OSGeo4W-style runtime. Place it next to `App` and `Daten`. It expects `App/bin/qgis-ltr-bin.exe`, Qt 5, Python 3.12, GRASS 8.6 and the built plugin under `Daten/profiles/GlideGIS/python/plugins/ltr_pilot`. The template sets environment variables for the child process. The repository does not bundle that runtime or a configured profile.

## Changes and licensing

The checkout retains the upstream [license](../COPYING), [Qt exception](../Exception_to_GPL_for_Qt.txt) and third-party notices. To inspect just the fork changes in a checkout with the upstream base available, run

```sh
git diff --stat f549f027cc62eca39d72d5c8f279ce722469d686 HEAD
```

If you distribute a compiled build, review the corresponding-source obligations in section 3 of the GPL and the terms of each dependency you ship. Keep build instructions, source revisions, patches and applicable notices together.
