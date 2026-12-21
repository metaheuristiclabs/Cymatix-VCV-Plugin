// Metaheuristic Labs · Hydra: Torus Chart
// Hydra-FCS. A parametric torus in RGB, cut into contour lines by the
// explicit circle, then charted inside the loop by the 4D torus matrix.
// K1 drift, K2 chart amount, K3 hue walk, K4 trail length
// CV 1 tube radius, CV 2 (±5 V) spin per pass, CV 3 contour drift
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const torus = () => pTorus(knob(1, 0, 0.2), uni(1, 0.3, 1.1).lag(0.1), 0.55)
const lines = () => torus().eCircle(uni(3, 0, 0.3).lag(0.1), 1.2)
  .thresh(0.5, 0.08).mult(torus())

src(o0)
  .scale(1.01)
  .modulate(src(o0).hpTorus(torus(), 1, 0.4), knob(2, 0, 0.06))
  .rotate(bi(2, -0.03, 0.03).lag(0.1))
  .hue(knob(3, 0, 0.02))
  .blend(lines(), knob(4, 0.4, 0.04))
  .out()

outUni(1, () => average('r'))  // OUT 1: red level
outUni(2, () => average('b'))  // OUT 2: blue level
