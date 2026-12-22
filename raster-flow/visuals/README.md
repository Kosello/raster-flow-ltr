# Raster Flow LTR · Performance gallery

[Project](../../README.md) · [Deutsch](README.de.md) · [CSV data](measurements.csv) · [Download the interactive charts in German](https://raw.githubusercontent.com/Kosello/raster-flow-ltr/raster-flow-3.44/raster-flow/visuals/atlas.html)

**123 comparisons across 14 test groups.** Download [atlas.html](atlas.html) and open it locally. It works offline and includes filters, sorting, observation counts, paired results and P95 where available. In the CSV, the ratio divides the reference by the candidate. A missing ratio means zero events in the candidate. Values are medians per version except for total counts. The two P95 columns use the original unit. Run values and ratios for paired runs are space-separated within cells.

These are historical Windows pilot measurements on synthetic data collected before the full rebuild. Each chart names its own baseline. A 2× ratio halves the wait and 0.8× means a 25% longer wait. Background activity varied. Small differences may be noise. Never multiply results from separate experiments.

## 1 · Raster and vector work

![The Raster pilot reached 4.72× on the first large view and 1.35× on a repeat. HiDPI reached 2.77× for labeled points at 150% scaling.](overview.en.svg)

The large view sampled 6,000 × 4,480 pixels from each of twelve GeoTIFFs at 750 × 560 output pixels. Two runs per variant used reversed order. All 32 view images matched for the same task. The complete 25-layer map timed out after 40 seconds on stock with the default cache. We report no ratio for that timeout.

## 2 · Edit, select and undo

![27 editing comparisons with ratios from 1.22× to 1.72×.](edit.en.svg)

Each input interrupted a running redraw. Each case used 20 actions per build on a GeoPackage layer with 10,000 features. Timings include the redraw.

## 3 · Resolution and labels

![27 redraw comparisons. At 200% scaling the 4K polygon test reached 1.75×.](redraw.en.svg)

Per case and variant we measured 36 redraws at 1,440 × 900 logical pixels, 20 at 3,840 × 2,160 physical pixels or 14 with labels. The label test includes the entire render job. Across these and the three editing groups **1,170 of 1,170** image pairs matched.

## 4 · Pauses during edits

![Smooth reduced median longest pauses per edit by factors between 1.20 and 2.71 against HiDPI.](smooth.en.svg)

Of 936 actions per build, 433 on HiDPI and 41 on Smooth had a gap over 8 ms. The subsequent Flow pilot further reduced typical pauses at 200%. Some 125% cases regressed, including polygon edits at 0.83×. The optional Windows pilot enables this additional canvas change by default only at 200% and above.

## 5 · Four quick inputs

![The Desktop peak gap fell by a factor of 2.82 while the time to a complete map improved by a factor of 1.08.](preview.en.svg)

Two zooms and two pans in 480 ms. The median of the longest Desktop gaps fell from 184.02 to 65.16 ms, while median peak memory rose from 4.67 to 4.70 GB. [See the individual runs and setup](../PERFORMANCE.md). The separate two-input test used a 500 ms interval and a 690 × 244 canvas with a different baseline. Both tests measured Qt event processing offscreen. They cannot establish physical frame rates.

## 6 · Early measurements and special cases

![The nine archived pilot ratios include project parsing, navigating twelve vector layers and four special cases on a separate scale.](early.en.svg)

The [early chart](tempo.html) is archived separately. Project loading excludes application startup. The 42.7× result counts matches for two 3,200-row tables sharing one key, without emitting joined rows. The symbol case draws six rotated markers per point. Later HiDPI controls with four threads reached 26.92× for generated markers and 1.36× for simple symbols.

The attribute table group tests selected rows in a partially populated cache with 10,000 or 100,000 IDs and 100 additional features outside it. A direct lookup avoids the table model. Its ratio cannot predict the cost of opening an entire table.

## Posters

| Early pilots vs stock | Navigation vs Preview |
| --- | --- |
| [![Early pilot poster](tempo.png)](tempo.png) | [![Large raster navigation poster](xxl.png)](xxl.png) |

The terrain illustrations were generated with AI. The benchmarks supply the figures. The artwork does not depict QGIS screenshots.
