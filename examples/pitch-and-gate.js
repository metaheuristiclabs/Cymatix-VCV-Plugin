// A V/OCT pitch in CV 1 sets the stripe count, so the picture follows the melody.
// A gate or envelope in CV 2 lights it up. Make .lag() once, outside the arrow function.
const light = gate(2).lag(0.08)

osc(voct(1, 8), 0.05, 1)
  .color(1, 0.4, 0.8)
  .mult(solid(0, 0, 0), () => 1 - light())
  .out()
