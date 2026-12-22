// Raster Flow LTR: modified 2026-12-22 for the QGIS 3.44.17 performance fork.
/***************************************************************************
  qgsvectorlayerrenderer.cpp
  --------------------------------------
  Date                 : December 2013
  Copyright            : (C) 2013 by Martin Dobias
  Email                : wonder dot sk at gmail dot com
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsvectorlayerrenderer.h"

#include "qgsmessagelog.h"
#include "qgspallabeling.h"
#include "qgsrenderer.h"
#include "qgsrendercontext.h"
#include "qgssinglesymbolrenderer.h"
#include "qgssymbollayer.h"
#include "qgssymbol.h"
#include "qgsvectorlayer.h"
#include "qgsvectorlayerdiagramprovider.h"
#include "qgsvectorlayerfeatureiterator.h"
#include "qgsvectorlayerlabeling.h"
#include "qgsvectorlayerlabelprovider.h"
#include "qgspainteffect.h"
#include "qgsfeaturefilterprovider.h"
#include "qgsexception.h"
#include "qgslabelsink.h"
#include "qgslogger.h"
#include "qgssettingsregistrycore.h"
#include "qgsexpressioncontextutils.h"
#include "qgsrenderedfeaturehandlerinterface.h"
#include "qgsvectorlayerselectionproperties.h"
#include "qgsvectorlayertemporalproperties.h"
#include "qgsmapclippingutils.h"
#include "qgsfeaturerenderergenerator.h"
#include "qgssettingsentryimpl.h"
#include "qgsruntimeprofiler.h"
#include "qgsapplication.h"
#include "qgseditlinebands_p.h"
#include "qgslabelrendercache_p.h"
#include <QScopedValueRollback>
#include "qgsfillsymbol.h"
#include "qgsfillsymbollayer.h"
#include "qgsmarkersymbol.h"
#include "qgsmarkersymbollayer.h"
#include "qgssymbolrendercontext.h"
#include "qgslinesymbol.h"
#include "qgslinesymbollayer.h"
#include <QSemaphore>
#include <QThreadPool>
#include <exception>

#include <QPicture>
#include <QTimer>
#include <QThread>

QgsVectorLayerRenderer::QgsVectorLayerRenderer( QgsVectorLayer *layer, QgsRenderContext &context )
  : QgsMapLayerRenderer( layer->id(), &context )
  , mFeedback( std::make_unique< QgsFeedback >() )
  , mLayer( layer )
  , mLayerName( layer->name() )
  , mFields( layer->fields() )
  , mSource( std::make_unique< QgsVectorLayerFeatureSource >( layer ) )
  , mNoSetLayerExpressionContext( layer->customProperty( QStringLiteral( "_noset_layer_expression_context" ) ).toBool() )
  , mEnableProfile( context.flags() & Qgis::RenderContextFlag::RecordProfile )
{
  QElapsedTimer timer;
  timer.start();
  std::unique_ptr< QgsFeatureRenderer > mainRenderer( layer->renderer() ? layer->renderer()->clone() : nullptr );

  QgsVectorLayerSelectionProperties *selectionProperties = qobject_cast< QgsVectorLayerSelectionProperties * >( layer->selectionProperties() );
  switch ( selectionProperties->selectionRenderingMode() )
  {
    case Qgis::SelectionRenderingMode::Default:
      break;

    case Qgis::SelectionRenderingMode::CustomColor:
    {
      // overwrite default selection color if layer has a specific selection color set
      const QColor layerSelectionColor = selectionProperties->selectionColor();
      if ( layerSelectionColor.isValid() )
        context.setSelectionColor( layerSelectionColor );
      break;
    }

    case Qgis::SelectionRenderingMode::CustomSymbol:
    {
      if ( QgsSymbol *selectionSymbol =  qobject_cast< QgsVectorLayerSelectionProperties * >( layer->selectionProperties() )->selectionSymbol() )
        mSelectionSymbol.reset( selectionSymbol->clone() );
      break;
    }
  }

  if ( !mainRenderer )
    return;

  QList< const QgsFeatureRendererGenerator * > generators = layer->featureRendererGenerators();
  std::sort( generators.begin(), generators.end(), []( const QgsFeatureRendererGenerator * g1, const QgsFeatureRendererGenerator * g2 )
  {
    return g1->level() < g2->level();
  } );

  bool insertedMainRenderer = false;
  double prevLevel = std::numeric_limits< double >::lowest();
  // cppcheck-suppress danglingLifetime
  mRenderer = mainRenderer.get();
  for ( const QgsFeatureRendererGenerator *generator : std::as_const( generators ) )
  {
    if ( generator->level() >= 0 && prevLevel < 0 && !insertedMainRenderer )
    {
      // insert main renderer when level changes from <0 to >0
      mRenderers.emplace_back( std::move( mainRenderer ) );
      insertedMainRenderer = true;
    }
    mRenderers.emplace_back( generator->createRenderer() );
    prevLevel = generator->level();
  }
  // cppcheck-suppress accessMoved
  if ( mainRenderer )
  {
    // cppcheck-suppress accessMoved
    mRenderers.emplace_back( std::move( mainRenderer ) );
  }

  mSelectedFeatureIds = layer->selectedFeatureIds();

  mDrawVertexMarkers = nullptr != layer->editBuffer();

  mGeometryType = layer->geometryType();

  mFeatureBlendMode = layer->featureBlendMode();

  if ( context.isTemporal() )
  {
    QgsVectorLayerTemporalContext temporalContext;
    temporalContext.setLayer( layer );
    mTemporalFilter = qobject_cast< const QgsVectorLayerTemporalProperties * >( layer->temporalProperties() )->createFilterString( temporalContext, context.temporalRange() );
    QgsDebugMsgLevel( "Rendering with Temporal Filter: " + mTemporalFilter, 2 );
  }

  // if there's already a simplification method specified via the context, we respect that. Otherwise, we fall back
  // to the layer's individual setting
  if ( renderContext()->vectorSimplifyMethod().simplifyHints() != Qgis::VectorRenderingSimplificationFlags( Qgis::VectorRenderingSimplificationFlag::NoSimplification ) )
  {
    mSimplifyMethod = renderContext()->vectorSimplifyMethod();
    mSimplifyGeometry = renderContext()->vectorSimplifyMethod().simplifyHints() & Qgis::VectorRenderingSimplificationFlag::GeometrySimplification ||
                        renderContext()->vectorSimplifyMethod().simplifyHints() & Qgis::VectorRenderingSimplificationFlag::FullSimplification;
  }
  else
  {
    mSimplifyMethod = layer->simplifyMethod();
    mSimplifyGeometry = layer->simplifyDrawingCanbeApplied( *renderContext(), Qgis::VectorRenderingSimplificationFlag::GeometrySimplification );
  }

  mVertexMarkerOnlyForSelection = QgsSettingsRegistryCore::settingsDigitizingMarkerOnlyForSelected->value();

  QString markerTypeString = QgsSettingsRegistryCore::settingsDigitizingMarkerStyle->value();
  if ( markerTypeString == QLatin1String( "Cross" ) )
  {
    mVertexMarkerStyle = Qgis::VertexMarkerType::Cross;
  }
  else if ( markerTypeString == QLatin1String( "SemiTransparentCircle" ) )
  {
    mVertexMarkerStyle = Qgis::VertexMarkerType::SemiTransparentCircle;
  }
  else
  {
    mVertexMarkerStyle = Qgis::VertexMarkerType::NoMarker;
  }

  mVertexMarkerSize = QgsSettingsRegistryCore::settingsDigitizingMarkerSizeMm->value();

  // cppcheck-suppress danglingLifetime
  QgsDebugMsgLevel( "rendering v2:\n  " + mRenderer->dump(), 2 );

  if ( mDrawVertexMarkers )
  {
    // set editing vertex markers style (main renderer only)
    mRenderer->setVertexMarkerAppearance( mVertexMarkerStyle, mVertexMarkerSize );
  }

  for ( const std::unique_ptr< QgsFeatureRenderer > &renderer : mRenderers )
  {
    mAttrNames.unite( renderer->usedAttributes( context ) );
  }
  if ( context.hasRenderedFeatureHandlers() )
  {
    const QList< QgsRenderedFeatureHandlerInterface * > handlers = context.renderedFeatureHandlers();
    for ( QgsRenderedFeatureHandlerInterface *handler : handlers )
      mAttrNames.unite( handler->usedAttributes( layer, context ) );
  }

  //register label and diagram layer to the labeling engine
  prepareLabeling( layer, mAttrNames );
  prepareDiagrams( layer, mAttrNames );

  mClippingRegions = QgsMapClippingUtils::collectClippingRegionsForLayer( context, layer );

  if ( std::any_of( mRenderers.begin(), mRenderers.end(), []( const auto & renderer ) { return renderer->forceRasterRender(); } ) )
  {
    //raster rendering is forced for this layer
    mForceRasterRender = true;
  }

  const bool allowFlattening = context.rasterizedRenderingPolicy() != Qgis::RasterizedRenderingPolicy::ForceVector;
  if ( allowFlattening &&
       ( ( layer->blendMode() != QPainter::CompositionMode_SourceOver )
         || ( layer->featureBlendMode() != QPainter::CompositionMode_SourceOver )
         || ( !qgsDoubleNear( layer->opacity(), 1.0 ) ) ) )
  {
    //layer properties require rasterization
    mForceRasterRender = true;
  }

  mReadyToCompose = false;
  mPreparationTime = timer.elapsed();
}

QgsVectorLayerRenderer::~QgsVectorLayerRenderer() = default;

void QgsVectorLayerRenderer::setLayerRenderingTimeHint( int time )
{
  mRenderTimeHint = time;
}

QgsFeedback *QgsVectorLayerRenderer::feedback() const
{
  return mFeedback.get();
}

bool QgsVectorLayerRenderer::forceRasterRender() const
{
  return mForceRasterRender;
}

Qgis::MapLayerRendererFlags QgsVectorLayerRenderer::flags() const
{
  Qgis::MapLayerRendererFlags res;
  if ( mRenderer && mRenderer->flags().testFlag( Qgis::FeatureRendererFlag::AffectsLabeling ) )
    res.setFlag( Qgis::MapLayerRendererFlag::AffectsLabeling );
  return res;
}

bool QgsVectorLayerRenderer::render()
{
  if ( mGeometryType == Qgis::GeometryType::Null || mGeometryType == Qgis::GeometryType::Unknown )
  {
    mReadyToCompose = true;
    return true;
  }

  if ( mRenderers.empty() )
  {
    mReadyToCompose = true;
    mErrors.append( QObject::tr( "No renderer for drawing." ) );
    return false;
  }

  std::unique_ptr< QgsScopedRuntimeProfile > profile;
  if ( mEnableProfile )
  {
    profile = std::make_unique< QgsScopedRuntimeProfile >( mLayerName, QStringLiteral( "rendering" ), layerId() );
    if ( mPreparationTime > 0 )
      QgsApplication::profiler()->record( QObject::tr( "Create renderer" ), mPreparationTime / 1000.0, QStringLiteral( "rendering" ) );
  }

  // if the previous layer render was relatively quick (e.g. less than 3 seconds), the we show any previously
  // cached version of the layer during rendering instead of the usual progressive updates
  if ( mRenderTimeHint > 0 && mRenderTimeHint <= MAX_TIME_TO_USE_CACHED_PREVIEW_IMAGE )
  {
    mBlockRenderUpdates = true;
    mElapsedTimer.start();
  }

  bool res = true;
  int rendererIndex = 0;
  for ( const std::unique_ptr< QgsFeatureRenderer > &renderer : mRenderers )
  {
    if ( mFeedback->isCanceled() || !res )
    {
      break;
    }
    res = renderInternal( renderer.get(), rendererIndex++ ) && res;
  }

  mReadyToCompose = true;
  return res && !renderContext()->renderingStopped();
}

bool QgsVectorLayerRenderer::renderInternal( QgsFeatureRenderer *renderer, int rendererIndex )
{
  const bool isMainRenderer = renderer == mRenderer;

  QgsRenderContext &context = *renderContext();
  context.setSymbologyReferenceScale( renderer->referenceScale() );

  if ( renderer->type() == QLatin1String( "nullSymbol" ) )
  {
    // a little shortcut for the null symbol renderer - most of the time it is not going to render anything
    // so we can even skip the whole loop to fetch features
    if ( !isMainRenderer ||
         ( !mDrawVertexMarkers && !mLabelProvider && !mDiagramProvider && mSelectedFeatureIds.isEmpty() ) )
      return true;
  }

  std::unique_ptr< QgsScopedRuntimeProfile > preparingProfile;
  if ( mEnableProfile )
  {
    QString title;
    if ( mRenderers.size() > 1 )
      title = QObject::tr( "Preparing render %1" ).arg( rendererIndex + 1 );
    else
      title = QObject::tr( "Preparing render" );
    preparingProfile = std::make_unique< QgsScopedRuntimeProfile >( title, QStringLiteral( "rendering" ) );
  }

  QgsScopedQPainterState painterState( context.painter() );

  bool usingEffect = false;
  if ( renderer->paintEffect() && renderer->paintEffect()->enabled() )
  {
    usingEffect = true;
    renderer->paintEffect()->begin( context );
  }

  // Per feature blending mode
  if ( context.rasterizedRenderingPolicy() != Qgis::RasterizedRenderingPolicy::ForceVector
       && mFeatureBlendMode != QPainter::CompositionMode_SourceOver )
  {
    // set the painter to the feature blend mode, so that features drawn
    // on this layer will interact and blend with each other
    context.painter()->setCompositionMode( mFeatureBlendMode );
  }

  renderer->startRender( context, mFields );

  if ( renderer->canSkipRender() )
  {
    // nothing to draw for now...
    renderer->stopRender( context );
    return true;
  }

  QString rendererFilter = renderer->filter( mFields );

  QgsRectangle requestExtent = context.extent();
  if ( !mClippingRegions.empty() )
  {
    mClipFilterGeom = QgsMapClippingUtils::calculateFeatureRequestGeometry( mClippingRegions, context, mApplyClipFilter );
    requestExtent = requestExtent.intersect( mClipFilterGeom.boundingBox() );

    mClipFeatureGeom = QgsMapClippingUtils::calculateFeatureIntersectionGeometry( mClippingRegions, context, mApplyClipGeometries );

    bool needsPainterClipPath = false;
    const QPainterPath path = QgsMapClippingUtils::calculatePainterClipRegion( mClippingRegions, context, Qgis::LayerType::Vector, needsPainterClipPath );
    if ( needsPainterClipPath )
      context.painter()->setClipPath( path, Qt::IntersectClip );

    mLabelClipFeatureGeom = QgsMapClippingUtils::calculateLabelIntersectionGeometry( mClippingRegions, context, mApplyLabelClipGeometries );

    if ( mDiagramProvider )
      mDiagramProvider->setClipFeatureGeometry( mLabelClipFeatureGeom );
  }

  renderer->modifyRequestExtent( requestExtent, context );

  QgsFeatureRequest featureRequest = QgsFeatureRequest()
                                     .setFilterRect( requestExtent )
                                     .setSubsetOfAttributes( mAttrNames, mFields )
                                     .setExpressionContext( context.expressionContext() );
  if ( renderer->orderByEnabled() )
  {
    featureRequest.setOrderBy( renderer->orderBy() );
  }

  const QgsFeatureFilterProvider *featureFilterProvider = context.featureFilterProvider();
  if ( featureFilterProvider )
  {
    featureFilterProvider->filterFeatures( mLayer, featureRequest );
  }
  if ( !rendererFilter.isEmpty() && rendererFilter != QLatin1String( "TRUE" ) )
  {
    featureRequest.combineFilterExpression( rendererFilter );
  }
  if ( !mTemporalFilter.isEmpty() )
  {
    featureRequest.combineFilterExpression( mTemporalFilter );
  }

  if ( renderer->usesEmbeddedSymbols() )
  {
    featureRequest.setFlags( featureRequest.flags() | Qgis::FeatureRequestFlag::EmbeddedSymbols );
  }

  // enable the simplification of the geometries (Using the current map2pixel context) before send it to renderer engine.
  if ( mSimplifyGeometry )
  {
    double map2pixelTol = mSimplifyMethod.threshold();
    bool validTransform = true;

    const QgsMapToPixel &mtp = context.mapToPixel();
    map2pixelTol *= mtp.mapUnitsPerPixel();
    const QgsCoordinateTransform ct = context.coordinateTransform();

    // resize the tolerance using the change of size of an 1-BBOX from the source CoordinateSystem to the target CoordinateSystem
    if ( ct.isValid() && !ct.isShortCircuited() )
    {
      try
      {
        QgsCoordinateTransform toleranceTransform = ct;
        QgsPointXY center = context.extent().center();
        double rectSize = toleranceTransform.sourceCrs().mapUnits() == Qgis::DistanceUnit::Degrees ? 0.0008983 /* ~100/(40075014/360=111319.4833) */ : 100;

        QgsRectangle sourceRect = QgsRectangle( center.x(), center.y(), center.x() + rectSize, center.y() + rectSize );
        toleranceTransform.setBallparkTransformsAreAppropriate( true );
        QgsRectangle targetRect = toleranceTransform.transform( sourceRect );

        QgsDebugMsgLevel( QStringLiteral( "Simplify - SourceTransformRect=%1" ).arg( sourceRect.toString( 16 ) ), 4 );
        QgsDebugMsgLevel( QStringLiteral( "Simplify - TargetTransformRect=%1" ).arg( targetRect.toString( 16 ) ), 4 );

        if ( !sourceRect.isEmpty() && sourceRect.isFinite() && !targetRect.isEmpty() && targetRect.isFinite() )
        {
          QgsPointXY minimumSrcPoint( sourceRect.xMinimum(), sourceRect.yMinimum() );
          QgsPointXY maximumSrcPoint( sourceRect.xMaximum(), sourceRect.yMaximum() );
          QgsPointXY minimumDstPoint( targetRect.xMinimum(), targetRect.yMinimum() );
          QgsPointXY maximumDstPoint( targetRect.xMaximum(), targetRect.yMaximum() );

          double sourceHypothenuse = std::sqrt( minimumSrcPoint.sqrDist( maximumSrcPoint ) );
          double targetHypothenuse = std::sqrt( minimumDstPoint.sqrDist( maximumDstPoint ) );

          QgsDebugMsgLevel( QStringLiteral( "Simplify - SourceHypothenuse=%1" ).arg( sourceHypothenuse ), 4 );
          QgsDebugMsgLevel( QStringLiteral( "Simplify - TargetHypothenuse=%1" ).arg( targetHypothenuse ), 4 );

          if ( !qgsDoubleNear( targetHypothenuse, 0.0 ) )
            map2pixelTol *= ( sourceHypothenuse / targetHypothenuse );
        }
      }
      catch ( QgsCsException &cse )
      {
        QgsMessageLog::logMessage( QObject::tr( "Simplify transform error caught: %1" ).arg( cse.what() ), QObject::tr( "CRS" ) );
        validTransform = false;
      }
    }

    if ( validTransform )
    {
      QgsSimplifyMethod simplifyMethod;
      simplifyMethod.setMethodType( QgsSimplifyMethod::OptimizeForRendering );
      simplifyMethod.setTolerance( map2pixelTol );
      simplifyMethod.setThreshold( mSimplifyMethod.threshold() );
      simplifyMethod.setForceLocalOptimization( mSimplifyMethod.forceLocalOptimization() );
      featureRequest.setSimplifyMethod( simplifyMethod );

      QgsVectorSimplifyMethod vectorMethod = mSimplifyMethod;
      vectorMethod.setTolerance( map2pixelTol );
      context.setVectorSimplifyMethod( vectorMethod );
    }
    else
    {
      QgsVectorSimplifyMethod vectorMethod;
      vectorMethod.setSimplifyHints( Qgis::VectorRenderingSimplificationFlag::NoSimplification );
      context.setVectorSimplifyMethod( vectorMethod );
    }
  }
  else
  {
    QgsVectorSimplifyMethod vectorMethod;
    vectorMethod.setSimplifyHints( Qgis::VectorRenderingSimplificationFlag::NoSimplification );
    context.setVectorSimplifyMethod( vectorMethod );
  }

  featureRequest.setFeedback( mFeedback.get() );
  // also set the interruption checker for the expression context, in case the renderer uses some complex expression
  // which could benefit from early exit paths...
  context.expressionContext().setFeedback( mFeedback.get() );

  std::unique_ptr< QgsScopedRuntimeProfile > preparingFeatureItProfile;
  if ( mEnableProfile )
  {
    preparingFeatureItProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Prepare feature iteration" ), QStringLiteral( "rendering" ) );
  }

  QgsFeatureIterator fit = mSource->getFeatures( featureRequest );
  // Attach an interruption checker so that iterators that have potentially
  // slow fetchFeature() implementations, such as in the WFS provider, can
  // check it, instead of relying on just the mContext.renderingStopped() check
  // in drawRenderer()

  fit.setInterruptionChecker( mFeedback.get() );

  preparingFeatureItProfile.reset();
  preparingProfile.reset();

  std::unique_ptr< QgsScopedRuntimeProfile > renderingProfile;
  if ( mEnableProfile )
  {
    renderingProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Rendering" ), QStringLiteral( "rendering" ) );
  }

  if ( ( renderer->capabilities() & QgsFeatureRenderer::SymbolLevels ) && renderer->usingSymbolLevels() )
    drawRendererLevels( renderer, fit );
  else
    drawRenderer( renderer, fit );

  if ( !fit.isValid() )
  {
    mErrors.append( QStringLiteral( "Data source invalid" ) );
  }

  if ( usingEffect )
  {
    renderer->paintEffect()->end( context );
  }

  context.expressionContext().setFeedback( nullptr );
  return true;
}


