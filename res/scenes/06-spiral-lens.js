// Metaheuristic Labs · Cymatix: Spiral Lens
// Hydra-FCS. A logarithmic spiral is the seed; a Fermat spiral field bends
// the feedback, so arms fold back over themselves instead of smearing.
// K1 spiral pitch, K2 lens strength, K3 color cycle, K4 trail length
// CV 1 (±5 V) turn per pass, CV 2 spiral drift, CV 3 lens shape
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const arms = () => iSpiral(uni(2, 0, 0.4).lag(0.1), 0.25, knob(1, 0.2, 1.4))
const lens = () => iFermatSpiral(0.1, uni(3, 0.2, 1.2).lag(0.1), 1)

src(o0)
  .modulate(lens(), knob(2, 0, 0.04))
  .rotate(bi(1, -0.04, 0.04).lag(0.1))
  .scale(0.995)
  .colorama(knob(3, 0, 0.02))
  .blend(arms().thresh(0.5, 0.1).color(1, 0.55, 0.25), knob(4, 0.3, 0.03))
  .out()

outUni(1, () => average('l'))           // OUT 1: brightness
outGate(2, () => pixel(0.5, 0.5) > 0.5) // OUT 2: gate when the center lights
