// Metaheuristic Labs · Cymatix: Devil's Curve
// Hydra-FCS. The devil's curve, wrapped into bands, scales the loop from
// inside, and the bands key the color of each pass.
// K1 band width, K2 scale push, K3 hue walk, K4 trail length
// CV 1 (±5 V) curve k, CV 2 (±5 V) curve a, CV 3 band drift
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const devil = () => iDevil(uni(3, 0, 0.5).lag(0.1), knob(1, 0.5, 6), bi(1, -2, 2).lag(0.1), bi(2, 1, 5).lag(0.1))
const bands = () => devil().color(0.25, 0.25, 0.25)

src(o0)
  .modulateScale(bands(), knob(2, -0.08, 0.08))
  .scale(1.004)
  .hue(knob(3, 0, 0.03))
  .luma(0.04, 0.02)
  .blend(bands().thresh(0.5, 0.05).color(0.95, 0.2, 0.55), knob(4, 0.35, 0.03))
  .out()

outUni(1, () => average('r'))
outUni(2, () => pixel(0.25, 0.5))
