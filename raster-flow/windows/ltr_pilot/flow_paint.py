# SPDX-License-Identifier: GPL-2.0-or-later
# Raster Flow LTR, 2026-12-22
"""Skip Qt's extra background clear only for the standard opaque QGIS viewport."""
from qgis.PyQt.QtCore import Qt
from qgis.PyQt.QtWidgets import QWidget
from qgis.PyQt import sip

class CanvasPaint:
    def __init__(self,canvas):
        self.canvas=canvas
        self.changed=None
        self.canvas.canvasColorChanged.connect(self.sync)
        self.sync()

    def restore(self):
        old=self.changed
        self.changed=None
        if old is not None and not sip.isdeleted(old):
            old.setAttribute(Qt.WA_OpaquePaintEvent,False)
            old.update()

    def sync(self):
        c=self.canvas
        v=c.viewport()
        # QGraphicsView already covers every exposed area with its own
        # solid brush, including strips exposed while dragging the map.
        safe=(v.metaObject().className()=='QWidget' and v.autoFillBackground()
              and c.backgroundBrush().style()==Qt.SolidPattern and c.backgroundBrush().isOpaque()
              and c.canvasColor().alpha()==255 and c.backgroundBrush().color()==c.canvasColor())
        if self.changed is not None and (not safe or v is not self.changed):
            self.restore()
        if safe and not v.testAttribute(Qt.WA_OpaquePaintEvent):
            v.setAttribute(Qt.WA_OpaquePaintEvent,True)
            self.changed=v
            v.update()

    def close(self):
        if self.canvas is not None and not sip.isdeleted(self.canvas):
            self.canvas.canvasColorChanged.disconnect(self.sync)
        self.restore()
        self.canvas=None