namespace
{
  QgsSymbol *simpleEditSymbol( QgsFeatureRenderer *renderer, QgsRenderContext &context )
  {
    QPainter *p = context.painter();
    if ( !p || !p->isActive() || p->hasClipping()
         || p->opacity() != 1 || p->compositionMode() != QPainter::CompositionMode_SourceOver
         || p->brush().style() != Qt::NoBrush || !context.coordinateTransform().isShortCircuited() || context.mapToPixel().mapRotation() != 0
         || context.hasRenderedFeatureHandlers() || context.featureFilterProvider() || context.maskPainter()
         || !context.disabledSymbolLayersV2().isEmpty() || !context.featureClipGeometry().isEmpty()
         || context.testFlag( Qgis::RenderContextFlag::SkipSymbolRendering )
         || typeid( *renderer ) != typeid( QgsSingleSymbolRenderer )
         || ( renderer->paintEffect() && renderer->paintEffect()->enabled() )
         || renderer->dataDefinedProperties().hasActiveProperties() || renderer->referenceScale() > 0 )
      return nullptr;
    const QImage *img = dynamic_cast<const QImage *>( p->device() );
    if ( !img || img->width() < 512 || img->format() != QImage::Format_ARGB32_Premultiplied )
      return nullptr;
    // The device transform must consist solely of Qt's native DPI scale.
    // Geometry and symbol sizes remain in logical painter coordinates.
    const qreal scale = img->devicePixelRatioF();
    if ( ( scale != 1 && scale != 1.25 && scale != 1.5 && scale != 2 )
         || scale != context.devicePixelRatio() || p->deviceTransform() != QTransform::fromScale( scale, scale )
         || img->sizeInBytes() > ( scale == 1 ? 12 : 36 ) * 1024 * 1024 )
      return nullptr;
    QgsSymbol *symbol = static_cast<QgsSingleSymbolRenderer *>( renderer )->symbol();
    if ( !symbol || symbol->symbolLayerCount() != 1
         || symbol->hasDataDefinedProperties() || symbol->animationSettings().isAnimated()
         || ( symbol->bufferSettings() && symbol->bufferSettings()->enabled() ) )
      return nullptr;
    const QgsSymbolLayer *sl = symbol->symbolLayer( 0 );
    if ( !sl || !sl->enabled() || !context.isSymbolLayerEnabled( sl ) || sl->hasDataDefinedProperties()
         || context.symbolLayerHasClipGeometries( sl->id() ) || ( sl->paintEffect() && sl->paintEffect()->enabled() ) )
      return nullptr;
    return symbol;
  }

