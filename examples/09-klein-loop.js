// Metaheuristic Labs · Hydra: Klein Loop
// Hydra-FCS. A Klein bottle mapped to RGB and cut into level sets by the
// implicit sphere. The bottle's own colors steer the feedback.
// K1 drift, K2 steer amount, K3 color push, K4 trail length
// CV 1 bottle twist, CV 2 (±5 V) zoom per pass, CV 3 level shift
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const klein = () => pKleinBottle(knob(1, 0, 0.2), uni(1, 0.5, 2.5).lag(0.1))
const levels = () => klein().iSphere().thresh(uni(3, 0.2, 0.8).lag(0.1), 0.05)

src(o0)
  .modulate(klein(), knob(2, 0, 0.03))
  .scale(bi(2, 0.98, 1.02).lag(0.1))
  .saturate(1.02)
  .hue(knob(3, 0, 0.03))
  .blend(levels().mult(klein()), knob(4, 0.35, 0.03))
  .out()

outUni(1, () => average('l'))
outUni(2, () => average('g'))
