#!/usr/bin/env python3
"""SVG mock-up of the Cymatix Editor expander (24 HP), from the layout in
src/Editor.cpp. usage: render_editor_preview.py <plugin-dir> <out.svg> [code.js]"""
import sys, os, pathlib, html
plugin, out = pathlib.Path(sys.argv[1]), sys.argv[2]
code = pathlib.Path(sys.argv[3]).read_text() if len(sys.argv) > 3 else "osc(10).out()"
LIGHT = os.environ.get("THEME") == "light"
HP, H = 5.08, 128.5
W = int(os.environ.get("HPW", "24")) * HP
FACE, INK, SOFT, RULE, PLATE = ("#DEDEE1", "#1C1C1F", "#62626A", "#A0A0A8", "#C9C9CE") if LIGHT else ("#2A2A2D", "#E6E6EA", "#8C8C96", "#4E4E56", "#121214")
fonts = (plugin / "res" / "fonts").as_uri()
inset = HP * 0.6
def text(x, y, s, size=2.0, color=INK, anchor="start", weight=400, family="Fig"):
    return f'<text x="{x:.3f}" y="{y:.3f}" font-size="{size}" fill="{color}" text-anchor="{anchor}" font-weight="{weight}" font-family="{family}" xml:space="preserve">{html.escape(s)}</text>'
e = [f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W*6:.0f}" height="{H*6:.0f}" viewBox="0 0 {W} {H}">
<style>
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-Regular.ttf); font-weight: 400; }}
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-SemiBold.ttf); font-weight: 600; }}
@font-face {{ font-family: Fig; src: url({fonts}/Figtree-ExtraBold.ttf); font-weight: 800; }}
</style>
<rect width="{W}" height="{H}" fill="{FACE}"/>''']
e.append(text(HP, 8.55, "EDITOR", 2.71, INK, "start", 800))
e.append(text(W - HP, 8.55, "Ctrl+Enter runs", 2.0, SOFT, "end"))
e.append(f'<rect x="{inset}" y="12" width="{W-2*inset}" height="97" rx="1.27" fill="#0B0B0D"/>')
for i, line in enumerate(code.splitlines()[:22]):
    e.append(text(inset + 1.0, 12 + 1.7 + 3.2 + i * 4.2, line[:58], 3.0, "#E6E6EA", "start", 400, "monospace"))
e.append(text(inset, 114, "ran all", 2.0, SOFT))
for x, w, l in [(inset, 14, "RUN"), (inset + 16, 18, "REVERT")]:
    e.append(f'<rect x="{x}" y="117" width="{w}" height="6" rx="1.35" fill="{PLATE}" stroke="{RULE}" stroke-width="0.169"/>')
    e.append(text(x + w / 2, 120.8, l, 2.0, INK, "middle", 600))
logo = (plugin / "res" / ("Editor-logo-light.svg" if LIGHT else "Editor-logo.svg"))
import re
lw = float(re.search(r'width="([\d.]+)mm"', logo.read_text()).group(1))
e.append(f'<image href="{logo.as_uri()}" x="{W * 0.75 - lw / 2:.3f}" y="{120 - 2.3:.3f}" width="{lw:.3f}" height="4.6"/>')
e.append("</svg>")
pathlib.Path(out).write_text("\n".join(e))
print("wrote", out)
