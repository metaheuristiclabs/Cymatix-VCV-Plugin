// Metaheuristic Labs · Cymatix: Elliptic Feedback
setFunction({
  name: 'elliptic', type: 'src',
  inputs: [
    { type: 'float', name: 'a', default: -1 },
    { type: 'float', name: 'b', default: 0.5 },
    { type: 'float', name: 'span', default: 3 },
    { type: 'float', name: 'bands', default: 6 }
  ],
  glsl: `
    vec2 p = (_st - 0.5) * span;
    float f = p.y * p.y - p.x * p.x * p.x - a * p.x - b;
    float contour = smoothstep(0.12, 0.0, abs(fract(f * bands) - 0.5));
    float curve = smoothstep(0.06, 0.0, abs(f));
    float c = contour * 0.5 + curve;
    return vec4(c * 0.6, c * 0.8, c, 1.0);`
})

const twist = bi(3, -0.3, 0.3).lag(0.1)   // CV 3: feedback rotation
const zoom  = uni(4, 0.96, 1.06).lag(0.1) // CV 4: feedback zoom

elliptic(
    bi(1, -2, 1).lag(0.05),   // CV 1: a
    bi(2, -1, 1).lag(0.05),   // CV 2: b
    knob(1, 1.5, 6),          // K1: how far out you see
    knob(2, 1, 16))           // K2: number of contour bands
  .modulate(src(o0).rotate(twist), knob(3, 0, 0.3))              // K3: feedback warp
  .blend(src(o0).scale(zoom).rotate(twist), knob(4, 0.4, 0.97)) // K4: trail length
  .hue(uni(5, 0, 1))                                             // CV 5: hue
  .out(o0)

outUni(1, () => average('l'))      // OUT 1: overall brightness
outBi(2, () => pixel(0.5, 0.5), 0, 1)  // OUT 2: center brightness, ±5 V
