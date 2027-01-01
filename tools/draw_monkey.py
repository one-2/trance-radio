#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the monkey: writes art/monkey.svg, pixel art in the head unit's style. Run it, then
tools/svg2vector.py.

The grid is 72 x 72. One monkey pixel is 2.5 picture pixels of the upright unit (180 / 72), the size of the
wordmark's pixel. The colours are the head unit's (src/face/headunit.cpp). The soles end at row 70, which is
web/page.js' and RadioView's FEET = 496.5 / 512."""
import math
from pathlib import Path

N = 72
OUT = Path(__file__).resolve().parent.parent / "art/monkey.svg"

# The head unit's colours.
SEAM, GLOSS, GLOSS_DARK = "#1a1d23", "#1d2028", "#050608"
SILVER_LIGHT, KEY_TOP, KEY_LOW, SILVER_DARK, METAL = "#f2f4f7", "#e6e9ee", "#abb1bb", "#858c98", "#5d6470"
GRAPHITE, GRAPHITE_LIGHT = "#3a3f49", "#565d6c"
RED, RED_LIGHT, RED_DARK, RED_DIM = "#c3132c", "#e8354a", "#8e0a1e", "#6e2531"
RING, LED, LED_WHITE, DEEP, DEEP_DARK = "#1e8cff", "#38c8ff", "#d8f6ff", "#2457c8", "#06163a"
WHITE = "#ffffff"


def oval(cx, cy, rx, ry):
    return {(x, y) for x in range(N) for y in range(N) if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1}


def polygon(*points):
    def inside(px, py):
        odd = False
        for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
            if (ay > py) != (by > py) and px < ax + (py - ay) / (by - ay) * (bx - ax):
                odd = not odd
        return odd
    return {(x, y) for x in range(N) for y in range(N) if inside(x + .5, y + .5)}


def stroke(width, *points):
    """A line with round ends."""
    out = set()
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        dx, dy = bx - ax, by - ay
        for x in range(N):
            for y in range(N):
                t = max(0, min(1, ((x + .5 - ax) * dx + (y + .5 - ay) * dy) / (dx * dx + dy * dy or 1)))
                if math.hypot(x + .5 - ax - t * dx, y + .5 - ay - t * dy) <= width / 2:
                    out.add((x, y))
    return out


def edge(mask, dx, dy):
    """The pixels of mask whose neighbour that way is outside it."""
    return {(x, y) for x, y in mask if (x + dx, y + dy) not in mask}


def rim(mask):
    return edge(mask, 1, 0) | edge(mask, -1, 0) | edge(mask, 0, 1) | edge(mask, 0, -1)


class Layer(dict):
    def paint(self, mask, color):
        for p in mask:
            self[p] = color

    def shape(self, mask, top, bottom, light=None, shade=None, seam=SEAM, split=.5):
        """As a key of the unit: a dark seam, a bevel lit from above, and a face in two tones."""
        self.paint(mask, seam)
        inner = mask - rim(mask)
        if not inner:
            return
        ys = [y for _, y in inner]
        middle = min(ys) + (max(ys) - min(ys) + 1) * split
        for x, y in inner:
            self[x, y] = top if y < middle else bottom
        # One row of the two tones mixed in a checker, as the dot matrix would.
        for x, y in inner:
            if y == int(middle) and (x + y) % 2:
                self[x, y] = top
        if light:
            self.paint(edge(inner, 0, -1) | edge(inner, -1, 0), light)
        if shade:
            self.paint(edge(inner, 0, 1) | edge(inner, 1, 0), shade)

    def art(self, x, y, rows, colors):
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c != ".":
                    self[x + i, y + j] = colors[c]


def fur(layer, mask, **kw):
    """Gloss black, with the knob's blue light on the right side."""
    layer.shape(mask, GRAPHITE, GLOSS, light=GRAPHITE_LIGHT, **kw)
    layer.paint(edge(mask - rim(mask), 1, 0), RING)


def silver(layer, mask, **kw):
    layer.shape(mask, KEY_TOP, KEY_LOW, light=SILVER_LIGHT, shade=SILVER_DARK, **kw)


def key():
    k = Layer()
    silver(k, stroke(5, (24, 43), (10, 40)))
    silver(k, oval(7.5, 35.5, 5.5, 4.5) | oval(7.5, 45, 5.5, 4.5) | stroke(4, (9, 36), (9, 45)))
    for cy in (35.5, 45):
        k.paint(oval(6.5, cy, 2.2, 1.6), SEAM)
    k.paint({(9, 40), (10, 40)}, LED)
    return k


