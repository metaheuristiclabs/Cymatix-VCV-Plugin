// Metaheuristic Labs · Hydra: Attractor Lattice
const sym   = uni(1, 3, 12).step(1)       // CV 1: symmetry order, 3 to 12 fold
const twist = bi(2, -0.5, 0.5).lag(0.1)   // CV 2: feedback rotation
const zoom  = uni(3, 0.95, 1.08).lag(0.1) // CV 3: feedback zoom in or out
const warp  = bi(4, -0.4, 0.4).lag(0.1)   // CV 4: rotational warp depth

osc(knob(1, 4, 60), bi(6, -0.2, 0.2), knob(2, 0, 2)) // K1 stripes, CV 6 drift, K2 color
  .kaleid(sym)
  .modulateRotate(osc(uni(5, 1, 20), 0), warp)        // CV 5: warp frequency
  .modulate(src(o0).rotate(twist).scale(zoom), knob(3, 0, 0.6)) // K3: feedback bend
  .blend(src(o0).scale(zoom).rotate(twist), knob(4, 0.5, 0.98)) // K4: trail length
  .out(o0)

outUni(1, () => average('l'))      // OUT 1: overall brightness
outUni(2, () => pixel(0.5, 0.5))   // OUT 2: center brightness
