# Performance notes

[Project](../README.md) · [Deutsch](README.de.md) · [Build and test](BUILD.md)

[![Desktop and canvas gaps during rapid navigation](visuals/preview.en.svg)](visuals/README.md)

[All 14 test groups and posters](visuals/README.md) · [CSV](visuals/measurements.csv)

## What was measured

The main comparison isolates the change to intermediate images during a fast sequence of zooms and pans. “Navigation” was the preceding local pilot, already including the local TIFF and cancellation changes. “Preview” was the subsequent pilot used as the source for this branch. These labels identify local builds, not official QGIS releases.

| Test | Longest timer gap in each run | Median of those maxima | Gaps over 50 ms, total | Median time to finished image |
| --- | --- | ---: | ---: | ---: |
| Desktop, Navigation | 178.24 / 189.79 ms | 184.02 ms | 33 | 4.75 s |
| Desktop, Preview | 72.97 / 57.34 ms | 65.16 ms | 5 | 4.39 s |
| Canvas, Navigation | 223.96 / 196.38 / 221.29 ms | 221.29 ms | 52 | 5.03 s |
| Canvas, Preview | 54.87 / 58.60 / 55.41 ms | 55.41 ms | 6 | 4.88 s |

In the desktop runs, the median peak working set increased from 4.67 GB to 4.70 GB. The desktop application and the isolated canvas both used Qt's offscreen platform. A 10 ms Qt timer measured gaps in event processing. This measures neither physical monitor latency nor frame rate. A shorter maximum gap can make navigation easier even if the final draw takes several seconds.

### Test conditions

- QGIS 3.44.17 on Windows x64, Qt 5.15.13, GDAL 3.13.4. Parallel rendering, render caching and a 250 ms preview interval. OpenCL disabled. Separate profiles and processes. Other activity on the PC was not controlled.
- Synthetic map of 25 visible layers, including 13 vector layers and 12 overlapping, uncompressed RGB GeoTIFFs. Each raster measured 20,000 × 15,008 pixels. Total raster size was 10.81 GB. The sources had no overviews. Average downsampling was enabled.
- At 1,250 × 938 pixels, wait for the full initial view. Zoom by 0.90, pan by (40, 11) pixels at 135 ms, zoom by 1.08 at 290 ms, and pan by (31, −22) pixels at 480 ms. Each run cancelled three renders. Time to completion starts at the first input.
- The desktop order was Navigation, Preview, Preview, Navigation. The canvas order was Preview, Navigation, Navigation, Preview, Preview, Navigation. Compare like-for-like runs. Small samples and background load limit generalization. The synthetic XXL dataset is not included.
- Final image hashes agreed across variants within each test type. The [small independent tests](BUILD.md#2-run-the-synthetic-canvas-checks) cover controlled intermediate and final images, changing the cache, rotation, scaling and cancellation. The 56 image checks and 24 cancellation checks passed on the pilot builds.

## How the code limits work

The preview path is scoped to eligible parallel canvas passes with a cache, partial output, editing information and labeling. It skips second-pass masks, elevation shading and layers above labels. It requires at least four layers and four million aggregate layer pixels, and limits the output to 9 × 1,048,576 pixels.

After 100 ms of rendering, at most two additional threads can prepare fallback images from shared raster pixels and coordinates. These workers do not hold project or layer pointers. The cache matches source image identities and exact source and target rectangles. In-progress images prevent reuse of a complete intermediate frame. The transform pool has a shared 128 MiB budget. Retained source pixels, a composite frame per active job and temporary images can use additional memory. A cache miss can still require synchronous work.

The Windows TIFF optimization checks extensions, size (at least 64 MiB), fixed local drives and symlinks. The cache bypass targets an enabled GDAL VSI cache at the tested size of 1,000,000 bytes and respects thread-local overrides. Overlapping read-only handles share the existing dataset limit. The performance code does not create raster overviews.

## Separate experiment and open work

A later diagnostic compared the same Preview core with two source configurations. It used VRT wrappers with averaged external overviews at 1/8 and 1/16 of each dimension. In two reversed pairs, median time from the **last** pan to the finished image fell from 4.31 s to 1.40 s. This measurement starts later than the table above. Overview preparation took 17.54 s and 224 MB.

The median maximum timer gap increased from 51 ms to 115 ms. About 18.28% of output pixels differed in at least one channel. The largest channel difference was 6 on a 0–255 scale. This configuration is **not part of the fork**. A follow-up should measure a fast temporary view separately from an exact final render and check the transition between them.

In a separate vector diagnostic, rendering all 13 vector layers took 1.14 s, versus 0.52 s when 129,560 residential building features were omitted. This identifies a workload for future profiling. Omitting features is not an implemented optimization. Timings for individual layers cannot be added to predict parallel render time.
