#!/usr/bin/env python3
"""Draws a Davies 1900H style knob (fluted black cap, skirt, white line) in
three layers, like Rack's own knobs:
  res/knob/Davies_bg.svg  static: skirt
  res/knob/Davies.svg     turns: fluted cap and indicator line
  res/knob/Davies_fg.svg  static: soft highlight on the cap
Original drawing for this plugin. Sizes in mm.
"""
import math, pathlib, sys

out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "res/knob")
out.mkdir(parents=True, exist_ok=True)
D = 11.6            # skirt diameter
C = D / 2
R_SKIRT = C - 0.1
R_FLUTE_OUT, R_FLUTE_IN = 4.45, 3.85   # grip ridges
R_TOP = 3.25        # flat top face
FLUTES = 18

def svg(body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{D}mm" height="{D}mm" viewBox="0 0 {D} {D}">\n'
            f'{body}\n</svg>\n')

# Skirt: smooth dark ring with a soft lip.
bg = svg(f'''<defs><radialGradient id="sk" cx="{C}" cy="{C}" r="{R_SKIRT}" gradientUnits="userSpaceOnUse">
<stop offset="0.72" stop-color="#1C1C1F"/><stop offset="1" stop-color="#0E0E10"/></radialGradient></defs>
<circle cx="{C}" cy="{C}" r="{R_SKIRT}" fill="url(#sk)" stroke="#080809" stroke-width="0.18"/>
<circle cx="{C}" cy="{C}" r="{R_SKIRT - 0.35}" fill="none" stroke="#26262A" stroke-width="0.12"/>
<circle cx="{C}" cy="{C}" r="4.6" fill="#0C0C0D"/>''')

# Cap: scalloped grip, flat top, and the white line running out over the skirt.
pts = []
for i in range(FLUTES):
    a0 = 2 * math.pi * i / FLUTES
    a1 = 2 * math.pi * (i + 0.5) / FLUTES
    a2 = 2 * math.pi * (i + 1) / FLUTES
    p0 = (C + R_FLUTE_IN * math.cos(a0), C + R_FLUTE_IN * math.sin(a0))
    cpt = (C + (R_FLUTE_OUT + 0.18) * math.cos(a1), C + (R_FLUTE_OUT + 0.18) * math.sin(a1))
    p2 = (C + R_FLUTE_IN * math.cos(a2), C + R_FLUTE_IN * math.sin(a2))
    if i == 0:
        pts.append(f'M{p0[0]:.3f} {p0[1]:.3f}')
    pts.append(f'Q{cpt[0]:.3f} {cpt[1]:.3f} {p2[0]:.3f} {p2[1]:.3f}')
pts.append('Z')
line_w = 0.42
cap = svg(f'''<path d="{''.join(pts)}" fill="#323236" stroke="#050506" stroke-width="0.22"/>
<circle cx="{C}" cy="{C}" r="{R_TOP + 0.3}" fill="#0F0F11"/>
<circle cx="{C}" cy="{C}" r="{R_TOP}" fill="#1E1E21"/>
<rect x="{C - line_w/2:.3f}" y="{C - R_SKIRT + 0.15:.3f}" width="{line_w}" height="{R_SKIRT - 0.75:.3f}" rx="{line_w/2}" fill="#F2F2F4"/>''')

# Highlight: light from the top left, the way a satin cap catches it.
fg = svg(f'''<defs><radialGradient id="hl" cx="{C - 1.3}" cy="{C - 1.5}" r="{R_TOP + 0.6}" gradientUnits="userSpaceOnUse">
<stop offset="0" stop-color="#FFFFFF" stop-opacity="0.13"/><stop offset="1" stop-color="#FFFFFF" stop-opacity="0"/></radialGradient></defs>
<circle cx="{C}" cy="{C}" r="{R_TOP}" fill="url(#hl)"/>''')

(out / "Davies_bg.svg").write_text(bg)
(out / "Davies.svg").write_text(cap)
(out / "Davies_fg.svg").write_text(fg)
print("wrote", out)
