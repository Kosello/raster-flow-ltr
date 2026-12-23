# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare every controlled frame from two runs in the same Qt/font environment."""

import json
import sys
from pathlib import Path


def read(path):
    report = json.loads(Path(path).read_text(encoding="utf-8"))
    return {scene: item["frames"] for scene, item in report["results"].items()}


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("Usage: python compare.py BEFORE.json AFTER.json")
    before, after = map(read, sys.argv[1:])
    if before.keys() != after.keys() or len(before) != 7:
        raise SystemExit("Expected the same seven scenes")
    for scene, frames in before.items():
        if len(frames) != 8 or len(after[scene]) != 8:
            raise SystemExit(f"Incomplete scene {scene}")
        for i, frame in enumerate(frames):
            if frame != after[scene][i]:
                raise SystemExit(f"Image or metadata changed in scene {scene}, frame {i}")
    print("All 56 images and metadata match.")
