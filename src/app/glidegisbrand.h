// SPDX-License-Identifier: GPL-2.0-or-later
// GlideGIS desktop identity. The public PyQGIS API remains unchanged.
#ifndef GLIDEGISBRAND_H
#define GLIDEGISBRAND_H

#include <QIcon>
#include <QLabel>
#include <QPalette>

namespace GlideGisBrand
{
  inline void setWordmark( QLabel *label, int width )
  {
    const bool dark = label->palette().color( QPalette::Window ).lightness() < 128;
    const QIcon logo( dark ? QStringLiteral( ":/images/icons/glidegis-wordmark-light.svg" )
                           : QStringLiteral( ":/images/icons/glidegis-wordmark.svg" ) );
    const QSize size( width, qRound( width * 160.0 / 820.0 ) );
    label->setAccessibleName( QStringLiteral( "GlideGIS" ) );
    label->setFixedSize( size );
    label->setScaledContents( true );
    label->setPixmap( logo.pixmap( size * 2 ) );
  }
}

#endif