  struct EditShape
  {
    QgsFeature feature;
    double left;
    double right;
    bool selected;
    bool marker;
  };

  // Shared between all high-DPI layer jobs. Never wait for another job
  // to release its images from inside the global rendering thread pool.
  QSemaphore sScaledBandBytes( 64 * 1024 * 1024 );

  // Paint bounded blocks from a single iterator in disjoint columns. Each
  // pixel sees the original feature order, including at crossings.
  class EditShapeBatch
  {
    public:
      static bool supported( QgsSymbol *symbol, Qgis::GeometryType type, QgsRenderContext &context, double markerSize )
      {
        const double marker = context.convertToPainterUnits( markerSize, Qgis::RenderUnit::Millimeters );
        if ( !std::isfinite( marker ) || marker < 0 || marker > 16 )
          return false;
        const QgsSymbolLayer *sl = symbol->symbolLayer( 0 );
        if ( type == Qgis::GeometryType::Polygon && typeid( *symbol ) == typeid( QgsFillSymbol ) && typeid( *sl ) == typeid( QgsSimpleFillSymbolLayer ) )
        {
          const auto *fill = static_cast<const QgsSimpleFillSymbolLayer *>( sl );
          const double width = context.convertToPainterUnits( fill->strokeWidth(), fill->strokeWidthUnit(), fill->strokeWidthMapUnitScale() );
          return fill->brushStyle() == Qt::SolidPattern && fill->offset().isNull()
                 && ( fill->strokeStyle() == Qt::NoPen || fill->strokeStyle() == Qt::SolidLine )
                 && ( fill->penJoinStyle() == Qt::BevelJoin || fill->penJoinStyle() == Qt::RoundJoin )
                 && width >= 0 && width <= 12;
        }
        if ( type != Qgis::GeometryType::Line || typeid( *symbol ) != typeid( QgsLineSymbol ) || typeid( *sl ) != typeid( QgsSimpleLineSymbolLayer ) )
          return false;
        const auto *line = static_cast<const QgsSimpleLineSymbolLayer *>( sl );
        const double width = context.convertToPainterUnits( line->width(), line->widthUnit(), line->widthMapUnitScale() );
        return line->penStyle() == Qt::SolidLine && !line->useCustomDashPattern()
               && ( line->penJoinStyle() == Qt::BevelJoin || line->penJoinStyle() == Qt::RoundJoin )
               && line->offset() == 0 && line->trimDistanceStart() == 0 && line->trimDistanceEnd() == 0
               && width >= 0 && width <= 12;
      }

