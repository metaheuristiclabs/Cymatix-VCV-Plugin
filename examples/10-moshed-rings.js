// Metaheuristic Labs · Cymatix: Moshed Rings
// hydra-datamosh with Hydra-FCS. Circle level sets are video-encoded and
// their motion is replayed over and over; the result is bent back by rings.
// K1 ring drift, K2 ring warp in the loop, K3 hue walk, K4 trail length
// CV 1 mosh amount (1 to 8 repeats), CV 2 gate: clean frame, CV 3 (±5 V) spin
await loadScript('https://cdn.jsdelivr.net/gh/ymaltsman/Hydra-FCS@ed578e208bc1d285646fd2e616bce4ba6a8ac176/HydraFCS.js')

const m = await mosh(h => h.iCircle(knob(1, 0, 0.3)).thresh(0.5, 0.1)
  .color(0.2, 0.7, 1).rotate(0, 0.05).out(),
  { speed: uni(1, 1, 8), key: gate(2) })

src(o0)
  .modulateScale(iCircle(0.05), knob(2, 0, 0.1))
  .rotate(bi(3, -0.03, 0.03).lag(0.1))
  .hue(knob(3, 0, 0.02))
  .blend(src(m), knob(4, 0.6, 0.06))
  .out()

outUni(1, () => average('l'))
