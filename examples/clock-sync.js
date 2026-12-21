// Clock sync. Patch a Rack clock (one pulse per beat) into CLK and RST.
// The shape changes on every beat and the picture turns once per bar of 4.
shape(() => 3 + Math.floor(beat()()) % 5, () => 0.55 - phase()() * 0.25, 0.02)
  .rotate(() => phase(0.25)() * Math.PI * 2)
  .color(1, () => 1 - phase()(), 0.6)
  .modulateScale(osc(8, 0.1), knob(1, 0, 0.6))
  .out()

// Back to Rack: a short gate at each beat on OUT 1, a 0-10 V ramp per bar on OUT 2
outGate(1, () => (phase()() < 0.1 ? 1 : 0))
outUni(2, phase(0.25))