      EditShapeBatch( QgsRenderContext &context, QgsFeatureRenderer *renderer, const QgsFields &fields,
                     Qgis::VertexMarkerType markerType, double markerSize, bool setFeature, Qgis::GeometryType type )
        : mContext( context ), mRenderer( renderer ), mFields( fields ), mMarkerType( markerType ),
          mMarkerSize( markerSize ), mSetFeature( setFeature ), mType( type ),
          mDeviceScale( context.painter()->device()->devicePixelRatioF() )
      {
        mElapsed.start();
        mItems.reserve( BLOCK_SIZE );
      }

      ~EditShapeBatch()
      {
        // Also join on exceptions during iteration or cloning.
        join();
      }

      bool append( const QgsFeature &feature, bool selected, bool marker )
      {
        const QgsGeometry geom = feature.geometry();
        const Qgis::WkbType wkb = geom.wkbType();
        // For slow providers or unusually large frames return to progressive
        // rendering, so previews are never held back by a long input stream.
        if ( ( mItems.size() % 128 == 0 && mElapsed.elapsed() >= 120 )
             || ( mType == Qgis::GeometryType::Polygon
                  ? wkb != Qgis::WkbType::Polygon && wkb != Qgis::WkbType::MultiPolygon
                  : wkb != Qgis::WkbType::LineString && wkb != Qgis::WkbType::MultiLineString )
             || geom.constGet()->nCoordinates() > 1024 )
          return false;
        const int bytes = feature.approximateMemoryUsage();
        if ( bytes < 0 || ( mBytes += bytes ) > 4 * 1024 * 1024 )
          return false;
        const QgsRectangle bounds = geom.boundingBox();
        if ( !bounds.isFinite() || bounds.isNull() )
          return false;
        // No rotation or reprojection. Include the maximum stroke and
        // vertex marker footprint plus a margin for antialiasing.
        const QgsMapToPixel &map = mContext.mapToPixel();
        const double left = ( map.transform( bounds.xMinimum(), bounds.yMinimum() ).x() - ( marker ? 20 : 14 ) ) * mDeviceScale;
        const double right = ( map.transform( bounds.xMaximum(), bounds.yMaximum() ).x() + ( marker ? 20 : 14 ) ) * mDeviceScale;
        if ( !std::isfinite( left ) || !std::isfinite( right ) || left < -1e6 || right > 1e6 )
          return false;
        // A few wide features may span several bands. Avoid duplicating work
        // on a layer dominated by such features.
        if ( right - left > mContext.painter()->device()->width() / 3 && ++mWide > 64 )
          return false;
        mItems.push_back( { feature, left, right, selected, marker } );
        if ( mItems.size() == BLOCK_SIZE )
        {
          dispatch();
          if ( mError )
            std::rethrow_exception( mError );
        }
        return true;
      }

