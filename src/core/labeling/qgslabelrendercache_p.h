// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  Per-pass text layout reuse for the native vector label provider.
  This program is free software, licensed under the GNU GPL v2 or later.
 ***************************************************************************/
#ifndef QGSLABELRENDERCACHE_P_H
#define QGSLABELRENDERCACHE_P_H

#include "qgstextdocument.h"
#include "qgstextdocumentmetrics.h"
#include "qgstextformat.h"
#include <array>
#include <memory>

class QgsPalLayerSettings;
class QgsRenderContext;

// Owned by one drawRenderer call. Do not retain features, expressions,
// painter state or text from a previous map, scale, provider or layer.
struct QgsLabelRenderCache
{
  struct Layout
  {
    QString text;
    QgsTextDocument document;
    QgsTextDocumentMetrics metrics;
    QSizeF size;
    QSizeF rotatedSize;
    QRectF outerBounds;
  };

  const QgsPalLayerSettings *settings = nullptr;
  const QgsRenderContext *context = nullptr;
  QFont font;
  QgsTextFormat format;
  bool fontReady = false;
  std::array<std::unique_ptr<Layout>, 64> layouts;
  // A scoped rollback in the layer renderer also handles nested renders.
  inline static thread_local QgsLabelRenderCache *current = nullptr;
};

#endif
