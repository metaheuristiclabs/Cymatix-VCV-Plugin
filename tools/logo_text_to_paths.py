#!/usr/bin/env python3
"""Replaces <text> in the Meta Heuristics Lab logo SVG with glyph outlines,
since Rack's SVG renderer (nanosvg) ignores text. Arial isn't available here,
so it uses Liberation Sans, which has the same letter widths as Arial.
usage: logo_text_to_paths.py <in.svg> <font.ttf> <out.svg>
"""
import re, sys
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

src, fontPath, out = sys.argv[1:4]
svg = open(src, encoding="utf-8").read()
font = TTFont(fontPath)
cmap = font.getBestCmap()
glyphs = font.getGlyphSet()
upem = font["head"].unitsPerEm
hmtx = font["hmtx"]

def text_to_path(m):
    attrs, content = m.group(1), m.group(2)
    x = float(re.search(r'\bx="([-\d.]+)', attrs).group(1))
    y = float(re.search(r'\by="([-\d.]+)', attrs).group(1))
    style = re.search(r'style="([^"]*)"', attrs).group(1)
    size = float(re.search(r'font-size:([\d.]+)', style).group(1))
    s = size / upem
    paint = ";".join(p for p in style.split(";") if p.strip() and not p.strip().startswith("font"))
    pen = SVGPathPen(glyphs)
    cx = x
    for ch in content:
        name = cmap.get(ord(ch))
        if not name:
            continue
        glyphs[name].draw(TransformPen(pen, (s, 0, 0, -s, cx, y)))
        cx += hmtx[name][0] * s
    return f'<path d="{pen.getCommands()}" style="{paint}"/>'

svg2, n = re.subn(r"<text([^>]*)>([^<]*)</text>", text_to_path, svg)
open(out, "w", encoding="utf-8").write(svg2)
print(f"converted {n} text element(s) -> {out}")
