// Metaheuristic Labs · Cymatix: Cassini Feedback
// Hydra-FCS. Banded sextic level sets feed a loop that Cassini ovals twist.
// K1 drift, K2 oval twist in the loop, K3 hue walk per pass, K4 trail length
// CV 1 sextic size, CV 2 (±5 V) oval pinch, CV 3 (±5 V) ring push, CV 4 zoom per pass
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const rings = () => iSextic(knob(1, 0, 0.3), 0.15, uni(1, 0.4, 1.6).lag(0.1))
const oval = () => iCassOval(0.05, 1.5, bi(2, 0.7, 1.25).lag(0.1), 0.85)

src(o0)
  .modulateRotate(oval(), knob(2, 0, 0.3))
  .modulateScale(rings(), bi(3, -0.06, 0.06).lag(0.1))
  .scale(uni(4, 0.985, 1.025).lag(0.1))
  .hue(knob(3, 0, 0.03))
  .blend(rings().thresh(0.55, 0.06).color(0.3, 0.8, 1), knob(4, 0.35, 0.03))
  .out()

outUni(1, () => average('l'))          // OUT 1: brightness
outBi(2, () => pixel(0.5, 0.5), 0, 1)  // OUT 2: center brightness, ±5 V
