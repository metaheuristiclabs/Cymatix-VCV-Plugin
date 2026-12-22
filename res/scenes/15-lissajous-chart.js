// Metaheuristic Labs · Cymatix: Lissajous Chart
// Hydra-FCS. Circle level sets are fed through a Lissajous coordinate map
// inside the loop, so the picture is redrawn along the figure each pass.
// K1 x ratio, K2 chart amount, K3 hue walk, K4 trail length
// CV 1 (±5 V) phase, CV 2 ring drift, CV 3 (±5 V) spin per pass
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const rings = () => iCircle(uni(2, 0, 0.3).lag(0.1))

src(o0)
  .modulate(src(o0).pLissajous(rings(), knob(1, 1, 5), 1, 1, bi(1, 0, 3.14).lag(0.1)), knob(2, 0, 0.05))
  .rotate(bi(3, -0.03, 0.03).lag(0.1))
  .scale(0.998)
  .hue(knob(3, 0, 0.03))
  .blend(rings().thresh(0.5, 0.05).color(1, 0.8, 0.3), knob(4, 0.35, 0.03))
  .out()

outUni(1, () => average('l'))
outBi(2, () => pixel(0.5, 0.5), 0, 1)