      void flush()
      {
        if ( !mItems.empty() && !mContext.renderingStopped() )
          dispatch();
        join();
        if ( mError )
          std::rethrow_exception( mError );
        if ( mBands.empty() || mContext.renderingStopped() )
          return;
        QPainter *painter = mContext.painter();
        QgsScopedQPainterState save( painter );
        painter->setCompositionMode( QPainter::CompositionMode_Source );
        // Band edges are integer device pixels, including at fractional
        // display scales. Blit exactly once without scaling the source.
        if ( mDeviceScale != 1 )
          painter->scale( 1.0 / mDeviceScale, 1.0 / mDeviceScale );
        for ( const auto &band : mBands )
        {
          const QRect rect( band->first, 0, band->last - band->first, band->image.height() );
          painter->drawImage( rect, band->image, rect );
        }
      }

    private:
      // One block can be in flight while the caller reads the next one.
      static constexpr size_t BLOCK_SIZE = 1024;
      struct Band
      {
        int reserved = 0;
        ~Band()
        {
          if ( reserved )
          {
            image = QImage();
            sScaledBandBytes.release( reserved );
          }
        }

        QImage image;
        int first = 0;
        int last = 0;
        std::unique_ptr<QgsFeatureRenderer> renderer;
        std::unique_ptr<QgsRenderContext> context;
        QSemaphore done;
        bool started = false;
        std::exception_ptr error;
      };

      void prepare()
      {
        mPrepared = true;
        QThreadPool *pool = QThreadPool::globalInstance();
        const QImage &target = *static_cast<const QImage *>( mContext.painter()->device() );
        mWidth = target.width();
        if ( mItems.size() < 768 )
          return;
        const int budget = mDeviceScale == 1 ? 24 * 1024 * 1024 : sScaledBandBytes.available();
        const int workers = std::min( { 3, pool->maxThreadCount() - pool->activeThreadCount(),
                                        static_cast<int>( budget / target.sizeInBytes() ),
                                        static_cast<int>( mItems.size() / 300 ) } );
        mHints = mContext.painter()->renderHints();
        for ( int i = 0; i < workers; ++i )
        {
          auto band = std::make_shared<Band>();
          if ( mDeviceScale != 1 )
          {
            const int bytes = static_cast<int>( target.sizeInBytes() );
            if ( !sScaledBandBytes.tryAcquire( bytes ) )
              break;
            band->reserved = bytes;
          }
          // Keep identical device coordinates. Clipping or translating the
          // pen paths to tile origins changes antialiasing near tile edges.
          band->image = QImage( target.size(), target.format() );
          if ( band->image.isNull() )
            break;
          band->image.setDevicePixelRatio( mDeviceScale );
          band->image.setDotsPerMeterX( target.dotsPerMeterX() );
          band->image.setDotsPerMeterY( target.dotsPerMeterY() );
          band->last = mWidth;
          band->first = target.width() * ( workers - i ) / ( workers + 1 );
          mWidth = band->first;
          mBands.emplace_back( std::move( band ) );
        }
      }

      void join()
      {
        for ( auto &band : mBands )
        {
          if ( band->started )
          {
            band->done.acquire();
            band->started = false;
            if ( band->error )
              mError = band->error;
          }
        }
      }

      void dispatch()
      {
        join();
        if ( mError || mContext.renderingStopped() )
          return;
        if ( !mPrepared )
          prepare();
        mItems.swap( mDrawing );
        mItems.clear();
        mBytes = 0;
        mWide = 0;
        const bool first = mFirst;
        mFirst = false;

        for ( const auto &band : mBands )
        {
          // A renderer belongs to the thread in which it was started. The
          // pool may choose a different thread for the next block.
          band->renderer.reset( mRenderer->clone() );
          band->renderer->setVertexMarkerAppearance( mMarkerType, mMarkerSize );
          band->context = std::make_unique<QgsRenderContext>( mContext );
          band->context->setPainter( nullptr );
          auto draw = [this, band, first]
          {
            try
            {
              if ( first )
                band->image.fill( 0 );
              QPainter p( &band->image );
              p.setRenderHints( mHints );
              band->context->setPainter( &p );
              band->renderer->startRender( *band->context, mFields );
              paint( *band->renderer, *band->context, band->first, band->last );
              band->renderer->stopRender( *band->context );
              band->context->setPainter( nullptr );
            }
            catch ( ... )
            {
              band->error = std::current_exception();
            }
          };
          std::unique_ptr<QRunnable> task( QRunnable::create( [band, draw]
          {
            draw();
            band->done.release();
          } ) );
          // Never queue a nested task. The entire pool may already be
          // occupied by other layer jobs which are waiting for completion.
          if ( QThreadPool::globalInstance()->tryStart( task.get() ) )
          {
            task.release();
            band->started = true;
          }
          else
          {
            draw();
            if ( band->error )
              mError = band->error;
          }
        }
        paint( *mRenderer, mContext, 0, mWidth );
      }

      void paint( QgsFeatureRenderer &renderer, QgsRenderContext &context, int first, int last ) const
      {
        for ( const EditShape &item : mDrawing )
        {
          if ( context.renderingStopped() )
            break;
          if ( !mBands.empty() && ( item.right < first || item.left >= last ) )
            continue;
          if ( mSetFeature )
            context.expressionContext().setFeature( item.feature );
          renderer.renderFeature( item.feature, context, -1, item.selected, item.marker );
        }
      }

      QgsRenderContext &mContext;
      QgsFeatureRenderer *mRenderer;
      const QgsFields &mFields;
      Qgis::VertexMarkerType mMarkerType;
      double mMarkerSize;
      bool mSetFeature;
      Qgis::GeometryType mType;
      const qreal mDeviceScale;
      bool mPrepared = false;
      bool mFirst = true;
      QElapsedTimer mElapsed;
      int mWide = 0;
      int mWidth = 0;
      qint64 mBytes = 0;
      std::exception_ptr mError;
      QPainter::RenderHints mHints;
      std::vector<std::shared_ptr<Band>> mBands;
      std::vector<EditShape> mItems;
      std::vector<EditShape> mDrawing;
  };
}

