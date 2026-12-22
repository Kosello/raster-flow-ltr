// Raster Flow LTR: modified 2026-12-22 for the QGIS 3.44.17 performance fork.
/***************************************************************************
  qgsmaprendererparalleljob.cpp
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

#include "qgsmaprendererparalleljob.h"
#include "moc_qgsmaprendererparalleljob.cpp"

#include "qgsfeedback.h"
#include "qgslabelingengine.h"
#include "qgslogger.h"
#include "qgsmaplayerrenderer.h"
#include "qgsproject.h"
#include "qgsmaplayer.h"
#include "qgsmaplayerlistutils_p.h"
#include "qgseditlinebands_p.h"
#include "qgspreviewsource_p.h"
#include "qgsmaprenderercache.h"
#include <QScopedValueRollback>
#include <QTimer>
#include <atomic>

#include <QtConcurrentMap>
#include <QtConcurrentRun>
#include <QSemaphore>
#include <QThread>

namespace
{
  // Publish completed layer pixels before the owner can borrow a const
  // reference. No painter work or image copying is done under this lock.
  QMutex sPreviewCompletion;
  bool finishedLayer( const LayerRenderJob &job )
  {
    QMutexLocker lock( &sPreviewCompletion );
    return job.completed;
  }

  // Bound speculative work across canvases. The global pool can be fully
  // occupied by slow layer reads, so do not queue these behind those reads.
  struct PreviewResources
  {
    QSemaphore bytes{ 128 * 1024 * 1024 };
    QThreadPool pool;

    PreviewResources() { pool.setMaxThreadCount( 2 ); }
  };

  PreviewResources &previewResources()
  {
    static PreviewResources resources;
    return resources;
  }

  struct PreviewLayer
  {
    QgsPreviewSource input;
    QImage output;
    int reserved = 0;
    std::atomic<bool> ready{ false };

    ~PreviewLayer()
    {
      output = QImage();
      if ( reserved )
        previewResources().bytes.release( reserved );
    }

    void prepare()
    {
      output = input.render();
      ready.store( true, std::memory_order_release );
    }
  };

  // Lifetime is one parallel layer pass. Only the owner thread looks at
  // jobs. A worker can finish a single transform after cancellation, but
  // queued work holds only weak references. Never wait for a future here.
  class CanvasPreview final : public QObject
  {
    public:
      explicit CanvasPreview( size_t count )
        : mLayers( count + 1 )
      {}

      void warm( const std::vector<LayerRenderJob> &jobs, const QgsMapSettings &settings, const QgsMapRendererCache &cache )
      {
        prepare( jobs.size(), labelSnapshot( settings, cache ), true );
        for ( size_t i = 0; i < jobs.size(); ++i )
        {
          if ( jobs[i].cached || finishedLayer( jobs[i] ) )
            continue;
          prepare( i, snapshot( jobs[i], settings, cache ), true );
        }
      }

      QImage frame( const std::vector<LayerRenderJob> &jobs, const QgsMapSettings &settings, const QgsMapRendererCache &cache )
      {
        // Completed images have no more writers in this pass. Drawing by
        // const reference avoids Qt copying a full image just because its
        // painter is still open. Keep the regular snapshot for live outputs.
        struct Input
        {
          const QImage *drawn = nullptr;
          bool live = false;
          QgsPreviewSource fallback;
        };
        std::vector<Input> inputs( jobs.size() );
        std::vector<QgsPreviewIdentity> keys;
        keys.reserve( jobs.size() + 1 );
        bool stable = true;
        for ( size_t i = 0; i < jobs.size(); ++i )
        {
          const LayerRenderJob &job = jobs[i];
          Input &input = inputs[i];
          if ( job.imageCanBeComposed() )
          {
            mLayers[i].reset();
            input.live = !job.cached && !finishedLayer( job );
            input.drawn = input.live && job.previewRenderImage ? job.previewRenderImage : job.img;
            stable = stable && !input.live;
            keys.push_back( { input.live || !input.drawn ? 0 : input.drawn->cacheKey(), {}, {}, true } );
          }
          else
          {
            input.fallback = snapshot( job, settings, cache );
            keys.push_back( input.fallback.identity() );
          }
        }

        const QgsPreviewSource label = labelSnapshot( settings, cache );
        keys.push_back( label.identity() );

        if ( stable && keys == mKeys && !mFrame.isNull() )
          return mFrame;

        mFrame = QImage();
        mKeys.clear();
        QImage image( settings.deviceOutputSize(), settings.outputImageFormat() );
        if ( image.isNull() )
          return image;
        image.setDevicePixelRatio( settings.devicePixelRatio() );
        image.setDotsPerMeterX( static_cast<int>( settings.outputDpi() * 39.37 ) );
        image.setDotsPerMeterY( static_cast<int>( settings.outputDpi() * 39.37 ) );
        image.fill( settings.backgroundColor().rgba() );
        QPainter painter( &image );
        for ( size_t i = 0; i < jobs.size(); ++i )
        {
          // Materialize at most one uncached fallback or live copy at a
          // time, even at high DPI when the transform budget is exhausted.
          const Input &input = inputs[i];
          QImage temporary;
          const QImage *drawn = input.drawn;
          if ( !drawn || input.live )
          {
            temporary = drawn ? *drawn : transformed( i, input.fallback );
            drawn = &temporary;
          }
          if ( drawn->isNull() )
            continue;
          painter.setCompositionMode( jobs[i].blendMode );
          painter.setOpacity( jobs[i].opacity );
          painter.drawImage( 0, 0, *drawn );
        }
        const QImage labels = transformed( jobs.size(), label );
        if ( !labels.isNull() )
        {
          painter.setCompositionMode( QPainter::CompositionMode_SourceOver );
          painter.setOpacity( 1.0 );
          painter.drawImage( 0, 0, labels );
        }
        painter.end();
        if ( stable )
        {
          mFrame = image;
          mKeys.swap( keys );
        }
        return image;
      }

    private:
      static QgsPreviewSource snapshot( const LayerRenderJob &job, const QgsMapSettings &settings, const QgsMapRendererCache &cache )
      {
        return QgsPreviewSource::capture( cache, job.layerId + QStringLiteral( "_preview" ), settings.mapToPixel() );
      }

      static QgsPreviewSource labelSnapshot( const QgsMapSettings &settings, const QgsMapRendererCache &cache )
      {
        const QString &key = QgsMapRendererJob::LABEL_PREVIEW_CACHE_ID;
        return QgsPreviewSource::capture( cache, key, settings.mapToPixel(), true );
      }

      QImage transformed( size_t i, const QgsPreviewSource &src )
      {
        auto &layer = mLayers[i];
        if ( layer && !( layer->input.identity() == src.identity() ) )
          layer.reset();
        if ( !layer )
          prepare( i, src, false );
        if ( layer && layer->ready.load( std::memory_order_acquire ) && !layer->output.isNull() )
          return layer->output;
        return src.render();
      }

      void prepare( size_t i, const QgsPreviewSource &input, bool background )
      {
        auto &slot = mLayers[i];
        if ( slot || input.direct )
          return;
        const auto size = input.image.sizeInBytes();
        if ( size <= 0 || size > 36 * 1024 * 1024 || !previewResources().bytes.tryAcquire( static_cast<int>( size ) ) )
          return;
        slot = std::make_shared<PreviewLayer>();
        slot->reserved = static_cast<int>( size );
        slot->input = input;
        if ( background )
        {
          const std::weak_ptr<PreviewLayer> weak = slot;
          QtConcurrent::run( &previewResources().pool, [weak]
          {
            if ( const auto layer = weak.lock() )
              layer->prepare();
          } );
        }
        else
          slot->prepare();
      }

      std::vector<std::shared_ptr<PreviewLayer>> mLayers;
      std::vector<QgsPreviewIdentity> mKeys;
      QImage mFrame;
  };

  // QGIS 3.44's canvas opens a QPainter on renderedImage() for decorations.
  // A shared image forces a full detach on the event thread. Keep one
  // writable copy for that first consumer, made by the final render task.
  // Use job-owned state for the last pass without changing the public ABI.
  QSemaphore sCanvasImageBytes( 48 * 1024 * 1024 );

  class CanvasLabelingEngine final : public QgsDefaultLabelingEngine
  {
    public:
      std::unique_ptr<CanvasPreview> preview;

      ~CanvasLabelingEngine() override
      {
        if ( mReserved )
        {
          mImage = QImage();
          sCanvasImageBytes.release( mReserved );
        }
      }

      void prepareCanvasImage( const QImage &image )
      {
        const auto size = image.sizeInBytes();
        if ( mReserved || size < 4 * 1024 * 1024 || size > 36 * 1024 * 1024
             || !sCanvasImageBytes.tryAcquire( static_cast<int>( size ) ) )
          return;

        mReserved = static_cast<int>( size );
        mImage = image.copy();
      }

      QImage takeCanvasImage()
      {
        QImage result;
        if ( mReserved )
        {
          result.swap( mImage );
          sCanvasImageBytes.release( mReserved );
          mReserved = 0;
        }
        return result;
      }

    private:
      int mReserved = 0;
      QImage mImage;
  };
}

QgsMapRendererParallelJob::QgsMapRendererParallelJob( const QgsMapSettings &settings )
  : QgsMapRendererQImageJob( settings )
  , mStatus( Idle )
{
  if ( mSettings.testFlag( Qgis::MapSettingsFlag::ForceVectorOutput ) )
  {
    QgsLogger::warning( QStringLiteral( "Vector rendering in parallel job is not supported, so Qgis::MapSettingsFlag::ForceVectorOutput option will be ignored!" ) );
    mSettings.setFlag( Qgis::MapSettingsFlag::ForceVectorOutput, false );
  }
}

QgsMapRendererParallelJob::~QgsMapRendererParallelJob()
{
  if ( isActive() )
  {
    cancel();
  }
}

void QgsMapRendererParallelJob::startPrivate()
{
  if ( isActive() )
    return;

  mRenderingStart.start();

  mStatus = RenderingLayers;

  mLabelingEngineV2.reset();

  if ( mSettings.testFlag( Qgis::MapSettingsFlag::DrawLabeling ) )
  {
    if ( mCache
         && mSettings.testFlag( Qgis::MapSettingsFlag::RenderPartialOutput )
         && mSettings.testFlag( Qgis::MapSettingsFlag::DrawEditingInfo ) )
      mLabelingEngineV2.reset( new CanvasLabelingEngine() );
    else
      mLabelingEngineV2.reset( new QgsDefaultLabelingEngine() );
    mLabelingEngineV2->setMapSettings( mSettings );
  }

  const bool canUseLabelCache = prepareLabelCache();
  mLayerJobs = prepareJobs( nullptr, mLabelingEngineV2.get() );
  mLabelJob = prepareLabelingJob( nullptr, mLabelingEngineV2.get(), canUseLabelCache );
  mSecondPassLayerJobs = prepareSecondPassJobs( mLayerJobs, mLabelJob );

  QgsDebugMsgLevel( QStringLiteral( "QThreadPool max thread count is %1" ).arg( QThreadPool::globalInstance()->maxThreadCount() ), 2 );

  // Only the simple canvas layer pass is eligible. Keep the standard
  // composition for masks, elevation, above-label layers and final output.
  if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
  {
    const QSize size = mSettings.deviceOutputSize();
    const qint64 pixels = static_cast<qint64>( size.width() ) * size.height();
    if ( mSecondPassLayerJobs.empty() && !mSettings.elevationShadingRenderer().isActive()
         && !mLabelJob.complete && mLayerJobs.size() >= 4
         && pixels > 0 && pixels <= 9 * 1024 * 1024 && pixels * mLayerJobs.size() >= 4000000
         && std::none_of( mLayerJobs.begin(), mLayerJobs.end(), []( const LayerRenderJob &job ) { return job.renderAboveLabels; } ) )
    {
      engine->preview = std::make_unique<CanvasPreview>( mLayerJobs.size() );
      CanvasPreview *preview = engine->preview.get();
      // Short renders and rapid cancellations should do no speculative work.
      QTimer::singleShot( 100, preview, [this, preview]
      {
        if ( mStatus == RenderingLayers && mCache && !mLabelJob.context.renderingStopped() )
          preview->warm( mLayerJobs, mSettings, *mCache );
      } );
    }
  }

  // start async job

  connect( &mFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersFinished );

  mFuture = QtConcurrent::map( mLayerJobs, renderLayerStatic );
  mFutureWatcher.setFuture( mFuture );
}

void QgsMapRendererParallelJob::cancel()
{
  if ( !isActive() )
    return;

  QgsDebugMsgLevel( QStringLiteral( "PARALLEL cancel at status %1" ).arg( mStatus ), 2 );

  if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
    engine->preview.reset();
  mLabelJob.context.setRenderingStopped( true );
  for ( LayerRenderJob &job : mLayerJobs )
  {
    job.context()->setRenderingStopped( true );
    if ( job.renderer && job.renderer->feedback() )
      job.renderer->feedback()->cancel();
  }

  if ( mStatus == RenderingLayers )
  {
    disconnect( &mFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersFinished );

    mFutureWatcher.waitForFinished();

    renderLayersFinished();
  }

  if ( mStatus == RenderingLabels )
  {
    disconnect( &mLabelingFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderingFinished );

    mLabelingFutureWatcher.waitForFinished();

    renderingFinished();
  }

  if ( mStatus == RenderingSecondPass )
  {
    disconnect( &mSecondPassFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersSecondPassFinished );

    mSecondPassFutureWatcher.waitForFinished();

    renderLayersSecondPassFinished();
  }

  Q_ASSERT( mStatus == Idle );
}

void QgsMapRendererParallelJob::cancelWithoutBlocking()
{
  if ( !isActive() )
    return;

  QgsDebugMsgLevel( QStringLiteral( "PARALLEL cancel at status %1" ).arg( mStatus ), 2 );

  if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
    engine->preview.reset();
  mLabelJob.context.setRenderingStopped( true );
  for ( LayerRenderJob &job : mLayerJobs )
  {
    job.context()->setRenderingStopped( true );
    if ( job.renderer && job.renderer->feedback() )
      job.renderer->feedback()->cancel();
  }

  if ( mStatus == RenderingLayers )
  {
    disconnect( &mFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersFinished );
    connect( &mFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderingFinished );
  }
  else if ( mStatus == RenderingSecondPass )
  {
    // Mask renderers use their own contexts and feedback objects.
    for ( LayerRenderJob &job : mSecondPassLayerJobs )
    {
      job.context()->setRenderingStopped( true );
      if ( job.renderer && job.renderer->feedback() )
        job.renderer->feedback()->cancel();
    }
  }
}

void QgsMapRendererParallelJob::waitForFinished()
{
  if ( !isActive() )
    return;

  if ( mStatus == RenderingLayers )
  {
    disconnect( &mFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersFinished );

    QElapsedTimer t;
    t.start();

    mFutureWatcher.waitForFinished();

    QgsDebugMsgLevel( QStringLiteral( "waitForFinished (1): %1 ms" ).arg( t.elapsed() / 1000.0 ), 2 );

    renderLayersFinished();
  }

  if ( mStatus == RenderingLabels )
  {
    disconnect( &mLabelingFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderingFinished );

    QElapsedTimer t;
    t.start();

    mLabelingFutureWatcher.waitForFinished();

    QgsDebugMsgLevel( QStringLiteral( "waitForFinished (2): %1 ms" ).arg( t.elapsed() / 1000.0 ), 2 );

    renderingFinished();
  }

  if ( mStatus == RenderingSecondPass )
  {
    disconnect( &mSecondPassFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersSecondPassFinished );

    QElapsedTimer t;
    t.start();

    mSecondPassFutureWatcher.waitForFinished();

    QgsDebugMsgLevel( QStringLiteral( "waitForFinished (1): %1 ms" ).arg( t.elapsed() / 1000.0 ), 2 );

    renderLayersSecondPassFinished();
  }

  Q_ASSERT( mStatus == Idle );
}

bool QgsMapRendererParallelJob::isActive() const
{
  return mStatus != Idle;
}

bool QgsMapRendererParallelJob::usedCachedLabels() const
{
  return mLabelJob.cached;
}

QgsLabelingResults *QgsMapRendererParallelJob::takeLabelingResults()
{
  if ( mLabelingEngineV2 )
    return mLabelingEngineV2->takeResults();
  else
    return nullptr;
}

QImage QgsMapRendererParallelJob::renderedImage()
{
  // if status == Idle we are either waiting for the render to start, OR have finished the render completely.
  // We can differentiate between those states by checking whether mFinalImage is null -- at the "waiting for
  // render to start" state mFinalImage has not yet been created.
  const bool jobIsComplete = mStatus == Idle && !mFinalImage.isNull();

  if ( mStatus == RenderingLayers && mCache && QThread::currentThread() == thread() )
  {
    if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
    {
      if ( engine->preview )
        return engine->preview->frame( mLayerJobs, mSettings, *mCache );
    }
  }

  if ( !jobIsComplete )
    return composeImage( mSettings, mLayerJobs, mLabelJob, mCache );

  // Only after the worker has joined. Calls on other threads and repeated
  // reads always use the original, unmodified final image.
  if ( QThread::currentThread() == thread() )
  {
    if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
    {
      QImage canvas = engine->takeCanvasImage();
      if ( !canvas.isNull() )
        return canvas;
    }
  }
  return mFinalImage;
}

void QgsMapRendererParallelJob::renderLayersFinished()
{
  if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( mLabelingEngineV2.get() ) )
    engine->preview.reset();
  Q_ASSERT( mStatus == RenderingLayers );

  for ( LayerRenderJob &job : mLayerJobs )
  {
    if ( !job.errors.isEmpty() )
    {
      mErrors.append( Error( job.layerId, job.errors.join( ',' ) ) );
    }

    // The layer workers have finished. Qt deep-copies a QImage while an
    // active painter targets it. End painting before composition, except
    // when a mask pass still needs the original destination.
    if ( mSecondPassLayerJobs.empty() && job.completed && job.img )
    {
      QPainter *painter = job.context()->painter();
      if ( painter && painter->isActive() && painter->device() == job.img )
        painter->end();
    }
  }

  const bool drawLabels = mSettings.testFlag( Qgis::MapSettingsFlag::DrawLabeling ) && !mLabelJob.context.renderingStopped();
  // When labels have their own image, renderLabelsStatic() composes the
  // complete map on the worker. While it runs, renderedImage() builds
  // previews on demand. Avoid composing a throwaway frame on the GUI thread.
  // Large scaled images also benefit from worker composition when the
  // labels are already cached. Reuse the existing labeling task.
  const bool composeAfterLabels = drawLabels && mLabelJob.img && ( !mLabelJob.cached || mSettings.devicePixelRatio() > 1 );
  if ( mSecondPassLayerJobs.empty() && !composeAfterLabels )
  {
    mFinalImage = composeImage( mSettings, mLayerJobs, mLabelJob, mCache );
  }

  QgsDebugMsgLevel( QStringLiteral( "PARALLEL layers finished" ), 2 );

  if ( drawLabels )
  {
    mStatus = RenderingLabels;

    connect( &mLabelingFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderingFinished );

    // now start rendering of labeling!
    mLabelingFuture = QtConcurrent::run( renderLabelsStatic, this );
    mLabelingFutureWatcher.setFuture( mLabelingFuture );
    emit renderingLayersFinished();
  }
  else
  {
    renderingFinished();
  }
}

#define DEBUG_RENDERING 0

void QgsMapRendererParallelJob::renderingFinished()
{
#if DEBUG_RENDERING
  int i = 0;
  for ( LayerRenderJob &job : mLayerJobs )
  {
    if ( job.img )
    {
      job.img->save( QString( "/tmp/first_pass_%1.png" ).arg( i ) );
    }
    if ( job.maskPass.image )
    {
      job.maskPass.image->save( QString( "/tmp/first_pass_%1_mask.png" ).arg( i ) );
    }
    i++;
  }
  if ( mLabelJob.img )
  {
    mLabelJob.img->save( QString( "/tmp/labels.png" ) );
  }
  if ( mLabelJob.maskImage )
  {
    mLabelJob.maskImage->save( QString( "/tmp/labels_mask.png" ) );
  }
#endif
  if ( ! mSecondPassLayerJobs.empty() )
  {
    // The first pass has joined. A cancelled view needs cleanup only.
    if ( mLabelJob.context.renderingStopped() )
    {
      renderLayersSecondPassFinished();
      return;
    }

    initSecondPassJobs( mSecondPassLayerJobs, mLabelJob );

    mStatus = RenderingSecondPass;
    // We have a second pass to do.
    connect( &mSecondPassFutureWatcher, &QFutureWatcher<void>::finished, this, &QgsMapRendererParallelJob::renderLayersSecondPassFinished );
    mSecondPassFuture = QtConcurrent::map( mSecondPassLayerJobs, renderLayerStatic );
    mSecondPassFutureWatcher.setFuture( mSecondPassFuture );
  }
  else
  {
    QgsDebugMsgLevel( QStringLiteral( "PARALLEL finished" ), 2 );

    logRenderingTime( mLayerJobs, mSecondPassLayerJobs, mLabelJob );

    cleanupJobs( mLayerJobs );

    cleanupLabelJob( mLabelJob );

    mStatus = Idle;

    mRenderingTime = mRenderingStart.elapsed();

    emit finished();
  }
}

void QgsMapRendererParallelJob::renderLayersSecondPassFinished()
{
  QgsDebugMsgLevel( QStringLiteral( "PARALLEL finished" ), 2 );

  if ( mLabelJob.context.renderingStopped() )
  {
    // Never cache a first-pass image which still needs its mask.
    for ( const LayerRenderJob &job : mSecondPassLayerJobs )
      job.firstPassJob->completed = false;
    mFinalImage = QImage();
  }
  else
  {
    composeSecondPass( mSecondPassLayerJobs, mLabelJob );
    mFinalImage = composeImage( mSettings, mLayerJobs, mLabelJob );
  }

  logRenderingTime( mLayerJobs, mSecondPassLayerJobs, mLabelJob );

  cleanupJobs( mLayerJobs );

  cleanupSecondPassJobs( mSecondPassLayerJobs );

  cleanupLabelJob( mLabelJob );

  mStatus = Idle;

  mRenderingTime = mRenderingStart.elapsed();

  emit finished();
}

/*
 * See section "Smarter Map Redraws"
 * in https://github.com/qgis/QGIS-Enhancement-Proposals/issues/181
 */
