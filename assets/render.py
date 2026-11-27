#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render settings-theme-color.png, the Settings pane icon: a colour wheel of
six segments around a hole, on a 78 x 121 gray coverage mask in the style of
the stock Settings icons, lit from the top and mirrored in a fading
reflection below. Drawing uses ImageMagick's `magick`.

    python3 assets/render.py
    python3 assets/render.py --check
"""

import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
from settings_icon import ART_CENTRE, icon, main, supersampled  # noqa: E402

OUT = HERE / "settings-theme-color.png"
OUTER, INNER = 25, 9  # radii of the wheel and its hole
GAP = 2.4  # width of the cuts between segments
SEGMENTS = 6
ART_TOP, ART_BOTTOM = ART_CENTRE[1] - OUTER, ART_CENTRE[1] + OUTER


def shapes(k):
    """magick -draw arguments for the wheel, white on black, with every
    coordinate scaled by k."""
    cx, cy = ART_CENTRE[0] * k, ART_CENTRE[1] * k
    draw = [
        "-fill",
        "white",
        "-draw",
        f"circle {cx},{cy} {cx + OUTER * k},{cy}",
        "-stroke",
        "black",
        "-strokewidth",
        str(GAP * k),
    ]
    for i in range(SEGMENTS // 2):
        a = math.pi / 2 + i * 2 * math.pi / SEGMENTS
        dx, dy = math.cos(a) * (OUTER + 2) * k, math.sin(a) * (OUTER + 2) * k
        draw += ["-draw", f"line {cx - dx},{cy - dy} {cx + dx},{cy + dy}"]
    draw += [
        "-stroke",
        "none",
        "-fill",
        "black",
        "-draw",
        f"circle {cx},{cy} {cx + INNER * k},{cy}",
    ]
    return draw


def render(out, work):
    icon(out, work, supersampled(work, shapes), ART_TOP, ART_BOTTOM)


if __name__ == "__main__":
    main(__doc__, {OUT: render})
