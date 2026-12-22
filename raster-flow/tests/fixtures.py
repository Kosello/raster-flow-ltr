# SPDX-License-Identifier: GPL-2.0-or-later
"""Deterministic, local fixtures for the Raster Flow LTR canvas tests."""

import json
import os
import sys
import tempfile
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from qgis.core import (
    Qgis,
    QgsApplication,
    QgsFeature,
    QgsGeometry,
    QgsLineSymbol,
    QgsMapSettings,
    QgsPalLayerSettings,
    QgsPointXY,
    QgsProject,
    QgsRectangle,
    QgsSingleSymbolRenderer,
    QgsTextFormat,
    QgsVectorLayer,
    QgsVectorLayerSimpleLabeling,
)
from qgis.PyQt.QtCore import QCoreApplication, QEvent, QSize, QThreadPool


def make_layer(side=100, kind="line"):
    from qgis.core import QgsFillSymbol, QgsMarkerSymbol

    wkb = {"line": "LineString", "polygon": "Polygon", "point": "Point"}[kind]
    layer = QgsVectorLayer(wkb + "?crs=EPSG:3857&index=yes", "roads", "memory")
    features = []
    scale = 100.0 / side
    for row in range(side):
        for col in range(side):
            f = QgsFeature()
            x, y = col * 20 + 10, row * 20 + 10
            if kind == "point":
                f.setGeometry(QgsGeometry.fromPointXY(QgsPointXY(x * scale, y * scale)))
            elif kind == "polygon":
                f.setGeometry(
                    QgsGeometry.fromPolygonXY(
                        [
                            [
                                QgsPointXY((x + dx) * scale, (y + dy) * scale)
                                for dx, dy in ((-8, -7), (7, -6), (0, 0), (-6, 5), (-8, -7))
                            ]
                        ]
                    )
                )
            else:
                f.setGeometry(
                    QgsGeometry.fromPolylineXY(
                        [
                            QgsPointXY((col * 20 + 2 + i * 4) * scale, (row * 20 + dy) * scale)
                            for i, dy in enumerate((6, 8, 10, 7, 5))
                        ]
                    )
                )
            features.append(f)
    ok, saved = layer.dataProvider().addFeatures(features)
    assert ok and layer.featureCount() == side * side
    layer.updateExtents()
    if kind == "polygon":
        symbol = QgsFillSymbol.createSimple(
            {
                "color": "100,165,203",
                "outline_color": "30,88,135",
                "outline_width": "0.3",
                "joinstyle": "bevel",
            }
        )
    elif kind == "point":
        symbol = QgsMarkerSymbol.createSimple(
            {"name": "circle", "size": "2.2", "color": "30,88,135", "outline_style": "no"}
        )
    else:
        symbol = QgsLineSymbol.createSimple({"line_color": "30,88,135", "line_width": "0.5"})
    # Use a native renderer, just as when loading a saved project style.
    layer.setRenderer(QgsSingleSymbolRenderer(symbol).clone())
    QgsProject.instance().addMapLayer(layer, False)
    return layer, [f.id() for f in saved]


def configure(layer, expression, placement=None):
    label = QgsPalLayerSettings()
    label.isExpression = True
    label.fieldName = expression
    label.setFormat(QgsTextFormat())
    if placement is not None:
        label.placement = placement
    layer.setLabeling(QgsVectorLayerSimpleLabeling(label))
    layer.setLabelsEnabled(True)
    return label


def settings(layer):
    s = QgsMapSettings()
    s.setOutputSize(QSize(1440, 900))
    s.setFlag(Qgis.MapSettingsFlag.DrawEditingInfo, True)
    s.setDestinationCrs(layer.crs())
    s.setExtent(QgsRectangle(200, 500, 1800, 1500))
    s.setLayers([layer])
    return s


def run(test):
    """Run in a disposable profile. The output path must not already exist."""
    if not __debug__:
        raise RuntimeError("Run these checks without python -O")
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: python {Path(sys.argv[0]).name} RESULT.json")
    with tempfile.TemporaryDirectory(prefix="raster-flow-") as work:
        os.environ["QGIS_CUSTOM_CONFIG_PATH"] = work
        if os.getenv("QGIS_PREFIX_PATH"):
            QgsApplication.setPrefixPath(os.environ["QGIS_PREFIX_PATH"], True)
        app = QgsApplication([], True, str(Path(work) / "profile"))
        app.initQgis()
        QThreadPool.globalInstance().setMaxThreadCount(4)
        try:
            assert (
                Path(QgsApplication.qgisSettingsDirPath())
                .resolve()
                .is_relative_to(Path(work).resolve())
            )
            results = test(work)
            with Path(sys.argv[1]).open("x", encoding="utf-8") as output:
                json.dump({"version": Qgis.QGIS_VERSION, "results": results}, output, indent=2)
        finally:
            QThreadPool.globalInstance().waitForDone()
            QgsProject.instance().clear()
            QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)
            app.exitQgis()
