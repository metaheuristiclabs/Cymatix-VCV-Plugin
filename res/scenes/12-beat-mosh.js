// Metaheuristic Labs · Cymatix: Beat Mosh
// hydra-datamosh with Hydra-FCS. A lattice is moshed and reset on every beat
// from CLK, then twisted through a hypotrochoid in the loop.
// K1 lattice size, K2 hypotrochoid amount, K3 hue walk, K4 trail length
// CV 1 mosh amount, CV 2 (±5 V) rotation per pass; patch a clock into CLK
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const m = await mosh(h => h.shape(4, 0.3, 0.02).repeat(knob(1, 2, 8), knob(1, 2, 8))
  .rotate(() => time * 0.1).color(0.9, 0.9, 1).out(),
  { speed: uni(1, 1, 10), key: () => phase()() < 0.15 })

src(o0)
  .modulate(src(o0).pHypotrochoid(src(m), 1, 2.2, 0.6), knob(2, 0, 0.04))
  .rotate(bi(2, -0.02, 0.02).lag(0.1))
  .hue(knob(3, 0, 0.02))
  .blend(src(m), knob(4, 0.6, 0.05))
  .out()

outGate(1, () => phase()() < 0.15)  // OUT 1: gate on each reset
outUni(2, () => average('l'))
