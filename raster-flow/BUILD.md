# Building Raster Flow LTR

[Project](../README.md) · [Deutsch](README.de.md) · [Performance notes](PERFORMANCE.md) · [Roadmap](../ROADMAP.md)

## 1. Build the application from the fork

This is a QGIS source tree based on `final-3_44_17`. Use the compiler and dependencies for **QGIS 3.44**, including Qt 5 for the configuration tested here. Clone the fork, then follow [INSTALL.md](../INSTALL.md) for your operating system. On Windows see section 4.1 for Visual Studio and OSGeo4W setup. When that guide asks you to check out the upstream source, keep this fork checked out instead.

```sh
git clone --branch raster-flow-3.44 --single-branch https://github.com/Kosello/raster-flow-ltr.git
cd raster-flow-ltr
git rev-parse HEAD
```

With CMake, the platform dependencies and the QGIS development environment already configured, use a separate build directory. These commands illustrate a Qt 5 build. Supply the platform-specific generator, toolchain and dependency paths described in the upstream guide where needed.

```sh
cmake -S . -B build-raster-flow -DBUILD_WITH_QT6=OFF -DENABLE_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-raster-flow --config Release --parallel 4
ctest --test-dir build-raster-flow -C Release --output-on-failure
```

Use a dedicated installation prefix and test profile. Keep the executable, QGIS libraries, Qt, GDAL, providers and Python bindings from a compatible build together. For a full source build the optimized joins are already in `src/analysis/processing`. The add-on below is optional.

### Validation scope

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
python raster-flow/tests/preview_frames.py after.json
python raster-flow/tests/preview_stress.py stress.json
```

Each script creates a temporary profile, uses generated in-memory layers and expects a **new output filename**. Keep assertions enabled. Use a separate process for each run. To compare against another build, run the same `preview_frames.py` with that build's Python environment and `before.json` as the output. Use the same Qt, fonts and platform backend.

```sh
python raster-flow/tests/compare.py before.json after.json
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
.\raster-flow\windows\build-provider.ps1 -ToolchainRoot D:\Toolchain -OutputDirectory D:\Build\pilot
```

The script compiles `provider.cpp` with the two join implementations from the fork. It creates `ltr_pilot` under the output directory and pins the freshly built DLL digest in that output copy. Copy just that generated plugin directory to the `python/plugins` directory of a disposable QGIS profile. Enable “LTR performance pilot” in the plugin manager. Confirm that the `ltrjoins` provider appears and disappears when unloaded. The two-thread option is off by default. The canvas fill optimization is selected at startup for a device pixel ratio of 2 or greater and checks viewport eligibility.

[windows/start.cmd](windows/start.cmd) is a launcher template for an existing compatible OSGeo4W-style runtime. Place it next to `App` and `Daten`. It expects `App/bin/qgis-ltr-bin.exe`, Qt 5, Python 3.12, GRASS 8.6 and the built plugin under `Daten/profiles/Raster/python/plugins/ltr_pilot`. The template sets environment variables for the child process. The repository does not bundle that runtime or a configured profile.

## Changes and licensing

The checkout retains the upstream [license](../COPYING), [Qt exception](../Exception_to_GPL_for_Qt.txt) and third-party notices. To inspect just the fork changes in a checkout with the upstream base available, run

```sh
git diff --stat f549f027cc62eca39d72d5c8f279ce722469d686 HEAD
```

If you distribute a compiled build, review the corresponding-source obligations in section 3 of the GPL and the terms of each dependency you ship. Keep build instructions, source revisions, patches and applicable notices together.
