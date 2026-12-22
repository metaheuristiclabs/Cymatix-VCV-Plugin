#!/usr/bin/env python3
"""Writes res/Cymatix.svg, the 12HP control section of the Cymatix panel.

The layout numbers match src/Cymatix.cpp. Labels are not in the SVG because
Rack ignores <text>; the module draws them in Figtree at runtime.
The style follows Signal Function Set panels (black plates, thin rules,
no screws) in a darker matte gray.
"""
import sys, pathlib, re

HP = 5.08
W, H = 12 * HP, 128.5
RULE_W = 0.169
THEMES = {
    # name: (face, plate, rule, top band, bottom band, logo ink, file suffix)
    "dark": ("#2A2A2D", "#121214", "#4E4E56", "#2E2E32", "#252528", "white", ""),
    "light": ("#DEDEE1", "#C9C9CE", "#A0A0A8", "#E4E4E7", "#D6D6DA", "#1C1C1F", "-light"),
}
COLS = [9.525, 23.495, 37.465, 51.435]
PLATE_Y0, PLATE_Y1 = 89.5, 118.5

def rect(x, y, w, h, fill, rx=0):
    return f'<rect x="{x:.3f}" y="{y:.3f}" width="{w:.3f}" height="{h:.3f}" rx="{rx}" fill="{fill}"/>'

def hline(y, x0=HP, x1=W - HP):
    return f'<path d="M{x0:.3f} {y:.3f}H{x1:.3f}" stroke="{RULE}" stroke-width="{RULE_W}" fill="none"/>'

def build(theme):
    global RULE
    FACE, PLATE, RULE, TOP, BOTTOM, LOGO_INK, SUFFIX = THEMES[theme]
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.2f}mm" height="{H}mm" viewBox="0 0 {W:.2f} {H}">',
        rect(0, 0, W, H, FACE),
        # faint top and bottom bands, the way a matte powder-coat catches light
        rect(0, 0, W, 0.6, TOP),
        rect(0, H - 0.6, W, 0.6, BOTTOM),
        hline(31.0),
        hline(64.0),
        # vertical rule between the clock jacks and the OPEN button
        f'<path d="M{(COLS[1]+COLS[2])/2 - 2.0:.3f} 67.0V80.0" stroke="{RULE}" stroke-width="{RULE_W}" fill="none"/>',
        hline(84.0),
        # output plate
        rect(2.54, PLATE_Y0, W - 2 * 2.54, PLATE_Y1 - PLATE_Y0, PLATE, 1.35),
    ]

    # Metaheuristic Labs logo, centered at the foot below the output plate. res/mhlabs-logo.svg is
    # the Affinity export with its text turned into outlines (tools/logo_text_to_paths.py)
    # and cropped to the logo.
    LOGO_H, LOGO_CY = 4.6, (PLATE_Y1 + H) / 2
    logo = (pathlib.Path(__file__).resolve().parent.parent / "res" / "mhlabs-logo.svg").read_text(encoding="utf-8")
    vx, vy, vw, vh = (float(v) for v in re.search(r'viewBox="([^"]+)"', logo).group(1).split())
    inner = logo[logo.index("<g"):logo.rindex("</svg>")].replace("white", LOGO_INK)
    s = LOGO_H / vh
    x0, y0 = (W - vw * s) / 2, LOGO_CY - LOGO_H / 2
    parts.append(f'<g id="BrandLogo" transform="translate({x0:.3f} {y0:.3f}) scale({s:.6f}) translate({-vx:.3f} {-vy:.3f})">{inner}</g>')
    parts.append("</svg>")
    out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "res/Cymatix.svg")
    out = out.with_name(out.stem + SUFFIX + ".svg")
    out.write_text("\n".join(parts) + "\n")
    print("wrote", out)

    # Scenes expander, 10 HP: pads and name screen are drawn by the module.
    SW = 10 * HP
    sx0 = (SW - vw * s) / 2
    scenes = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{SW:.2f}mm" height="{H}mm" viewBox="0 0 {SW:.2f} {H}">',
        rect(0, 0, SW, H, FACE),
        rect(0, 0, SW, 0.6, TOP),
        rect(0, H - 0.6, SW, 0.6, BOTTOM),
        hline(67.0, HP, SW - HP),
        hline(84.0, HP, SW - HP),
        rect(2.54, PLATE_Y0, SW - 2 * 2.54, PLATE_Y1 - PLATE_Y0, PLATE, 1.35),
        f'<g id="BrandLogo" transform="translate({sx0:.3f} {y0:.3f}) scale({s:.6f}) translate({-vx:.3f} {-vy:.3f})">{inner}</g>',
        "</svg>",
    ]
    # the logo alone, at panel size, for the Editor expander whose face is drawn in code
    lw, lh = vw * s, LOGO_H
    logo_only = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{lw:.3f}mm" height="{lh:.3f}mm" viewBox="0 0 {lw:.3f} {lh:.3f}">',
        f'<g transform="scale({s:.6f}) translate({-vx:.3f} {-vy:.3f})">{inner}</g>',
        "</svg>",
    ]
    (out.parent / ("Editor-logo" + SUFFIX + ".svg")).write_text("\n".join(logo_only) + "\n")
    sout = out.parent / ("Scenes" + SUFFIX + ".svg")
    sout.write_text("\n".join(scenes) + "\n")
    print("wrote", sout)

for theme in THEMES:
    build(theme)