void QgsVectorLayerRenderer::drawRenderer( QgsFeatureRenderer *renderer, QgsFeatureIterator &fit )
{
  QElapsedTimer timer;
  timer.start();
  quint64 totalLabelTime = 0;

  const bool isMainRenderer = renderer == mRenderer;

  QgsExpressionContextScope *symbolScope = QgsExpressionContextUtils::updateSymbolScope( nullptr, new QgsExpressionContextScope() );
  QgsRenderContext &context = *renderContext();
  context.expressionContext().appendScope( symbolScope );

  std::unique_ptr< QgsGeometryEngine > clipEngine;
  if ( mApplyClipFilter )
  {
    clipEngine.reset( QgsGeometry::createGeometryEngine( mClipFilterGeom.constGet() ) );
    clipEngine->prepareGeometry();
  }

  if ( mSelectionSymbol && isMainRenderer )
    mSelectionSymbol->startRender( context, mFields );

  std::unique_ptr<QgsLabelRenderCache> labelCache;
  if ( isMainRenderer && mLabelProvider && !mDiagramProvider
       && typeid( *mLabelProvider ) == typeid( QgsVectorLayerLabelProvider ) )
  {
    const QgsPalLayerSettings &settings = mLabelProvider->settings();
    const QgsTextFormat format = settings.format();
    if ( settings.drawLabels && !settings.dataDefinedProperties().hasActiveProperties()
         && !format.dataDefinedProperties().hasActiveProperties() && !format.allowHtmlFormatting()
         && settings.placement != Qgis::LabelPlacement::Curved && settings.placement != Qgis::LabelPlacement::PerimeterCurved )
    {
      labelCache = std::make_unique<QgsLabelRenderCache>();
      labelCache->settings = &settings;
      labelCache->context = &context;
    }
  }
  QScopedValueRollback<QgsLabelRenderCache *> scopedCache( QgsLabelRenderCache::current, labelCache.get() );

  std::unique_ptr<EditShapeBatch> batch;
  QgsSimpleMarkerSymbolLayer *simpleMarker = nullptr;
  std::unique_ptr<QgsSymbolRenderContext> markerContext;
  if ( mDrawVertexMarkers && isMainRenderer
       && QgsEditLineBands::isolatedRenderer == this && mRenderers.size() == 1
       && !mLabelProvider && !mDiagramProvider && !mSelectionSymbol && mClippingRegions.isEmpty()
       && mVertexMarkerStyle != Qgis::VertexMarkerType::SemiTransparentCircle )
  {
    if ( QgsSymbol *symbol = simpleEditSymbol( renderer, context ) )
    {
      if ( mGeometryType == Qgis::GeometryType::Point && typeid( *symbol ) == typeid( QgsMarkerSymbol )
           && typeid( *symbol->symbolLayer( 0 ) ) == typeid( QgsSimpleMarkerSymbolLayer ) )
      {
        simpleMarker = static_cast<QgsSimpleMarkerSymbolLayer *>( symbol->symbolLayer( 0 ) );
        markerContext = std::make_unique<QgsSymbolRenderContext>( context, Qgis::RenderUnit::Unknown, symbol->opacity(), false, symbol->renderHints() );
        markerContext->setGeometryPartCount( 1 );
        markerContext->setGeometryPartNum( 1 );
      }
      else if ( QThreadPool::globalInstance()->maxThreadCount() > QThreadPool::globalInstance()->activeThreadCount()
                && EditShapeBatch::supported( symbol, mGeometryType, context, mVertexMarkerSize ) )
      {
        batch = std::make_unique<EditShapeBatch>( context, renderer, mFields, mVertexMarkerStyle, mVertexMarkerSize, !mNoSetLayerExpressionContext, mGeometryType );
      }
    }
  }

  QgsFeature fet;
  while ( fit.nextFeature( fet ) )
  {
    try
    {
      if ( context.renderingStopped() )
      {
        QgsDebugMsgLevel( QStringLiteral( "Drawing of vector layer %1 canceled." ).arg( layerId() ), 2 );
        break;
      }

      if ( !fet.hasGeometry() || fet.geometry().isEmpty() )
        continue; // skip features without geometry

      if ( clipEngine && !clipEngine->intersects( fet.geometry().constGet() ) )
        continue; // skip features outside of clipping region

      if ( mApplyClipGeometries )
        context.setFeatureClipGeometry( mClipFeatureGeom );

      const bool featureIsSelected = isMainRenderer && context.showSelection() && mSelectedFeatureIds.contains( fet.id() );
      bool drawMarker = isMainRenderer && ( mDrawVertexMarkers && context.drawEditingInformation() && ( !mVertexMarkerOnlyForSelection || featureIsSelected ) );

      if ( batch )
      {
        if ( batch->append( fet, featureIsSelected, drawMarker ) )
          continue;
        // Continue in the normal path for wide or complex geometries.
        batch->flush();
        batch.reset();
      }
      // An unselected 2D point with a constant native marker needs no
      // geometry collection, masks or per-feature symbol context. Keep
      // QGIS's own marker cache, placement and antialiasing.
      if ( simpleMarker && !drawMarker && !featureIsSelected && fet.geometry().wkbType() == Qgis::WkbType::Point )
      {
        const auto *point = static_cast<const QgsPoint *>( fet.geometry().constGet() );
        QPointF pt = point->toQPointF();
        context.mapToPixel().transformInPlace( pt.rx(), pt.ry() );
        simpleMarker->renderPoint( pt, *markerContext );
        if ( !mBlockRenderUpdates || mElapsedTimer.elapsed() > MAX_TIME_TO_USE_CACHED_PREVIEW_IMAGE )
          mReadyToCompose = true;
        continue;
      }
      if ( !mNoSetLayerExpressionContext )
        context.expressionContext().setFeature( fet );

      // render feature
      bool rendered = false;
      if ( !context.testFlag( Qgis::RenderContextFlag::SkipSymbolRendering ) )
      {
        if ( featureIsSelected && mSelectionSymbol )
        {
          // note: here we pass "false" for the selected argument, as we don't want to change
          // the user's defined selection symbol colors or settings in any way
          mSelectionSymbol->renderFeature( fet, context, -1, false, drawMarker );
          rendered = renderer->willRenderFeature( fet, context );
        }
        else
        {
          rendered = renderer->renderFeature( fet, context, -1, featureIsSelected, drawMarker );
        }
      }
      else
      {
        rendered = renderer->willRenderFeature( fet, context );
      }

      // labeling - register feature
      if ( rendered )
      {
        // as soon as first feature is rendered, we can start showing layer updates.
        // but if we are blocking render updates (so that a previously cached image is being shown), we wait
        // at most e.g. 3 seconds before we start forcing progressive updates.
        if ( !mBlockRenderUpdates || mElapsedTimer.elapsed() > MAX_TIME_TO_USE_CACHED_PREVIEW_IMAGE )
        {
          mReadyToCompose = true;
        }

        // new labeling engine
        if ( isMainRenderer && context.labelingEngine() && ( mLabelProvider || mDiagramProvider ) )
        {
          const quint64 startLabelTime = timer.elapsed();
          QgsGeometry obstacleGeometry;
          QgsSymbolList symbols = renderer->originalSymbolsForFeature( fet, context );
          QgsSymbol *symbol = nullptr;
          if ( !symbols.isEmpty() && fet.geometry().type() == Qgis::GeometryType::Point )
          {
            obstacleGeometry = QgsVectorLayerLabelProvider::getPointObstacleGeometry( fet, context, symbols );
          }

          if ( !symbols.isEmpty() )
          {
            symbol = symbols.at( 0 );
            QgsExpressionContextUtils::updateSymbolScope( symbol, symbolScope );
          }

          if ( mApplyLabelClipGeometries )
            context.setFeatureClipGeometry( mLabelClipFeatureGeom );

          if ( mLabelProvider )
          {
            mLabelProvider->registerFeature( fet, context, obstacleGeometry, symbol );
          }
          if ( mDiagramProvider )
          {
            mDiagramProvider->registerFeature( fet, context, obstacleGeometry );
          }

          if ( mApplyLabelClipGeometries )
            context.setFeatureClipGeometry( QgsGeometry() );

          totalLabelTime += ( timer.elapsed() - startLabelTime );
        }
      }
    }
    catch ( const QgsCsException &cse )
    {
      Q_UNUSED( cse )
      QgsDebugError( QStringLiteral( "Failed to transform a point while drawing a feature with ID '%1'. Ignoring this feature. %2" )
                     .arg( fet.id() ).arg( cse.what() ) );
    }
  }

  if ( batch )
    batch->flush();
  delete context.expressionContext().popScope();

  std::unique_ptr< QgsScopedRuntimeProfile > cleanupProfile;
  if ( mEnableProfile )
  {
    QgsApplication::profiler()->record( QObject::tr( "Rendering features" ), ( timer.elapsed() - totalLabelTime ) / 1000.0, QStringLiteral( "rendering" ) );
    if ( totalLabelTime > 0 )
    {
      QgsApplication::profiler()->record( QObject::tr( "Registering labels" ), totalLabelTime / 1000.0, QStringLiteral( "rendering" ) );
    }
    cleanupProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Finalizing" ), QStringLiteral( "rendering" ) );
  }

  if ( mSelectionSymbol && isMainRenderer )
    mSelectionSymbol->stopRender( context );

  stopRenderer( renderer, nullptr );
}