def tail():
    t = Layer()
    fur(t, stroke(5, (47, 61), (55, 64), (62, 61), (66, 54), (64, 48), (59, 47), (57, 51), (60, 54)))
    return t


def body():
    b = Layer()
    # legs and feet
    for side in (1, -1):
        def at(x, y):
            return (36 - side * (36 - x), y)
        b.shape(polygon(at(28, 53), at(19, 57), at(14, 64), at(30, 68), at(35, 60), at(33, 54)),
                DEEP, DEEP, light=RING, shade=DEEP_DARK)
    for cx in (21, 51):
        silver(b, oval(cx, 65.4, 7, 4.6), split=.6)
        b.paint({(cx - 3, 62), (cx - 3, 63), (cx, 62), (cx, 63), (cx + 3, 62), (cx + 3, 63)}, SILVER_DARK)
    # jacket
    jacket = polygon((28, 36), (44, 36), (50, 45), (48, 57), (43, 59), (29, 59), (24, 57), (22, 45))
    b.shape(jacket, RED, RED_DARK, light=RED_LIGHT, split=.6)
    b.shape(polygon((28, 38), (44, 38), (36, 47)), KEY_TOP, KEY_LOW)
    b.paint({(36, y) for y in range(46, 58)}, SEAM)
    for y in (47, 51, 55):           # three lamps for buttons
        b.art(33, y, ["ww", "bb"], {"w": LED_WHITE, "b": LED})
    # upper arms
    for points in (((27, 41), (19, 52)), ((45, 41), (53, 52))):
        b.shape(stroke(7.6, *points), RED, RED_DARK, light=RED_LIGHT)
    return b


def head():
    h = Layer()
    for cx in (17.5, 54.5):
        fur(h, oval(cx, 21, 7.5, 7.5))
        silver(h, oval(cx, 21, 4.4, 4.4))
        h.paint(oval(cx, 21.5, 2, 2), SILVER_DARK)
    fur(h, oval(36, 23.5, 17, 16))
    # the face: a darker mask round the eyes, the muzzle lighter and in front of it
    face = oval(30, 20, 8.5, 9) | oval(42, 20, 8, 9) | oval(36, 27, 11, 8)
    h.shape(face, KEY_LOW, SILVER_DARK, light=KEY_TOP, split=.6)
    h.shape(oval(36, 31.5, 13, 7.8), KEY_TOP, KEY_LOW, light=SILVER_LIGHT, shade=SILVER_DARK, split=.65)
    # the fez, knocked sideways, with a lamp on top
    hat = polygon((25, 11), (27, 2), (39, 1), (45, 7), (36, 8))
    h.shape(hat, RED, RED_DARK, light=RED_LIGHT, split=.65)
    h.paint(stroke(1.2, (27, 9), (35, 6.5), (43, 7)) & hat, SILVER_LIGHT)
    h.paint(stroke(1, (29, 3), (25, 3), (23, 6)), KEY_LOW)
    h.art(21, 6, [".bb.", "bwbb", "bbbb", ".bb."], {"b": LED, "w": LED_WHITE})
    # eyes: one bigger than the other, red rims, small pupils that do not agree
    for white in (oval(30.5, 19.5, 6, 6.5), oval(43, 20.5, 5, 5)):
        h.paint(white, RED)
        inner = white - rim(white)
        h.paint(inner, WHITE)
        h.paint(edge(inner, 0, 1), KEY_TOP)
    h.art(31, 20, ["kkk", "kwk", "kkk"], {"k": GLOSS_DARK, "w": WHITE})
    h.art(41, 18, ["kk", "kk"], {"k": GLOSS_DARK})
    for p in ((26, 17), (27, 18), (28, 23), (29, 22), (46, 22), (45, 21), (41, 23)):
        h[p] = RED_LIGHT
    # brows
    h.paint(stroke(1.6, (22.5, 14.5), (25, 11.8), (30, 11), (34, 13.5)), GLOSS)
    h.paint(stroke(1.6, (38, 13.5), (43, 15), (49, 14)), GLOSS)
    # nose
    h.art(34, 26, ["kk.kk", "kk.kk"], {"k": SEAM})
    # a grin that is too wide, teeth clenched: 'o' mouth, 'k' the seam, 'w' and 's' teeth, 'g' between them
    h.art(25, 27, [
        "k....................k",
        "kkk................kkk",
        ".kookkk........kkkook.",
        ".kwwgwwkkkkkkkkwwgwwk.",
        ".kwwgwwgwwgwwgwwgwwgk.",
        "..kgggggggggggggggggk.",
        "..kswgswgswgswgswgswk.",
        "...ksgssgssgssgssgsk..",
        "....kooooorrrrooook...",
        "......kkkkkkkkkkkk....",
    ], {"k": SEAM, "o": RED_DARK, "r": RED, "w": WHITE, "s": KEY_TOP, "g": SILVER_DARK})
    return h


