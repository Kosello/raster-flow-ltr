// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  qgspreviewsource_p.h
  Immutable inputs to the QGIS canvas fallback transform.
  SPDX-License-Identifier: GPL-2.0-or-later
 ***************************************************************************/
#ifndef QGSPREVIEWSOURCE_P_H
#define QGSPREVIEWSOURCE_P_H

#include <QImage>

class QgsMapRendererCache;
class QgsMapToPixel;

// Only implicitly shared pixels and coordinates may outlive the cache lock.
// Workers must never dereference a layer, a renderer, or the canvas cache.
struct QgsPreviewIdentity
{
  qint64 key;
  QRectF target;
  QRectF source;
  bool direct = true;

  bool operator==( const QgsPreviewIdentity &other ) const
  {
    auto exact = []( const QRectF &a, const QRectF &b )
    {
      return a.x() == b.x() && a.y() == b.y() && a.width() == b.width() && a.height() == b.height();
    };
    return key == other.key && direct == other.direct
           && exact( source, other.source ) && exact( target, other.target );
  }
};

struct QgsPreviewSource
{
  QImage image;
  QRectF target;
  QRectF source;
  bool direct = true;

  static QgsPreviewSource capture( const QgsMapRendererCache &cache, const QString &key, const QgsMapToPixel &mtp, bool label = false );
  QgsPreviewIdentity identity() const { return { image.cacheKey(), target, source, direct }; }
  QImage render() const;
};

#endif
