# SPDX-License-Identifier: GPL-2.0-or-later
"""Interrupt the timer, transform workers and frame reuse with outstanding canvases."""

from fixtures import make_layer, run, settings
from qgis.core import Qgis, QgsMapRendererCache, QgsMapRendererParallelJob, QgsRectangle
from qgis.PyQt.QtCore import QSize, QThreadPool
from qgis.PyQt.QtTest import QTest

from preview_frames import Block, sig


def verify(folder):
    layers = [make_layer(19 + i, "polygon")[0] for i in range(10)]
    s = settings(layers[0])
    s.setLayers(layers)
    s.setOutputSize(QSize(1100, 760))
    s.setDevicePixelRatio(2.0)
    s.setFlag(Qgis.MapSettingsFlag.RenderPartialOutput, True)
    s.setFlag(Qgis.MapSettingsFlag.DrawLabeling, True)
    cache = QgsMapRendererCache()

    def start(cache):
        j = QgsMapRendererParallelJob(s)
        if cache is not None:
            j.setCache(cache)
        j.start()
        return j

    warm = start(cache)
    warm.waitForFinished()
    original = sig(warm.renderedImage())
    del warm
    pool = QThreadPool.globalInstance()
    s.setExtent(QgsRectangle(250.25, 551, 1680, 1302.5))
    sigs = []
    for i, delay in enumerate((2, 99, 104, 111, 132, 205, 256, 99, 108, 155, 201, 245)):
        b = Block()
        pool.setMaxThreadCount(1)
        pool.start(b)
        assert b.enter.wait(3)
        jobs = [start(cache) for _ in range(2)]
        try:
            QTest.qWait(delay)
            jobs[0].cancelWithoutBlocking()
            if i % 2 == 0:
                a = sig(jobs[1].renderedImage())
                c = sig(jobs[1].renderedImage())
                assert a == c and a != original
                sigs.append(a[-1])
            jobs[1].cancelWithoutBlocking()
        finally:
            b.go.set()
            pool.setMaxThreadCount(4)
            for j in jobs:
                for t in range(500):
                    if not j.isActive():
                        break
                    QTest.qWait(5)
                assert not j.isActive()
            del jobs, j
        assert cache.hasAnyCacheImage(layers[2].id() + "_preview")
    assert len(set(sigs)) == 1
    results = []
    for c in (cache, None):
        j = start(c)
        j.waitForFinished()
        assert not j.errors()
        results.append(sig(j.renderedImage()))
        del j
    assert results[0] == results[1]
    return {"cancellations": 24, "preview": sigs[0], "final": results[0]}


if __name__ == "__main__":
    run(verify)
