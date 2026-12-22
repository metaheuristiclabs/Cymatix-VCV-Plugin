// Metaheuristic Labs · Cymatix: Level Set Algebra
// hydra-arithmetics with Hydra-FCS. Two curves are subtracted, folded with
// abs and fract into level sets, and the loop is taken modulo itself.
// K1 fold count, K2 loop warp, K3 hue walk, K4 trail length
// CV 1 (±5 V) oval pinch, CV 2 circle drift, CV 3 modulus
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')
await loadScript('hydra-arithmetics.js')

const field = () => iCassOval(0.05, 1, bi(1, 0.7, 1.2).lag(0.1), 0.8)
  .sub(iCircle(uni(2, 0, 0.3).lag(0.1)))
  .abs().mult(knob(1, 1, 8)).fract()

src(o0)
  .modulateRotate(field(), knob(2, 0, 0.2))
  .mod(uni(3, 0.4, 1).lag(0.1))
  .hue(knob(3, 0, 0.03))
  .blend(field().step(0.5).color(0.5, 0.9, 0.4), knob(4, 0.4, 0.04))
  .max(solid(0, 0, 0, 1))   // keep alpha at 1, since the arithmetic touches it too
  .out()

outUni(1, () => average('g'))
outUni(2, () => pixel(0.5, 0.5))
