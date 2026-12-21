// The picture as a CV source: four points read across the middle of the
// output become four voltages, so the image plays your Rack patch.
voronoi(uni(1, 2, 20), knob(1, 0, 2), 0.3)
  .modulate(osc(4, 0.05), bi(2, 0, 0.5))
  .out()

outUni(1, () => pixel(0.2, 0.5))
outUni(2, () => pixel(0.4, 0.5))
outUni(3, () => pixel(0.6, 0.5))
outUni(4, () => average())