// #define SIMULATE_SLOW_RENDERER

void QgsMapRendererParallelJob::renderLayerStatic( LayerRenderJob &job )
{
  if ( job.context()->renderingStopped() )
    return;

  if ( job.cached )
    return;

  if ( job.previewRenderImage && !job.previewRenderImageInitialized )
  {
    job.previewRenderImage->fill( 0 );
    job.previewRenderImageInitialized = true;
  }

  if ( job.img )
  {
    job.img->fill( 0 );
    job.imageInitialized = true;
  }

  QElapsedTimer t;
  t.start();
  QgsDebugMsgLevel( QStringLiteral( "job %1 start (layer %2)" ).arg( reinterpret_cast< quint64 >( &job ), 0, 16 ).arg( job.layerId ), 2 );
  try
  {
#ifdef SIMULATE_SLOW_RENDERER
    QThread::sleep( 1 );
#endif
    // Only the isolated, freshly cleared layer target may be split. Painter
    // jobs, print output, previews with an underlay and mask passes stay serial.
    const bool isolated = job.img && !job.firstPassJob && !job.previewRenderImage && !job.elevationMap
                          && !job.maskPainter && !job.maskPaintDevice && !job.picture
                          && job.context()->painter() && job.context()->painter()->device() == job.img;
    QScopedValueRollback<QgsMapLayerRenderer *> target( QgsEditLineBands::isolatedRenderer, isolated ? job.renderer : nullptr );
    const bool completed = job.renderer->render();
    QMutexLocker lock( &sPreviewCompletion );
    job.completed = completed;
  }
  catch ( QgsException &e )
  {
    Q_UNUSED( e )
    QgsDebugError( "Caught unhandled QgsException: " + e.what() );
  }
  catch ( std::exception &e )
  {
    Q_UNUSED( e )
    QgsDebugError( "Caught unhandled std::exception: " + QString::fromLatin1( e.what() ) );
  }
  catch ( ... )
  {
    QgsDebugError( QStringLiteral( "Caught unhandled unknown exception" ) );
  }

  job.errors = job.renderer->errors();
  job.renderingTime += t.elapsed();
  QgsDebugMsgLevel( QStringLiteral( "job %1 end [%2 ms] (layer %3)" ).arg( reinterpret_cast< quint64 >( &job ), 0, 16 ).arg( job.renderingTime ).arg( job.layerId ), 2 );
}


