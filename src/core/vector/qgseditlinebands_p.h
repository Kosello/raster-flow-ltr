// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  Internal dispatch for isolated parallel layer targets.
  This program is free software, licensed under the GNU GPL v2 or later.
 ***************************************************************************/
#ifndef QGSEDITLINEBANDS_P_H
#define QGSEDITLINEBANDS_P_H
class QgsMapLayerRenderer;
namespace QgsEditLineBands
{
  // Scoped to the call to render(), including early returns and exceptions.
  inline thread_local QgsMapLayerRenderer *isolatedRenderer = nullptr;
}
#endif