def arm(side):
    """The forearm, the cymbal and the hand, drawn with the cymbals met. side: 1 left, -1 right."""
    a = Layer()

    def mirrored(layer):
        return {((x if side == 1 else N - 1 - x), y): c for (x, y), c in layer.items()}

    a.shape(stroke(7, (22.5, 53), (28, 53)), RED, RED_DARK, light=RED_LIGHT)
    # a chrome cymbal, turned to the front: a lip, a groove and the face, lit from above left, and a red boss
    cx, cy, rx, ry = 29.5, 47, 7, 10.5
    disc = oval(cx, cy, rx, ry)
    a.paint(disc, SEAM)
    for x, y in disc - rim(disc):
        u, v = (x + .5 - cx) / rx, (y + .5 - cy) / ry
        r, lit = math.hypot(u, v), u + v < 0
        a[x, y] = ((SILVER_LIGHT if lit else SILVER_DARK) if r > .74 else
                   (SILVER_DARK if lit else METAL) if r > .58 else (KEY_TOP if lit else KEY_LOW))
    a.shape(oval(cx, cy, 3, 3.8), RED_LIGHT, RED, seam=METAL)
    a.paint({(28, 46), (28, 45), (29, 45)}, LED_WHITE)
    a.paint({(25, 41), (26, 40), (27, 39), (25, 42)}, WHITE)   # the glint
    # the hand holds the cymbal from below
    silver(a, oval(27, 54.5, 3.8, 3.4))
    a.paint({(27, 55), (27, 56), (29, 55), (29, 56)}, SILVER_DARK)
    return mirrored(a)


def path(pixels):
    """One colour's pixels as rectangles: runs along the rows, equal runs below each other joined."""
    runs = {}
    for y in range(N):
        x = 0
        while x < N:
            if (x, y) in pixels:
                end = x
                while (end, y) in pixels:
                    end += 1
                runs.setdefault((x, end - x), []).append(y)
                x = end
            else:
                x += 1
    rects = []
    for (x, w), ys in runs.items():
        top = last = ys[0]
        for y in ys[1:] + [None]:
            if y != last + 1 if y is not None else True:
                rects.append((top, x, w, last + 1 - top))
                top = y
            last = y
    return "".join(f"M{x} {y}h{w}v{h}h{-w}z" for y, x, w, h in sorted(rects))


def group(name, layer):
    colors = {}
    for p, c in layer.items():
        assert 0 <= p[0] < N and 0 <= p[1] < N, (name, p)
        colors.setdefault(c, set()).add(p)
    paths = "\n".join(f'    <path fill="{c}" d="{path(colors[c])}"/>' for c in sorted(colors))
    return f'  <g id="{name}">\n{paths}\n  </g>'


def main():
    parts = [("key", key()), ("tail", tail()), ("body", body()), ("head", head()),
             ("arm-left", arm(1)), ("arm-right", arm(-1))]
    OUT.write_text(
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        "<!-- Wind-up cymbal monkey, pixel art. Original drawing for trance-radio. SPDX-License-Identifier: CC0-1.0\n"
        "     Generated by tools/draw_monkey.py. Do not edit.\n"
        "     Clap: the groups arm-left and arm-right move by whole pixels. 0 0 = the cymbals meet.\n"
        '     Open: arm-left translate(-9 -2), arm-right translate(9 -2). -->\n'
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {N} {N}" width="512" height="512" '
        'shape-rendering="crispEdges">\n'
        + "\n".join(group(*p) for p in parts) + "\n</svg>\n")


if __name__ == "__main__":
    main()
