<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/icons/glidegis-wordmark-light.svg">
  <img src="images/icons/glidegis-wordmark.svg" width="410" alt="GlideGIS">
</picture>

**An independent performance fork of [QGIS 3.44.17](https://github.com/qgis/QGIS/tree/final-3_44_17).** Development and testing have focused on Windows x64, Qt 5.15.13 and local files.

[Deutsch](glidegis/README.de.md) · [Roadmap](ROADMAP.md) · [Charts and posters](glidegis/visuals/README.md) · [Build and test](glidegis/BUILD.md) · [Measurements and limitations](glidegis/PERFORMANCE.md) · [Upstream README](README.upstream.md)

## GlideGIS Desktop

The Windows desktop is called <code>GlideGIS.exe</code>. The [portable launcher](glidegis/windows/Start%20GlideGIS.cmd) keeps its profile beside the application. See the [startup screen](images/splash/glidegis.png) and [Windows build instructions](glidegis/BUILD.md#windows-desktop).

## Why this repository exists

GlideGIS is for people who edit and inspect large maps all day. Imagine checking a building footprint against several overlapping aerial images. You zoom in, drag the map again before it finishes drawing, move a vertex and undo the edit. The goal is to keep each of those actions responsive, even when reading the imagery and drawing thousands of features takes seconds.

This fork keeps the QGIS 3.44.17 codebase as a fixed reference for testing changes to the renderer and data providers. It gives developers a place to reproduce a slowdown, compare implementations on the same project and inspect exactly what changed. The priority is reducing repeated waits during work. Application startup and small wins on isolated benchmarks come later.

| When you… | What the fork aims to do | How we check it |
| --- | --- | --- |
| Zoom or pan several times in a row | Cancel obsolete reads, show useful intermediate images and give the latest view priority | Measure pauses in the UI event loop separately from time to a finished map |
| Edit dense points, lines or buildings over imagery | Avoid redrawing unaffected layers while keeping selections, labels and edits current | Compare rendered images before and after edits, undo, scale changes and cancellation |
| Process large tables or spatial joins | Reduce unnecessary reads and repeated comparisons | Compare feature counts, matched and unmatched records, attributes and geometry |

**A faster result must still be correct.** We compare final images and data with the reference, track peak memory and repeat runs in alternating order. A shorter render time can hide a longer UI freeze. The [raster overview experiment](glidegis/PERFORMANCE.md#separate-experiment-and-open-work) shows why we report both. Compatibility with standard QGIS projects and data formats is a design goal. This repository does not introduce a separate project format.

**[Next on the roadmap](ROADMAP.md)** are faster raster previews when zoomed out and profiling dense building polygons. Detailed views and exports must stay accurate.

**AI-assisted development.** This fork was developed with the help of OpenAI Codex. It contributed to code analysis, implementation, automated tests, benchmark evaluation and documentation. These changes do not integrate an AI model or service into QGIS. Please review and test the code before production use.

> **Experimental source release.** This is an independent fork maintained by [Kosello](https://github.com/Kosello). This project is unaffiliated with QGIS.org. Use a separate profile and copies of projects while testing. The version number identifies the upstream base. Fixes from later QGIS releases are not automatically included.

## Performance at a glance

[![Raster and HiDPI pilots compared with QGIS 3.44.17 on six workloads](glidegis/visuals/overview.en.svg)](glidegis/visuals/README.md)

[All charts and both posters](glidegis/visuals/README.md) · [123 comparisons as CSV](glidegis/visuals/measurements.csv)

These historical Windows pilots were measured against stock QGIS. The Raster pilot reached 4.72× on the first large view of twelve GeoTIFFs and 1.35× on a repeat. The benefit varies with the task and cache state.

## What changes during navigation?

A user can pan again before the previous map has finished rendering. This branch reduces the work discarded on each move and the amount of work that runs on the UI thread.

| Area | Changes in this branch |
| --- | --- |
| [Map canvas previews](src/core/maprenderer/qgsmaprendererparalleljob.cpp) | Prepare transformed fallback images in the background. Reuse an intermediate frame only when all inputs are stable and match. Render active partial layers again. |
| [Local GeoTIFFs](src/core/providers/gdal/qgsgdalproviderbase.cpp) | On Windows, avoid redundant caching for eligible large local TIFFs under a specific GDAL configuration. Respond to cancellations during reads and reuse an overlapping read-only handle within the dataset limit. |
| [Vector editing](src/core/vector/qgsvectorlayerrenderer.cpp) | Reuse eligible unmodified layer images and split eligible rendering work across isolated targets. Fall back for unsupported styles and contexts. |
| [Labels](src/core/labeling/qgspallabeling.cpp) | Reuse text layouts within a rendering pass and optimize selected label placement and obstacle checks. |
| [Processing](src/analysis/processing/qgsalgorithmjoinbylocation.cpp) | Improve spatial join counting and index selection. Avoid unnecessary attributes for eligible [attribute joins](src/analysis/processing/qgsalgorithmjoinbyattribute.cpp). |
| Project and feature access | Reduce repeated expression work, XML processing and feature cache lookups. |

The optional [Windows pilot](glidegis/windows) exposes the two joins in a separate Processing group. A normal build of this branch already includes the changes to the native algorithms. The plugin also contains opt-in GUI controls, with a guarded canvas optimization enabled at high display scaling.

## How much did the preview change help?

With twelve overlapping RGB GeoTIFFs and thirteen vector layers, the median longest UI timer gap fell **from 184 ms to 65 ms** in a controlled desktop test. The complete map took **4.39 s instead of 4.75 s**. These measurements compare two consecutive builds of this fork. They describe a particular workload and a small sample. [See the individual runs, methodology and trade-offs](glidegis/PERFORMANCE.md).

The separate experiment with raster overviews changed some output pixels and lengthened a UI pause. **It is excluded from this branch.** The performance changes add no AI service, telemetry or external processing endpoint. Existing QGIS features and plugins retain their own network behavior.

## Get the source

```sh
git clone --single-branch https://github.com/Kosello/raster-flow-ltr.git GlideGIS
cd GlideGIS
```

Follow the [build guide](glidegis/BUILD.md) in a clean environment. This repository contains the full upstream source tree with the modifications applied. No application installer, prebuilt pilot DLL, user profile or XXL benchmark imagery is required to review the changes.

For reports, include the commit, OS, Qt and GDAL versions, display scale and steps to reproduce on synthetic or shareable data. Keep credentials, private paths and client projects out of reports.

## License and origin

Based on [QGIS commit f549f027](https://github.com/qgis/QGIS/commit/f549f027cc62eca39d72d5c8f279ce722469d686), tag `final-3_44_17`. The modified QGIS sources and new fork code are available under the **GNU General Public License, version 2 or later**. See [COPYING](COPYING), the [upstream Qt exception](Exception_to_GPL_for_Qt.txt) and individual file notices. Third-party components retain their respective licenses and attributions. The software is provided without warranty.

QGIS is a trademark of QGIS.org. Its name identifies the upstream project. [QGIS brand guidelines](https://qgis.org/community/organisation/guidelines/).
