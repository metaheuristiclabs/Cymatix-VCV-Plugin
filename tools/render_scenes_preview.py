#!/usr/bin/env python3
"""SVG mock-up of the Cymatix Scenes expander panel, from res/Scenes.svg and the
layout in src/Scenes.cpp, so the look can be checked without running Rack.
usage: render_scenes_preview.py <rack-res-dir> <plugin-dir> <out.svg>
"""
import sys, pathlib, re

rack_res, plugin, out = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3]
HP, H = 5.08, 128.5
W = 10 * HP
import os
LIGHT = os.environ.get("THEME") == "light"
INK, SOFT, ACCENT, RULE, PLATE = ("#1C1C1F", "#62626A", "#43D6E3", "#A0A0A8", "#C9C9CE") if LIGHT else ("#E6E6EA", "#8C8C96", "#43D6E3", "#4E4E56", "#121214")
SUFFIX = "-light" if LIGHT else ""
PAD = 8.0
PAD_X = [10.16, 20.32, 30.48, 40.64]
PAD_Y = [19.0, 29.16, 39.32, 49.48]
NAME_Y0, NAME_H = 56.5, 7.5
IN_X, IN_Y = [10.16, 25.4, 40.64], 75.0
OUT_X, OUT_Y = [17.78, 33.02], 101.0
GAP_JACK = 7.3

def text(x, y, s, size=2.37, color=INK, anchor="middle", weight=400):
    return f'<text x="{x:.3f}" y="{y:.3f}" font-size="{size}" fill="{color}" text-anchor="{anchor}" font-weight="{weight}">{s}</text>'

def jack(cx, cy):
    p = pathlib.Path(rack_res) / "ComponentLibrary" / "PJ301M-dark.svg"
    s = p.read_text()
    m = re.search(r'width="([\d.]+)mm"\s+height="([\d.]+)mm"', s)
    w, h = (float(m.group(1)), float(m.group(2))) if m else (8.0, 8.0)
    return f'<image href="{p.as_uri()}" x="{cx - w/2:.3f}" y="{cy - h/2:.3f}" width="{w:.3f}" height="{h:.3f}"/>'

fonts = (plugin / "res" / "fonts").as_uri()
e = [f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W*6:.0f}" height="{H*6:.0f}" viewBox="0 0 {W} {H}">
<style>
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-Regular.ttf); font-weight: 400; }}
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-ExtraBold.ttf); font-weight: 800; }}
text {{ font-family: Fig; }}
</style>
<image href="{(plugin / "res" / f"Scenes{SUFFIX}.svg").as_uri()}" x="0" y="0" width="{W}" height="{H}"/>''']
e.append(text(HP, 8.55, "SCENES", 2.71, INK, "start", 800))
e.append(text(W - HP, 8.55, "beside Cymatix", 2.0, SOFT, "end"))
for r, y in enumerate(PAD_Y):
    for c, x in enumerate(PAD_X):
        i = r * 4 + c
        on = i == 3
        e.append(f'<rect x="{x-PAD/2:.3f}" y="{y-PAD/2:.3f}" width="{PAD}" height="{PAD}" rx="1.1" fill="{PLATE}" stroke="{ACCENT if on else RULE}" stroke-width="{0.35 if on else 0.169}"/>')
        e.append(text(x, y + 0.8, str(i + 1), 2.2, ACCENT if on else INK))
e.append(f'<rect x="{HP}" y="{NAME_Y0}" width="{W-2*HP}" height="{NAME_H}" rx="1.1" fill="#0B0B0D"/>')
e.append(f'<circle cx="{HP+2.4}" cy="{NAME_Y0+NAME_H/2}" r="0.8" fill="{ACCENT}"/>')
e.append(text(HP + 4.2, NAME_Y0 + NAME_H / 2 + 0.75, "4  Cassini Feedback", 2.1, "#E6E6EA", "start"))
for x, l in zip(IN_X, ["NEXT", "RST", "SEL"]):
    e.append(jack(x, IN_Y)); e.append(text(x, IN_Y + GAP_JACK, l))
for x, l in zip(OUT_X, ["CHG", "SCN"]):
    e.append(jack(x, OUT_Y)); e.append(text(x, OUT_Y + GAP_JACK, l))
e.append("</svg>")
pathlib.Path(out).write_text("\n".join(e))
print("wrote", out)
