// Metaheuristic Labs · Cymatix: Klein Loop
// Hydra-FCS. A Klein bottle mapped to RGB and cut into level sets by the
// implicit sphere. The bottle's own colors steer the feedback.
// The knobs are second-order: each sets how fast something moves inside the
// feedback loop (fully left holds it still).
// K1 the steer pushes, fades and pulls back the other way
// K2 one swell of zoom and hue together: zooming in warms, zooming out cools
// K3 the contour level travels across the bottle and back
// K4 a rotation whose own speed rises and falls, so it drifts, rushes and turns back
// CV 1 bottle twist, CV 2 (±5 V) zoom per pass, CV 3 level shift, CV 4 trail length
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const klein = () => pKleinBottle(0.05, uni(1, 0.5, 2.5).lag(0.1))

const steer  = lfo(knob(1, 0, 0.3), -0.04, 0.04)               // K1
const swell  = lfo(knob(2, 0, 0.3), -1, 1)                     // K2
const level  = lfo(knob(3, 0, 0.2), -0.25, 0.25, 'tri')        // K3
const spinHz = lfo(knob(4, 0, 0.1), -0.3, 0.3)                 // K4 sets the speed of this speed
const spin   = lfo(spinHz, -0.05, 0.05)
const trail  = () => patched(4) ? uni(4, 0.35, 0.03)() : 0.1

const levels = () => klein().iSphere()
  .thresh(() => Math.min(0.95, Math.max(0.05, uni(3, 0.2, 0.8)() + level())), 0.05)

src(o0)
  .modulate(klein(), steer)
  .rotate(spin)
  .scale(() => bi(2, 0.98, 1.02)() * (1 + 0.015 * swell()))
  .hue(() => 0.012 * swell())
  .saturate(1.02)
  .blend(levels().mult(klein()), trail)
  .out()

outUni(1, () => average('l'))
outUni(2, () => average('g'))
