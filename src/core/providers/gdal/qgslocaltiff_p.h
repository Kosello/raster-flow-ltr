// Raster Flow LTR: added 2026-12-22 for QGIS 3.44.17.
/***************************************************************************
  qgslocaltiff_p.h - Eligibility for local Windows TIFF read optimizations
  SPDX-License-Identifier: GPL-2.0-or-later
 ***************************************************************************/
#ifndef QGSLOCALTIFF_P_H
#define QGSLOCALTIFF_P_H

#include <QDir>
#include <QFileInfo>
#include <qt_windows.h>

namespace QgsLocalTiff
{
  inline bool isLargeLocalFile( const QString &uri )
  {
    if ( !uri.endsWith( QLatin1String( ".tif" ), Qt::CaseInsensitive )
         && !uri.endsWith( QLatin1String( ".tiff" ), Qt::CaseInsensitive ) )
      return false;

    const QString path = QDir::fromNativeSeparators( uri );
    if ( path.mid( 1, 2 ) != QLatin1String( ":/" ) || !path.at( 0 ).isLetter() )
      return false;
    const QString root = QDir::toNativeSeparators( path.left( 3 ) );
    if ( GetDriveTypeW( reinterpret_cast<LPCWSTR>( root.utf16() ) ) != DRIVE_FIXED )
      return false;

    const QFileInfo file( path );
    return file.isFile() && !file.isSymLink() && file.size() >= 64 * 1024 * 1024;
  }
}

#endif
