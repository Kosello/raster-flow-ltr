# SPDX-License-Identifier: GPL-2.0-or-later
# GlideGIS, 2026-12-22
"""Optional Windows provider for the isolated QGIS LTR pilot. GPL-2.0-or-later."""
from pathlib import Path
import ctypes
import os
import hashlib

from qgis.core import Qgis, QgsApplication
from qgis.PyQt.QtCore import QThreadPool, QT_VERSION_STR
from qgis.PyQt.QtWidgets import QAction


def classFactory(iface):
    return LocalPilot(iface)


class LocalPilot:
    menu = "GlideGIS performance pilot"

    def __init__(self, iface):
        self.iface = iface
        self.lib = None
        self.action = None
        self.previous = None
        self.paint = None
        self.paint_action = None

    def initProcessing(self):
        if self.lib is not None:
            return
        if (os.name != "nt" or ctypes.sizeof(ctypes.c_void_p) != 8
                or Qgis.QGIS_VERSION_INT != 34417 or QT_VERSION_STR != "5.15.13"):
            raise RuntimeError("The pilot requires the official Windows x64 QGIS 3.44.17 build with Qt 5.15.13.")
        if QgsApplication.processingRegistry().providerById("ltrjoins"):
            raise RuntimeError("The GlideGIS joins provider is already loaded.")
        filename = Path(__file__).resolve().with_name("ltrjoins.dll")
        if hashlib.sha256(filename.read_bytes()).hexdigest() != "b74d53596a41ab0bb1b4e103229b16c92a3d0e7aa80bd256b23a28aae8e733eb":
            raise RuntimeError("The pilot library differs from the tested build.")
        lib = ctypes.CDLL(str(filename))
        if lib.start_provider() != 1:
            raise RuntimeError("QGIS could not load the GlideGIS joins provider.")
        self.lib = lib

    def initGui(self):
        self.initProcessing()
        if self.action is not None:
            return
        self.action = QAction("Limit the Qt thread pool to 2 for this session", self.iface.mainWindow())
        self.action.setCheckable(True)
        self.action.setToolTip("Optional for expression-heavy maps. This also affects other Qt jobs. Uncheck to restore the previous limit.")
        self.action.toggled.connect(self.limit_threads)
        self.iface.addPluginToMenu(self.menu, self.action)
        self.paint_action = QAction("Skip duplicate canvas fill on solid backgrounds", self.iface.mainWindow())
        self.paint_action.setCheckable(True)
        self.paint_action.toggled.connect(self.toggle_canvas)
        self.iface.addPluginToMenu(self.menu, self.paint_action)
        self.paint_action.setChecked(self.iface.mapCanvas().devicePixelRatioF() >= 2.0)

    def toggle_canvas(self, enabled):
        if self.paint is not None:
            self.paint.close()
            self.paint = None
        if enabled:
            from .canvas_paint import CanvasPaint
            self.paint = CanvasPaint(self.iface.mapCanvas())


    def limit_threads(self, enabled):
        pool = QThreadPool.globalInstance()
        if enabled and self.previous is None:
            self.previous = pool.maxThreadCount()
            if self.previous > 2:
                pool.setMaxThreadCount(2)
        elif not enabled and self.previous is not None:
            if pool.maxThreadCount() == 2 and self.previous > 2:
                pool.setMaxThreadCount(self.previous)
            self.previous = None

    def unload(self):
        self.toggle_canvas(False)
        if self.paint_action is not None:
            self.iface.removePluginMenu(self.menu, self.paint_action)
            self.paint_action.deleteLater()
            self.paint_action = None
        self.limit_threads(False)
        if self.action is not None:
            self.iface.removePluginMenu(self.menu, self.action)
            self.action.deleteLater()
            self.action = None
        if self.lib is not None:
            if QgsApplication.processingRegistry().providerById("ltrjoins"):
                self.lib.stop_provider()
            self.lib = None
