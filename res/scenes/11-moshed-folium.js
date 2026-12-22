// Metaheuristic Labs · Cymatix: Moshed Folium
// hydra-datamosh with Hydra-FCS. The folium of Descartes is moshed, then
// fed back through a cardioid map so the smear follows the curve.
// K1 folium drift, K2 cardioid amount, K3 color cycle, K4 trail length
// CV 1 mosh amount, CV 2 gate: clean frame, CV 3 (±5 V) cardioid shape
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const m = await mosh(h => h.iDFolium(knob(1, 0, 0.3), 3).thresh(0.3, 0.05)
  .color(1, 0.5, 0.2).modulateRotate(h.osc(4, 0.02), 0.2).out(),
  { speed: uni(1, 1, 8), key: gate(2) })

src(o0)
  .modulate(src(o0).pCardioid(src(m), bi(3, 0.2, 0.6).lag(0.1), 2), knob(2, 0, 0.05))
  .scale(1.003)
  .colorama(knob(3, 0, 0.015))
  .blend(src(m), knob(4, 0.5, 0.05))
  .out()

outUni(1, () => average('r'))