void QgsVectorLayerRenderer::drawRendererLevels( QgsFeatureRenderer *renderer, QgsFeatureIterator &fit )
{
  const bool isMainRenderer = renderer == mRenderer;

  // We need to figure out in which order all the features should be rendered.
  // Ordering is based on (a) a "level" which is determined by the configured
  // feature rendering order" and (b) the symbol level. The "level" is
  // determined by the values of the attributes defined in the feature
  // rendering order settings. Each time the attribute(s) have a new distinct
  // value, a new empty QHash is added to the "features" list. This QHash is
  // then filled by mappings from the symbol to a list of all the features
  // that should be rendered by that symbol.
  //
  // If orderBy is not enabled, this list will only ever contain a single
  // element.
  QList<QHash< QgsSymbol *, QList<QgsFeature> >> features;

  // We have at least one "level" for the features.
  features.push_back( {} );

  QSet<int> orderByAttributeIdx;
  if ( renderer->orderByEnabled() )
  {
    orderByAttributeIdx = renderer->orderBy().usedAttributeIndices( mSource->fields() );
  }

  QgsRenderContext &context = *renderContext();

  QgsSingleSymbolRenderer *selRenderer = nullptr;
  if ( !mSelectedFeatureIds.isEmpty() )
  {
    selRenderer = new QgsSingleSymbolRenderer( QgsSymbol::defaultSymbol( mGeometryType ) );
    selRenderer->symbol()->setColor( context.selectionColor() );
    selRenderer->setVertexMarkerAppearance( mVertexMarkerStyle, mVertexMarkerSize );
    selRenderer->startRender( context, mFields );
  }

  QgsExpressionContextScope *symbolScope = QgsExpressionContextUtils::updateSymbolScope( nullptr, new QgsExpressionContextScope() );
  auto scopePopper = std::make_unique< QgsExpressionContextScopePopper >( context.expressionContext(), symbolScope );


  std::unique_ptr< QgsGeometryEngine > clipEngine;
  if ( mApplyClipFilter )
  {
    clipEngine.reset( QgsGeometry::createGeometryEngine( mClipFilterGeom.constGet() ) );
    clipEngine->prepareGeometry();
  }

  if ( mApplyLabelClipGeometries )
    context.setFeatureClipGeometry( mLabelClipFeatureGeom );

  std::unique_ptr< QgsScopedRuntimeProfile > fetchFeaturesProfile;
  if ( mEnableProfile )
  {
    fetchFeaturesProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Fetching features" ), QStringLiteral( "rendering" ) );
  }

  QElapsedTimer timer;
  timer.start();
  quint64 totalLabelTime = 0;

  // 1. fetch features
  QgsFeature fet;
  QVector<QVariant> prevValues; // previous values of ORDER BY attributes
  while ( fit.nextFeature( fet ) )
  {
    if ( context.renderingStopped() )
    {
      qDebug( "rendering stop!" );
      stopRenderer( renderer, selRenderer );
      return;
    }

    if ( !fet.hasGeometry() )
      continue; // skip features without geometry

    if ( clipEngine && !clipEngine->intersects( fet.geometry().constGet() ) )
      continue; // skip features outside of clipping region

    if ( ! mNoSetLayerExpressionContext )
      context.expressionContext().setFeature( fet );
    QgsSymbol *sym = renderer->symbolForFeature( fet, context );
    if ( !sym )
    {
      continue;
    }

    if ( renderer->orderByEnabled() )
    {
      QVector<QVariant> currentValues;
      for ( const int idx : std::as_const( orderByAttributeIdx ) )
      {
        currentValues.push_back( fet.attribute( idx ) );
      }
      if ( prevValues.empty() )
      {
        prevValues = std::move( currentValues );
      }
      else if ( currentValues != prevValues )
      {
        // Current values of ORDER BY attributes are different than previous
        // values of these attributes. Start a new level.
        prevValues = std::move( currentValues );
        features.push_back( {} );
      }
    }

    if ( !context.testFlag( Qgis::RenderContextFlag::SkipSymbolRendering ) )
    {
      QHash<QgsSymbol *, QList<QgsFeature> > &featuresBack = features.back();
      auto featuresBackIt = featuresBack.find( sym );
      if ( featuresBackIt == featuresBack.end() )
      {
        featuresBackIt = featuresBack.insert( sym, QList<QgsFeature>() );
      }
      featuresBackIt->append( fet );
    }

    // new labeling engine
    if ( isMainRenderer && context.labelingEngine() && ( mLabelProvider || mDiagramProvider ) )
    {
      const quint64 startLabelTime = timer.elapsed();

      QgsGeometry obstacleGeometry;
      QgsSymbolList symbols = renderer->originalSymbolsForFeature( fet, context );
      QgsSymbol *symbol = nullptr;
      if ( !symbols.isEmpty() && fet.geometry().type() == Qgis::GeometryType::Point )
      {
        obstacleGeometry = QgsVectorLayerLabelProvider::getPointObstacleGeometry( fet, context, symbols );
      }

      if ( !symbols.isEmpty() )
      {
        symbol = symbols.at( 0 );
        QgsExpressionContextUtils::updateSymbolScope( symbol, symbolScope );
      }

      if ( mLabelProvider )
      {
        mLabelProvider->registerFeature( fet, context, obstacleGeometry, symbol );
      }
      if ( mDiagramProvider )
      {
        mDiagramProvider->registerFeature( fet, context, obstacleGeometry );
      }

      totalLabelTime += ( timer.elapsed() - startLabelTime );
    }
  }

  fetchFeaturesProfile.reset();
  if ( mEnableProfile )
  {
    if ( totalLabelTime > 0 )
    {
      QgsApplication::profiler()->record( QObject::tr( "Registering labels" ), totalLabelTime / 1000.0, QStringLiteral( "rendering" ) );
    }
  }

  if ( mApplyLabelClipGeometries )
    context.setFeatureClipGeometry( QgsGeometry() );

  scopePopper.reset();

  if ( features.back().empty() )
  {
    // nothing to draw
    stopRenderer( renderer, selRenderer );
    return;
  }


  std::unique_ptr< QgsScopedRuntimeProfile > sortingProfile;
  if ( mEnableProfile )
  {
    sortingProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Sorting features" ), QStringLiteral( "rendering" ) );
  }
  // find out the order
  QgsSymbolLevelOrder levels;
  QgsSymbolList symbols = renderer->symbols( context );
  for ( int i = 0; i < symbols.count(); i++ )
  {
    QgsSymbol *sym = symbols[i];
    for ( int j = 0; j < sym->symbolLayerCount(); j++ )
    {
      int level = sym->symbolLayer( j )->renderingPass();
      if ( level < 0 || level >= 1000 ) // ignore invalid levels
        continue;
      QgsSymbolLevelItem item( sym, j );
      while ( level >= levels.count() ) // append new empty levels
        levels.append( QgsSymbolLevel() );
      levels[level].append( item );
    }
  }
  sortingProfile.reset();

  if ( mApplyClipGeometries )
    context.setFeatureClipGeometry( mClipFeatureGeom );

  // 2. draw features in correct order
  for ( const QHash< QgsSymbol *, QList<QgsFeature> > &featureLists : features )
  {
    for ( int l = 0; l < levels.count(); l++ )
    {
      const QgsSymbolLevel &level = levels[l];
      std::unique_ptr< QgsScopedRuntimeProfile > renderingProfile;
      if ( mEnableProfile )
      {
        renderingProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Rendering symbol level %1" ).arg( l + 1 ), QStringLiteral( "rendering" ) );
      }

      for ( int i = 0; i < level.count(); i++ )
      {
        const QgsSymbolLevelItem &item = level[i];
        if ( !featureLists.contains( item.symbol() ) )
        {
          QgsDebugError( QStringLiteral( "level item's symbol not found!" ) );
          continue;
        }
        const int layer = item.layer();
        const QList<QgsFeature> &lst = featureLists[item.symbol()];
        for ( const QgsFeature &feature : lst )
        {
          if ( context.renderingStopped() )
          {
            stopRenderer( renderer, selRenderer );
            return;
          }

          const bool featureIsSelected = isMainRenderer && context.showSelection() && mSelectedFeatureIds.contains( feature.id() );
          if ( featureIsSelected && mSelectionSymbol )
            continue; // defer rendering of selected symbols

          // maybe vertex markers should be drawn only during the last pass...
          const bool drawMarker = isMainRenderer && ( mDrawVertexMarkers && context.drawEditingInformation() && ( !mVertexMarkerOnlyForSelection || featureIsSelected ) );

          if ( ! mNoSetLayerExpressionContext )
            context.expressionContext().setFeature( feature );

          try
          {
            renderer->renderFeature( feature, context, layer, featureIsSelected, drawMarker );

            // as soon as first feature is rendered, we can start showing layer updates.
            // but if we are blocking render updates (so that a previously cached image is being shown), we wait
            // at most e.g. 3 seconds before we start forcing progressive updates.
            if ( !mBlockRenderUpdates || mElapsedTimer.elapsed() > MAX_TIME_TO_USE_CACHED_PREVIEW_IMAGE )
            {
              mReadyToCompose = true;
            }
          }
          catch ( const QgsCsException &cse )
          {
            Q_UNUSED( cse )
            QgsDebugError( QStringLiteral( "Failed to transform a point while drawing a feature with ID '%1'. Ignoring this feature. %2" )
                           .arg( fet.id() ).arg( cse.what() ) );
          }
        }
      }
    }
  }

  if ( mSelectionSymbol && !mSelectedFeatureIds.empty() && isMainRenderer && context.showSelection() )
  {
    mSelectionSymbol->startRender( context, mFields );

    for ( const QHash< QgsSymbol *, QList<QgsFeature> > &featureLists : features )
    {
      for ( auto it = featureLists.constBegin(); it != featureLists.constEnd(); ++it )
      {
        const QList<QgsFeature> &lst = it.value();
        for ( const QgsFeature &feature : lst )
        {
          if ( context.renderingStopped() )
          {
            break;
          }

          const bool featureIsSelected = mSelectedFeatureIds.contains( feature.id() );
          if ( !featureIsSelected )
            continue;

          const bool drawMarker = mDrawVertexMarkers && context.drawEditingInformation();
          // note: here we pass "false" for the selected argument, as we don't want to change
          // the user's defined selection symbol colors or settings in any way
          mSelectionSymbol->renderFeature( feature, context, -1, false, drawMarker );
        }
      }
    }

    mSelectionSymbol->stopRender( context );
  }

  std::unique_ptr< QgsScopedRuntimeProfile > cleanupProfile;
  if ( mEnableProfile )
  {
    cleanupProfile = std::make_unique< QgsScopedRuntimeProfile >( QObject::tr( "Finalizing" ), QStringLiteral( "rendering" ) );
  }

  stopRenderer( renderer, selRenderer );
}

