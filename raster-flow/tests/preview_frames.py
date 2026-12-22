# SPDX-License-Identifier: GPL-2.0-or-later
"""Freeze the render workers to compare identical *intermediate* states across DLLs."""

import hashlib
import threading
import time

from fixtures import configure, make_layer, run, settings
from qgis.core import Qgis, QgsMapRendererCache, QgsMapRendererParallelJob, QgsRectangle
from qgis.PyQt.QtCore import QRunnable, QSize, QThreadPool
from qgis.PyQt.QtGui import QColor, QPainter
from qgis.PyQt.QtTest import QTest


def sig(img):
    assert not img.isNull()
    return [
        img.width(),
        img.height(),
        img.devicePixelRatioF(),
        img.dotsPerMeterX(),
        img.dotsPerMeterY(),
        int(img.format()),
        hashlib.sha256(img.constBits().asstring(img.sizeInBytes())).hexdigest(),
    ]


class Block(QRunnable):
    def __init__(self):
        super().__init__()
        self.enter = threading.Event()
        self.go = threading.Event()

    def run(self):
        self.enter.set()
        self.go.wait(20)


def test(folder):
    layers = [make_layer(14 + i, ("point", "line", "polygon")[i % 3])[0] for i in range(7)]
    configure(layers[0], "if($id % 17 = 0, 'Weg ' || $id, NULL)")
    layers[1].setBlendMode(QPainter.CompositionMode_Multiply)
    for i, layer in enumerate(layers):
        layer.setOpacity(0.4 + i * 0.06)
    pool = QThreadPool.globalInstance()
    cases = {}
    for idx, ratio in enumerate((1, 1.25, 1.5, 2, 1, 1, 1)):
        s = settings(layers[0])
        s.setLayers(layers)
        s.setOutputSize(QSize(1000, 620))
        s.setDevicePixelRatio(ratio)
        s.setFlag(Qgis.MapSettingsFlag.RenderPartialOutput, True)
        s.setFlag(Qgis.MapSettingsFlag.DrawLabeling, True)
        cache = QgsMapRendererCache()
        j = QgsMapRendererParallelJob(s)
        j.setCache(cache)
        j.start()
        j.waitForFinished()
        assert not j.errors()
        frames = [sig(j.renderedImage())]
        del j
        key = layers[2].id() + "_preview"
        assert cache.hasAnyCacheImage(key)
        s.setExtent(
            QgsRectangle(230.25, 570.5, 1610, 1420.75)
            if idx < 5
            else QgsRectangle(245.5, 505, 1845.5, 1505)
            if idx == 5
            else QgsRectangle(-10000, -9000, 10000, 9000)
        )
        if idx == 4:
            s.setRotation(19.25)
        b = Block()
        pool.setMaxThreadCount(1)
        pool.start(b)
        assert b.enter.wait(3)
        j = QgsMapRendererParallelJob(s)
        j.setCache(cache)
        times = []
        try:
            j.start()
            assert j.isActive()
            QTest.qWait(240)
            for x in range(3):
                start = time.perf_counter()
                img = j.renderedImage()
                times.append(round((time.perf_counter() - start) * 1000, 3))
                frames.append(sig(img))
                img.fill(QColor("magenta"))
            assert frames[-1] == frames[-2] == frames[-3]
            cache.clearCacheImage(key)
            frames.append(sig(j.renderedImage()))
            if idx < 4:
                assert frames[-1] != frames[-2]
            repl = cache.cacheImage(layers[1].id() + "_preview").copy()
            repl.fill(QColor(210, 30, 40, 170))
            cache.setCacheImage(key, repl)
            frames.append(sig(j.renderedImage()))
            assert frames[-1] != frames[-2]
            cache.clear()
            frames.append(sig(j.renderedImage()))
            assert frames[-1] != frames[-2]
        finally:
            b.go.set()
            pool.setMaxThreadCount(4)
            j.waitForFinished()
        assert not j.errors()
        frames.append(sig(j.renderedImage()))
        cases[str(idx)] = {"frames": frames, "times": times}
        print(idx, ratio, times, flush=True)
        del j, cache
    return cases


if __name__ == "__main__":
    run(test)
