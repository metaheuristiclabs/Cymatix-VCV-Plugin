// Metaheuristic Labs · Cymatix: Hypercone
// Hydra-FCS. The README's hypercone: a spiral pushed through a 4D cone whose
// matrix comes from a Mobius strip. The loop turns it through the strip again.
// K1 cone opening, K2 strip twist in the loop, K3 hue walk, K4 trail length
// CV 1 strip width, CV 2 (±5 V) spin per pass, CV 3 spiral drift
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const strip = () => pMobiusStrip(0.05, uni(1, 1, 9).lag(0.1)).pSpiral(iCircle(0.05))
const cone = () => iSpiral(uni(3, 0, 0.5).lag(0.1), 0.5).hpCone(strip(), knob(1, 0.2, 1))

src(o0)
  .modulateRotate(pMobiusStrip(0.05, 3), knob(2, 0, 0.25))
  .rotate(bi(2, -0.03, 0.03).lag(0.1))
  .scale(0.997)
  .hue(knob(3, 0, 0.025))
  .blend(cone().color(0.4, 0.9, 0.8), knob(4, 0.4, 0.04))
  .out()

outUni(1, () => average('g'))
outBi(2, () => pixel(0.5, 0.5), 0, 1)