void QgsVectorLayerRenderer::stopRenderer( QgsFeatureRenderer *renderer, QgsSingleSymbolRenderer *selRenderer )
{
  QgsRenderContext &context = *renderContext();
  renderer->stopRender( context );
  if ( selRenderer )
  {
    selRenderer->stopRender( context );
    delete selRenderer;
  }
}

void QgsVectorLayerRenderer::prepareLabeling( QgsVectorLayer *layer, QSet<QString> &attributeNames )
{
  QgsRenderContext &context = *renderContext();
  // TODO: add attributes for geometry generator
  if ( QgsLabelingEngine *engine2 = context.labelingEngine() )
  {
    if ( layer->labelsEnabled() )
    {
      if ( context.labelSink() )
      {
        if ( const QgsRuleBasedLabeling *rbl = dynamic_cast<const QgsRuleBasedLabeling *>( layer->labeling() ) )
        {
          mLabelProvider = new QgsRuleBasedLabelSinkProvider( *rbl, layer, context.labelSink() );
        }
        else
        {
          QgsPalLayerSettings settings = layer->labeling()->settings();
          mLabelProvider = new QgsLabelSinkProvider( layer, QString(), context.labelSink(), &settings );
        }
      }
      else
      {
        mLabelProvider = layer->labeling()->provider( layer );
      }
      if ( mLabelProvider )
      {
        engine2->addProvider( mLabelProvider );
        if ( !mLabelProvider->prepare( context, attributeNames ) )
        {
          engine2->removeProvider( mLabelProvider );
          mLabelProvider = nullptr; // deleted by engine
        }
      }
    }
  }

#if 0 // TODO: limit of labels, font not found
  QgsPalLayerSettings &palyr = mContext.labelingEngine()->layer( mLayerID );

  // see if feature count limit is set for labeling
  if ( palyr.limitNumLabels && palyr.maxNumLabels > 0 )
  {
    QgsFeatureIterator fit = getFeatures( QgsFeatureRequest()
                                          .setFilterRect( mContext.extent() )
                                          .setNoAttributes() );

    // total number of features that may be labeled
    QgsFeature f;
    int nFeatsToLabel = 0;
    while ( fit.nextFeature( f ) )
    {
      nFeatsToLabel++;
    }
    palyr.mFeaturesToLabel = nFeatsToLabel;
  }

  // notify user about any font substitution
  if ( !palyr.mTextFontFound && !mLabelFontNotFoundNotified )
  {
    emit labelingFontNotFound( this, palyr.mTextFontFamily );
    mLabelFontNotFoundNotified = true;
  }
#endif
}

void QgsVectorLayerRenderer::prepareDiagrams( QgsVectorLayer *layer, QSet<QString> &attributeNames )
{
  QgsRenderContext &context = *renderContext();
  if ( QgsLabelingEngine *engine2 = context.labelingEngine() )
  {
    if ( layer->diagramsEnabled() )
    {
      mDiagramProvider = new QgsVectorLayerDiagramProvider( layer );
      // need to be added before calling prepare() - uses map settings from engine
      engine2->addProvider( mDiagramProvider );
      if ( !mDiagramProvider->prepare( context, attributeNames ) )
      {
        engine2->removeProvider( mDiagramProvider );
        mDiagramProvider = nullptr;  // deleted by engine
      }
    }
  }
}

