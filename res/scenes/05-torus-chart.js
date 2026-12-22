// Metaheuristic Labs · Cymatix: Torus Chart
// Hydra-FCS. A parametric torus in RGB, cut into contour lines by the
// explicit circle, then charted inside the loop by the 4D torus matrix.
// The knobs are second-order: each sets how fast something moves inside the
// feedback loop (fully left holds it still).
// K1 two loops turning against each other; their angle beats at this rate
// K2 hue cycle on the bright contours only, as they enter the loop
// K3 swing between straight and polar warping (the torus chart and a twist)
// K4 how fast the zoom breath itself speeds up and slows down
// CV 1 tube radius, CV 2 (±5 V) spin per pass, CV 3 contour drift, CV 4 trail length
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const torus = () => pTorus(0.05, uni(1, 0.3, 1.1).lag(0.1), 0.55)

const beat   = lfo(knob(1, 0, 0.3), -0.05, 0.05)            // K1
const glow   = lfo(knob(2, 0, 0.3), 0, 1)                   // K2
const flat   = lfo(knob(3, 0, 0.3), 0, 0.08)                // K3, straight warp
const polar  = lfo(knob(3, 0, 0.3), 0, 0.4, 'sine', 0.5)    // K3, polar twist, half a turn apart
const pace   = lfo(knob(4, 0, 0.1), 0.02, 0.5)              // K4 sets the speed of this speed
const breath = lfo(pace, 0.988, 1.022)
const trail  = () => patched(4) ? uni(4, 0.4, 0.03)() : 0.12

const lines = () => torus().eCircle(uni(3, 0, 0.3).lag(0.1), 1.2)
  .thresh(0.5, 0.08).mult(torus()).hue(glow)

src(o0)
  .scale(breath)
  .modulate(src(o0).hpTorus(torus(), 1, 0.4), flat)
  .modulateRotate(torus(), polar)
  .rotate(() => bi(2, -0.03, 0.03)() + beat())
  .blend(src(o0).rotate(() => -beat()).scale(breath), 0.5)
  .blend(lines(), trail)
  .out()

outUni(1, () => average('r'))  // OUT 1: red level
outUni(2, () => average('b'))  // OUT 2: blue level
