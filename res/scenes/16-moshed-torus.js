// Metaheuristic Labs · Cymatix: Moshed Torus
// hydra-datamosh with Hydra-FCS. A parametric torus is moshed, then its
// colors drive a 4D torus matrix that bends the loop.
// K1 torus drift, K2 matrix amount, K3 hue walk, K4 trail length
// CV 1 mosh amount, CV 2 gate: clean frame, CV 3 tube radius
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const m = await mosh(h => h.pTorus(knob(1, 0, 0.2), uni(3, 0.3, 1).lag(0.1), 0.55).out(),
  { speed: uni(1, 1, 8), key: gate(2) })

src(o0)
  .modulate(src(o0).hpTorus(src(m), 1, 0.4), knob(2, 0, 0.04))
  .scale(1.002)
  .hue(knob(3, 0, 0.02))
  .blend(src(m), knob(4, 0.5, 0.05))
  .out()

outUni(1, () => average('b'))
outUni(2, () => average('l'))
