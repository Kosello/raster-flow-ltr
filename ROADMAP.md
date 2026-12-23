# GlideGIS · Roadmap

[Project](README.md) · [Deutsch](glidegis/ROADMAP.de.md) · [Charts and posters](glidegis/visuals/README.md) · [Performance notes](glidegis/PERFORMANCE.md) · [Build and tests](glidegis/BUILD.md)

**The map should respond to the next input while it is still drawing.** We focus on repeated zooms, pans and edits in large projects. We prioritize delays that users encounter often and can reproduce. Measurements determine the order of work. Application startup and small isolated gains can wait.

## What comes next

**Investigate outstanding tests alongside performance work.** The [Windows rebuild](glidegis/BUILD.md#validation-scope) of QGIS Desktop 3.44.17 succeeded. Of 165 selected CTest entries, 132 passed and 33 failed. We will compare failures with an unmodified build under the same conditions to separate environment issues from regressions in the fork. Crashes and unexplained output differences need to be resolved before release.

### 1. Large imagery at small map scales

When navigating across twelve overlapping GeoTIFFs totaling 10.81 GB, the first useful preview should arrive sooner. The next experiment will read imagery at a resolution suited to the current view, then render the exact map in the background. Each new input should be able to cancel obsolete work.

| Previous overview experiment | Original rasters | With overviews |
| --- | ---: | ---: |
| Median wait after the last pan | 4.31 s | 1.40 s |
| Median of the longest UI gap per run | 51 ms | 115 ms |

The experiment also used the overview for the final image. At least one color channel differed in 18.28% of pixels. **This experiment is excluded from the fork.** The experiment leaves the time to an exact final render unknown. [Test setup and limitations](glidegis/PERFORMANCE.md#separate-experiment-and-open-work)

**Acceptance requires** an earlier useful preview, no increase in UI stalls when the exact image replaces it, and matching results for detailed views, analysis and exports.

### 2. Dense building polygons

A separate test of 13 vector layers took a median of 1.14 s. Omitting 129,560 residential buildings brought it to 0.52 s. That difference identifies where to profile. We will time feature access, geometry processing, symbol drawing and labeling separately. The comparison must retain every building, including selections, outlines and labels.

### 3. Editing, tables and long operations

- **Editing** · Select, move and undo edits in quick succession on physical displays at 125%, 150% and 200% scaling. Measure the first visible response separately from the completed redraw.
- **Attribute tables** · Measure time to first rows, scrolling, filtering and automatic column sizing at 100,000 features. Extend to one million where useful. Separate data access from painting cells.
- **Long operations** · Check responsiveness, cancellation, recovery and memory use during saves, GeoPackage reads and joins that write all output rows.

## Progress across eight phases

| Phase | Evidence so far | Next check |
| --- | --- | --- |
| 1 · Baseline | [123 comparisons across 14 groups](glidegis/visuals/README.md) document earlier Windows pilots. | Compare the current rebuild with stock using the same projects. |
| 2 · Build and correctness | Desktop, PyQGIS and Processing built. The desktop opened, zoomed and panned the 25-layer XXL project. | Classify the 33 outstanding CTest entries and rerun affected tests. |
| 3 · Joins | Changed match counting and index selection. 254 local checks passed. | Test full output and cancellation at scale. Report index creation time separately. |
| 4 · Map rendering | Changes to previews, raster reads, editing and labels are in the fork. 56 image comparisons and 24 cancellation checks passed. | Test raster previews and dense buildings as described above. |
| 5 · Memory and tables | Tested selected rows in the feature cache and count-only joins. | Track peak RAM and temporary storage during full output and long sessions. |
| 6 · Project files | Initial QGS and QGZ loading measurements are available. | Separate parsing, provider initialization and time to a usable map. Verify save, reopen and recovery from interrupted saves. |
| 7 · Compatibility | A local pilot was tested on project copies and common formats. | Exercise GeoPackage, Shapefile, GeoTIFF, plugins, Processing models, layouts, printing and exports on the rebuild. Test PostGIS and WMS where test services are available. |
| 8 · Windows packaging | Earlier pilots have local portable packages. | Test the rebuild with a separate profile on a second system. Verify that users can return to stock with the same project copies. |

## How we decide what to keep

- **Correctness first.** Compare final images, labels, geometry, attributes and match counts with known results. Give each intentional correction its own regression test.
- **Comparable runs.** Hold fixtures, settings and libraries constant. Alternate stock and candidate order. For new comparisons, plan two rounds with one warm-up and five measured runs per variant in each round. Keep slow samples visible and report unknown background load.
- **Visible stalls.** Aim for at least 50 actions per interactive scenario. Report median, 95th percentile, longest gap and time to the finished image. A Qt timer measures event processing. Verify visible feedback separately on a physical display.
- **Prioritization targets.** Aim for at least 20% lower median time or peak memory on the named workload in both rounds. Investigate repeatable control regressions above 5%. Correctness fixes stand on their regression tests. The targets are not performance guarantees.
- **Local processing.** Keep integrated AI, telemetry, new data transfers and additional persistent storage of project contents out of the optimizations. Existing QGIS networking features remain available.

## Later work

**GPU and OpenCL** are research topics. If computation dominates, compare hillshade, slope and aspect on CPU and GPU first. Include initialization, data transfer, NoData handling and fallback without a GPU. The benefit for ordinary 2D maps remains unproven.

**Maintenance and distribution.** GlideGIS now has its own [Windows icon](src/app/glidegis.ico), [startup screen](images/splash/glidegis.png) and desktop name. The welcome page and About dialog identify the QGIS base. When moving to a newer QGIS LTR, retest each change and retire changes already covered upstream or no longer beneficial.