void QgsMapRendererParallelJob::renderLabelsStatic( QgsMapRendererParallelJob *self )
{
  LabelRenderJob &job = self->mLabelJob;

  if ( !job.cached )
  {
    QElapsedTimer labelTime;
    labelTime.start();

    QPainter painter;
    if ( job.img )
    {
      job.img->fill( 0 );
      painter.begin( job.img );
    }
    else if ( job.picture )
    {
      painter.begin( job.picture.get() );
    }
    else
    {
      painter.begin( &self->mFinalImage );
    }

    // draw the labels!
    try
    {
      drawLabeling( job.context, self->mLabelingEngineV2.get(), &painter );
    }
    catch ( QgsException &e )
    {
      Q_UNUSED( e )
      QgsDebugError( "Caught unhandled QgsException: " + e.what() );
    }
    catch ( std::exception &e )
    {
      Q_UNUSED( e )
      QgsDebugError( "Caught unhandled std::exception: " + QString::fromLatin1( e.what() ) );
    }
    catch ( ... )
    {
      QgsDebugError( QStringLiteral( "Caught unhandled unknown exception" ) );
    }

    painter.end();

    job.renderingTime = labelTime.elapsed();
    job.complete = true;
    job.participatingLayers = self->participatingLabelLayers( self->mLabelingEngineV2.get() );
    if ( job.img && self->mSecondPassLayerJobs.empty() )
    {
      self->mFinalImage = composeImage( self->mSettings, self->mLayerJobs, self->mLabelJob );
    }
  }
  else if ( job.img && self->mSecondPassLayerJobs.empty() && self->mSettings.devicePixelRatio() > 1 )
  {
    self->mFinalImage = composeImage( self->mSettings, self->mLayerJobs, self->mLabelJob, self->mCache );
  }

  if ( job.img && self->mSecondPassLayerJobs.empty() && !job.context.renderingStopped() )
  {
    if ( auto *engine = dynamic_cast<CanvasLabelingEngine *>( self->mLabelingEngineV2.get() ) )
    {
      if ( self->mSettings.devicePixelRatio() > 1 )
        engine->prepareCanvasImage( self->mFinalImage );
    }
  }
}
