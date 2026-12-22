#!/usr/bin/env python3
"""Builds an SVG mock-up of the Cymatix panel (control section + preview screen)
from res/Cymatix.svg, Rack's own component SVGs, and the label layout in
src/Cymatix.cpp, so the look can be checked without running Rack.
usage: render_preview.py <rack-res-dir> <plugin-dir> <out.svg> [width-hp] [screen.png]
"""
import sys, re, pathlib

rack_res, plugin, out = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3]
hp = int(sys.argv[4]) if len(sys.argv) > 4 else 32
screen_png = sys.argv[5] if len(sys.argv) > 5 else None
HP, H = 5.08, 128.5
W = hp * HP
CONTROL_W = 12 * HP
COLS = [9.525, 23.495, 37.465, 51.435]
KNOB_Y, CV_Y, SYNC_Y, OUT_Y = 19.5, [39.0, 53.5], 72.5, 101.0
GAP_ROGAN, GAP_JACK = 9.1, 7.3
import os
LIGHT = os.environ.get("THEME") == "light"
INK, SOFT, ACCENT, RULE = ("#1C1C1F", "#62626A", "#43D6E3", "#A0A0A8") if LIGHT else ("#E6E6EA", "#8C8C96", "#43D6E3", "#4E4E56")
FACE_C, PLATE_C, METER_C = ("#DEDEE1", "#C9C9CE", "#AAAAB1") if LIGHT else ("#2A2A2D", "#121214", "#26262A")
SUFFIX = "-light" if LIGHT else ""
OPEN_X, OPEN_W, OPEN_H = 44.45, 21.0, 7.0

def comp(name, cx, cy):
    p = pathlib.Path(rack_res) / "ComponentLibrary" / name
    s = p.read_text()
    m = re.search(r'width="([\d.]+)mm"\s+height="([\d.]+)mm"', s)
    if m:
        w, h = float(m.group(1)), float(m.group(2))
    else:
        vb = re.search(r'viewBox="[\d.\s-]+?([\d.]+)\s+([\d.]+)"', s)
        w, h = float(vb.group(1)) * 25.4 / 75, float(vb.group(2)) * 25.4 / 75
    return f'<image href="{p.as_uri()}" x="{cx - w/2:.3f}" y="{cy - h/2:.3f}" width="{w:.3f}" height="{h:.3f}"/>'

def text(x, y, s, size=2.37, color=INK, anchor="middle", weight=400):
    return f'<text x="{x:.3f}" y="{y:.3f}" font-size="{size}" fill="{color}" text-anchor="{anchor}" font-weight="{weight}">{s}</text>'

panel = (plugin / "res" / f"Cymatix{SUFFIX}.svg").as_uri()
fonts = (plugin / "res" / "fonts").as_uri()
e = [f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W*6:.0f}" height="{H*6:.0f}" viewBox="0 0 {W} {H}">
<style>
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-Regular.ttf); font-weight: 400; }}
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-SemiBold.ttf); font-weight: 600; }}
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-ExtraBold.ttf); font-weight: 800; }}
text {{ font-family: Fig; }}
</style>
<rect width="{W}" height="{H}" fill="{FACE_C}"/>
<image href="{panel}" x="0" y="0" width="{CONTROL_W}" height="{H}"/>''']
# screen
sx0, sx1, sy0, sy1 = CONTROL_W, W - HP, HP, H - HP
if sx1 - sx0 > 8:
    e.append(f'<rect x="{sx0}" y="{sy0}" width="{sx1-sx0}" height="{sy1-sy0}" rx="1.27" fill="#0B0B0D"/>')
    if screen_png:
        pad = 0.6
        bw, bh = sx1 - sx0 - 2 * pad, sy1 - sy0 - 2 * pad
        try:
            from PIL import Image
            iw, ih = Image.open(screen_png).size
        except Exception:
            iw, ih = 256, 149
        sc = min(bw / iw, bh / ih)
        w, h = iw * sc, ih * sc
        e.append(f'<image href="{pathlib.Path(screen_png).resolve().as_uri()}" x="{sx0+pad+(bw-w)/2:.3f}" y="{sy0+pad+(bh-h)/2:.3f}" width="{w:.3f}" height="{h:.3f}" preserveAspectRatio="none"/>')
        e.append(text(sx0 + 1.8, sy1 - 1.8, "in the module  60 fps  120.0 bpm", 1.7, "rgba(230,230,234,0.6)", "start"))
# resize grip
for x in (5, 9):
    gx = W - HP + x * 25.4 / 75
    e.append(f'<path d="M{gx:.3f} {H/2-4.7:.3f}V{H/2+4.7:.3f}" stroke="{RULE}" stroke-width="0.34"/>')
e.append(text(HP, 8.55, "CYMATIX", 2.71, INK, "start", 800))
for i, x in enumerate(COLS):
    for layer in ("Davies_bg.svg", "Davies.svg", "Davies_fg.svg"):
        e.append(f'<image href="{(plugin / "res" / "knob" / layer).as_uri()}" x="{x-5.8:.3f}" y="{KNOB_Y-5.8:.3f}" width="11.6" height="11.6"/>')
    e.append(text(x, KNOB_Y + GAP_ROGAN, f"K{i+1}"))
for r, y in enumerate(CV_Y):
    for i, x in enumerate(COLS):
        e.append(comp("PJ301M-dark.svg", x, y))
        e.append(text(x, y + GAP_JACK, f"CV {r*4+i+1}"))
e.append(comp("PJ301M-dark.svg", COLS[0], SYNC_Y)); e.append(text(COLS[0], SYNC_Y + GAP_JACK, "CLK"))
e.append(comp("PJ301M-dark.svg", COLS[1], SYNC_Y)); e.append(text(COLS[1], SYNC_Y + GAP_JACK, "RST"))
bx, by = OPEN_X - OPEN_W / 2, SYNC_Y - OPEN_H / 2
e.append(f'<rect x="{bx}" y="{by}" width="{OPEN_W}" height="{OPEN_H}" rx="1.35" fill="{PLATE_C}" stroke="{RULE}" stroke-width="0.169"/>')
e.append(f'<circle cx="{bx+3.2}" cy="{SYNC_Y}" r="2.6" fill="{ACCENT}" opacity="0.18"/><circle cx="{bx+3.2}" cy="{SYNC_Y}" r="0.9" fill="{ACCENT}"/>')
e.append(text(OPEN_X + 1.2, SYNC_Y + 0.85, "OPEN", 2.37, INK, "middle", 600))
e.append(text(OPEN_X, SYNC_Y + GAP_JACK, "opens a browser view", 2.0, SOFT))
levels = [0.62, -0.4, 0.25, 1.0]
for i, x in enumerate(COLS):
    e.append(comp("PJ301M-dark.svg", x, OUT_Y))
    e.append(text(x, OUT_Y + GAP_JACK, f"OUT {i+1}"))
    y = OUT_Y + GAP_JACK + 3.6
    e.append(f'<rect x="{x-4.5}" y="{y}" width="9" height="1" rx="0.5" fill="{METER_C}"/>')
    v = levels[i]
    e.append(f'<rect x="{x if v >= 0 else x + 4.5*v:.3f}" y="{y}" width="{abs(4.5*v):.3f}" height="1" fill="{ACCENT}"/>')
e.append(text(CONTROL_W - HP, 8.55, "powered by hydra-synth", 2.0, SOFT, "end"))
e.append("</svg>")
pathlib.Path(out).write_text("\n".join(e))
print("wrote", out)
