// Metaheuristic Labs · Cymatix: Four Curves
// K1 presets: 1 elliptic curve, 2 Cassini ovals, 3 folium of Descartes, 4 three-fold quartic
setFunction({
  name: 'curves', type: 'src',
  inputs: [
    { type: 'float', name: 'preset', default: 0 },
    { type: 'float', name: 'a', default: -1 },
    { type: 'float', name: 'b', default: 0.5 },
    { type: 'float', name: 'span', default: 3 },
    { type: 'float', name: 'bands', default: 6 }
  ],
  glsl: `
    vec2 p = (_st - 0.5) * span;
    float x = p.x; float y = p.y;
    float r2 = x * x + y * y;
    float k = floor(preset);
    float f; vec3 tint;
    if (k < 1.0) {        // elliptic curve
      f = y * y - x * x * x - a * x - b;
      tint = vec3(0.6, 0.8, 1.0);
    } else if (k < 2.0) { // Cassini ovals, pinch to a lemniscate
      f = r2 * r2 - 2.0 * a * (x * x - y * y) - b;
      tint = vec3(1.0, 0.55, 0.3);
    } else if (k < 3.0) { // folium of Descartes
      f = x * x * x + y * y * y - 3.0 * a * x * y - b;
      tint = vec3(0.5, 1.0, 0.6);
    } else {              // three-fold quartic
      f = r2 * r2 - a * (x * x * x - 3.0 * x * y * y) - b;
      tint = vec3(0.9, 0.5, 1.0);
    }
    float contour = smoothstep(0.12, 0.0, abs(fract(f * bands) - 0.5));
    float curve = smoothstep(0.06, 0.0, abs(f));
    float c = contour * 0.5 + curve;
    return vec4(c * tint, 1.0);`
})

const twist = bi(3, -0.3, 0.3).lag(0.1)   // CV 3: feedback rotation
const zoom  = uni(4, 0.96, 1.06).lag(0.1) // CV 4: feedback zoom

curves(
    knob(1, 0, 3.99),          // K1: preset, four curves
    bi(1, -2, 1).lag(0.05),    // CV 1: a
    bi(2, -1, 1).lag(0.05),    // CV 2: b
    uni(6, 1.5, 6),            // CV 6: how far out you see
    knob(2, 1, 16))            // K2: number of contour bands
  .modulate(src(o0).rotate(twist), knob(3, 0, 0.3))              // K3: feedback warp
  .blend(src(o0).scale(zoom).rotate(twist), knob(4, 0.4, 0.97)) // K4: trail length
  .hue(uni(5, 0, 1))                                             // CV 5: hue shift
  .out(o0)

outUni(1, () => average('l'))          // OUT 1: overall brightness
outBi(2, () => pixel(0.5, 0.5), 0, 1)  // OUT 2: center brightness, ±5 V
