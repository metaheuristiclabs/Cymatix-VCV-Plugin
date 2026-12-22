// Metaheuristic Labs · Cymatix: Modular Arithmetic
// hydra-arithmetics (hyper-hydra). Stripes taken modulo a curved gradient,
// minus the last frame, folded with abs, so edges hold and re-cut each pass.
// K1 stripe count, K2 feedback depth, K3 hue walk, K4 trail length
// CV 1 (±5 V) stripe scroll, CV 2 modulus curve, CV 3 (±5 V) spin per pass
await loadScript('hydra-arithmetics.js')

osc(knob(1, 4, 30), bi(1, -0.1, 0.1).lag(0.1), 1.6)
  .mod(gradient().asin().cos().mult(uni(2, 0.5, 2).lag(0.1)).add(0.05))
  .sub(src(o0).rotate(bi(3, -0.03, 0.03).lag(0.1)).scale(1.01), knob(2, 0.3, 1))
  .abs()
  .hue(knob(3, 0, 0.1))
  .blend(o0, knob(4, 0.1, 0.9))
  .max(solid(0, 0, 0, 1))   // keep alpha at 1, since the arithmetic touches it too
  .out()

outUni(1, () => average('l'))
outGate(2, () => pixel(0.5, 0.5) > 0.5)
