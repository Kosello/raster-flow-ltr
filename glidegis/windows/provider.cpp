// SPDX-License-Identifier: GPL-2.0-or-later
// Separate provider for the LTR pilot. No replacement of the native provider.
#include "qgsapplication.h"
#include "qgsprocessingregistry.h"
#include "qgsprocessingprovider.h"
#include "qgsalgorithmjoinbylocation.h"
#include "qgsalgorithmjoinbyattribute.h"
#include <memory>

class LocalJoinProvider final : public QgsProcessingProvider
{
  public:
    QString id() const override
    {
#ifdef REFERENCE
      return QStringLiteral( "ltrreference" );
#else
      return QStringLiteral( "ltrjoins" );
#endif
    }
    QString name() const override
    {
#ifdef REFERENCE
      return QStringLiteral( "GlideGIS baseline joins" );
#else
      return QStringLiteral( "GlideGIS optimised joins" );
#endif
    }
    bool supportsNonFileBasedOutput() const override { return true; }
  protected:
    void loadAlgorithms() override
    {
      addAlgorithm( new QgsJoinByLocationAlgorithm() );
      addAlgorithm( new QgsJoinByAttributeAlgorithm() );
    }
};

extern "C" __declspec(dllexport) int start_provider() noexcept
{
  try
  {
    auto provider = std::make_unique<LocalJoinProvider>();
    auto *registry = QgsApplication::processingRegistry();
    if ( !registry || registry->providerById( provider->id() ) )
      return 0;
    if ( !registry->addProvider( provider.get() ) )
      return 0;
    provider.release();
    return 1;
  }
  catch (...) { return 0; }
}
extern "C" __declspec(dllexport) int stop_provider() noexcept
{
  try
  {
    LocalJoinProvider info;
    return QgsApplication::processingRegistry()->removeProvider( info.id() ) ? 1 : 0;
  }
  catch (...) { return 0; }
}
