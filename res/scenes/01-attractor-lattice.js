// Metaheuristic Labs · Cymatix: Attractor Lattice
// The knobs are second-order: each sets how fast something moves inside the
// feedback loop (fully left holds it still).
// K1 symmetry precession: the fold count drifts between orders and back
// K2 rotation that slows, stops and turns the other way
// K3 zoom breath, at its own rate, so it beats against K2
// K4 sweep of the warp's frequency
// CV 1 symmetry, CV 2 (±5 V) turn, CV 3 zoom, CV 4 (±5 V) warp depth,
// CV 6 (±5 V) stripe drift, CV 7 stripe count, CV 8 trail length
const sym    = uni(1, 3, 12).step(1)
const twist  = bi(2, -0.5, 0.5).lag(0.1)
const zoom   = uni(3, 0.95, 1.08).lag(0.1)
const warp   = bi(4, -0.4, 0.4).lag(0.1)
const stripes = () => patched(7) ? uni(7, 4, 60)() : 20
const trail  = () => patched(8) ? uni(8, 0.5, 0.98)() : 0.85

const precess = lfo(knob(1, 0, 0.12), -1.5, 1.5)          // K1
const turn    = lfo(knob(2, 0, 0.3), -0.18, 0.18, 'tri')  // K2
const breath  = lfo(knob(3, 0, 0.4), 0.965, 1.035)        // K3
const sweep   = lfo(knob(4, 0, 0.2), 2, 24)               // K4

const loop = () => src(o0)
  .rotate(() => twist() + turn())
  .scale(() => zoom() * breath())

osc(stripes, bi(6, -0.2, 0.2), 1)
  .kaleid(() => Math.max(2, sym() + precess()))
  .modulateRotate(osc(sweep, 0), () => warp() + 0.15)
  .modulate(loop(), 0.3)
  .blend(loop(), trail)
  .out(o0)

outUni(1, () => average('l'))      // OUT 1: overall brightness
outUni(2, () => pixel(0.5, 0.5))   // OUT 2: center brightness
