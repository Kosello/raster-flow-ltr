// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  Recognition of simple rectangular label obstacles and map boundaries.
  This program is free software, licensed under the GNU GPL v2 or later.
 ***************************************************************************/
#ifndef QGSLABELRECTANGLE_P_H
#define QGSLABELRECTANGLE_P_H

#include "qgslinestring.h"
#include "qgspolygon.h"
#include <cmath>

namespace QgsLabelRectangle
{
  // Exact 2D coordinates only. Rotated, collapsed, open, curved or holed
  // geometries must take the ordinary geometry checks.
  inline bool isRectangle( const QgsAbstractGeometry *geometry )
  {
    if ( !geometry || geometry->wkbType() != Qgis::WkbType::Polygon )
      return false;
    const auto *polygon = static_cast<const QgsPolygon *>( geometry );
    if ( polygon->numInteriorRings() != 0 )
      return false;
    const auto *ring = qgsgeometry_cast<const QgsLineString *>( polygon->exteriorRing() );
    if ( !ring || ring->numPoints() != 5 )
      return false;
    const double *x = ring->xData();
    const double *y = ring->yData();
    return x[0] == x[4] && y[0] == y[4] && x[0] != x[2] && y[0] != y[2]
           && std::isfinite( x[2] - x[0] ) && std::isfinite( y[2] - y[0] )
           && ( ( x[0] == x[1] && x[2] == x[3] && y[0] == y[3] && y[1] == y[2] )
                || ( y[0] == y[1] && y[2] == y[3] && x[0] == x[3] && x[1] == x[2] ) );
  }
}
#endif
