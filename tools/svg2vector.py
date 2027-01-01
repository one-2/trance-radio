#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the Android vector drawables of the monkey from art/monkey.svg. Run it after a change of the drawing."""
import re
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "android/app/src/main/res"
NS = "{http://www.w3.org/2000/svg}"
ATTRS = {"fill": "fillColor", "stroke": "strokeColor", "stroke-width": "strokeWidth",
         "stroke-linecap": "strokeLineCap", "stroke-linejoin": "strokeLineJoin"}
ARMS = ("arm-left", "arm-right")


def color(value):
    if value == "none":
        return None
    if len(value) == 4:
        value = "#" + "".join(c * 2 for c in value[1:])
    return value


def paths(element, inherited):
    style = {**inherited, **{k: v for k, v in element.attrib.items() if k in ATTRS}}
    tag = element.tag.removeprefix(NS)
    if tag in ("svg", "g"):
        turn = element.get("transform")
        if turn is not None:
            m = re.fullmatch(r"rotate\((\S+) (\S+) (\S+)\)", turn)
            if not m:
                raise SystemExit(f"svg2vector: cannot convert transform {turn}")
            yield '<group android:rotation="{}" android:pivotX="{}" android:pivotY="{}">'.format(*m.groups())
        for child in element:
            yield from paths(child, style)
        if turn is not None:
            yield "</group>"
        return
    if "transform" in element.attrib:
        raise SystemExit(f"svg2vector: cannot convert a transform on <{tag}>")
    a = element.attrib
    if tag == "path":
        data = a["d"]
    elif tag in ("circle", "ellipse"):
        cx, cy = float(a["cx"]), float(a["cy"])
        rx, ry = float(a.get("rx", a.get("r", 0))), float(a.get("ry", a.get("r", 0)))
        data = (f"M{cx - rx:g},{cy:g} a{rx:g},{ry:g} 0 1,0 {2 * rx:g},0 "
                f"a{rx:g},{ry:g} 0 1,0 {-2 * rx:g},0 Z")
    else:
        raise SystemExit(f"svg2vector: cannot convert <{tag}>")
    out = [f'android:pathData="{data}"']
    style.setdefault("fill", "#000000")
    for key, value in style.items():
        if key in ("fill", "stroke"):
            value = color(value)
        if value is not None:
            out.append(f'android:{ATTRS[key]}="{value}"')
    yield "<path " + "\n        ".join(out) + " />"


def vector(name, body, size=512, dp=512):
    (RES / name).parent.mkdir(parents=True, exist_ok=True)
    (RES / name).write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n'
        "<!-- Generated from art/monkey.svg (CC0-1.0) by tools/svg2vector.py. Do not edit. -->\n"
        '<vector xmlns:android="http://schemas.android.com/apk/res/android"\n'
        f'    android:width="{dp}dp" android:height="{dp}dp"\n'
        f'    android:viewportWidth="{size}" android:viewportHeight="{size}">\n'
        f"{body}\n</vector>\n")


def lines(items):
    return "\n".join("    " + p for p in items)


svg = ET.parse(ROOT / "art/monkey.svg").getroot()
parts = {key: [] for key in ("body", *ARMS)}
for child in svg:
    key = child.get("id") if child.get("id") in ARMS else "body"
    parts[key] += paths(child, {})
vector("drawable/monkey_body.xml", lines(parts["body"]))
vector("drawable/monkey_arm_left.xml", lines(parts["arm-left"]))
vector("drawable/monkey_arm_right.xml", lines(parts["arm-right"]))
# The icon: the clap pose, inside the adaptive icon's safe circle.
everything = lines(parts["body"] + parts["arm-left"] + parts["arm-right"])
vector("drawable/ic_launcher_foreground.xml",
       f'    <group android:translateX="124" android:translateY="124">\n{everything}\n    </group>',
       size=760, dp=108)
