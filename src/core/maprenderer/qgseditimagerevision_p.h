// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  Internal change counter for direct provider writes during buffered editing.
  This program is free software, licensed under the GNU GPL v2 or later.
 ***************************************************************************/
#ifndef QGSEDITIMAGEREVISION_P_H
#define QGSEDITIMAGEREVISION_P_H

#include <atomic>

// Direct provider writes can bypass both the undo stack and layer signals.
// A conservative miss after a write to another provider is harmless. No
// provider handles, feature data or paths are stored here.
namespace QgsEditImageRevision
{
  inline std::atomic<quint64> revision { 0 };

  inline void invalidate()
  {
    revision.fetch_add( 1, std::memory_order_relaxed );
  }

  inline quint64 current()
  {
    return revision.load( std::memory_order_relaxed );
  }
}

#endif
