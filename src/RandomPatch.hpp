// Random Cymatix patches, in the spirit of the random button on hydra.ojack.xyz,
// but built the way the example scenes are: a structured seed shape, a
// feedback loop that warps and recolors it, and every moving part wired to
// the knobs and CV inputs. The dice are rolled once, when the patch is made;
// the patch itself has no noise or random values, so Rack's modulators drive
// it. Plain Cymatix only, so it works without the internet.
#pragma once
#include <random>
#include <string>
#include <vector>
#include <cstdio>

namespace randompatch {

inline std::string fmt(const char* f, double a) {
	char buf[64];
	std::snprintf(buf, sizeof(buf), f, a);
	return buf;
}

inline std::string make(uint32_t seed) {
	std::mt19937 rng(seed);
	auto pick = [&](const std::vector<std::string>& v) { return v[std::uniform_int_distribution<size_t>(0, v.size() - 1)(rng)]; };
	auto real = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
	auto num = [&](const char* f, double a, double b) { return fmt(f, real(a, b)); };
	auto chance = [&](double p) { return real(0, 1) < p; };

	// ---- seed: a shape with structure, K1 and CV 1/2 on its main parameters
	int sides = std::vector<int>{3, 4, 5, 6, 8}[std::uniform_int_distribution<int>(0, 4)(rng)];
	std::vector<std::string> seeds = {
		"osc(knob(1, 4, 40), bi(1, -0.1, 0.1).lag(0.1), " + num("%.2f", 0.2, 1.8) + ")",
		"shape(" + std::to_string(sides) + ", knob(1, 0.15, 0.8), 0.01)",
		"shape(" + std::to_string(sides) + ", knob(1, 0.2, 0.7), 0.3).repeat(" + num("%.0f", 2, 6) + ", " + num("%.0f", 2, 6) + ")",
		"gradient(bi(1, -1, 1).lag(0.1)).posterize(knob(1, 2, 12), 1)",
		"osc(knob(1, 6, 60), 0, " + num("%.2f", 0.5, 2) + ").kaleid(" + std::to_string(sides) + ")",
		"shape(" + std::to_string(sides) + ", knob(1, 0.3, 0.9), 0.005).scrollX(bi(1, -0.3, 0.3).lag(0.1)).repeatX(" + num("%.0f", 2, 5) + ")",
	};
	std::string seed1 = pick(seeds);
	if (chance(0.5))
		seed1 += ".kaleid(() => Math.round(uni(2, 2, 10)()))";
	else
		seed1 += ".rotate(bi(2, -3.14, 3.14).lag(0.1))";
	std::string tint = ".color(" + num("%.2f", 0.2, 1) + ", " + num("%.2f", 0.2, 1) + ", " + num("%.2f", 0.2, 1) + ")";
	seed1 += tint;

	// ---- a second structure for the loop to warp through
	std::vector<std::string> fields = {
		"osc(" + num("%.0f", 3, 20) + ", 0, 0).kaleid(" + std::to_string(sides) + ")",
		"shape(" + std::to_string(sides) + ", 0.5, 0.4).repeat(" + num("%.0f", 2, 5) + ", " + num("%.0f", 2, 5) + ")",
		"gradient(0).kaleid(" + num("%.0f", 3, 9) + ")",
		"osc(" + num("%.0f", 2, 12) + ", 0, " + num("%.2f", 0, 1.5) + ").rotate(" + num("%.2f", 0, 3.14) + ")",
		"src(o0).scale(" + num("%.2f", 0.5, 0.9) + ")",
	};
	std::string field = pick(fields);

	// ---- the feedback loop: geometry from the field, then color and intensity
	std::vector<std::string> warps = {
		".modulateRotate(" + field + ", knob(2, 0, 0.4))",
		".modulateScale(" + field + ", knob(2, -0.1, 0.1))",
		".modulate(" + field + ", knob(2, 0, 0.05))",
		".modulatePixelate(" + field + ", knob(2, 512, 32), 64)",
	};
	std::string loop = "src(o0)\n  " + pick(warps);
	if (chance(0.6))
		loop += "\n  .scale(uni(4, 0.97, 1.03).lag(0.1))";
	if (chance(0.6))
		loop += "\n  .rotate(bi(3, -0.03, 0.03).lag(0.1))";
	std::vector<std::string> colors = {
		".hue(knob(3, 0, 0.04))",
		".colorama(knob(3, 0, 0.02))",
		".saturate(knob(3, 0.95, 1.05)).hue(0.003)",
		".contrast(knob(3, 0.98, 1.04)).hue(0.005)",
	};
	loop += "\n  " + pick(colors);

	// bounded mix with the seed so the picture settles into a structure
	std::string mix = pick({
		"\n  .blend(" + seed1 + ", knob(4, 0.4, 0.03))",
		"\n  .layer(" + seed1 + ".luma(0.4, 0.1))\n  .blend(o0, knob(4, 0.1, 0.9))",
		"\n  .diff(" + seed1 + ")\n  .blend(o0, knob(4, 0.1, 0.9))",
	});

	char id[16];
	std::snprintf(id, sizeof(id), "%04u", seed % 10000);
	std::string code;
	code += std::string("// Metaheuristic Labs · Cymatix: Random ") + id + "\n";
	code += "// Made by Randomize. K1 shape, K2 warp, K3 color per pass, K4 trail length\n";
	code += "// CV 1 (±5 V) shape offset, CV 2 turns or folds, CV 3 (±5 V) spin, CV 4 zoom\n";
	code += loop + mix + "\n  .out()\n\n";
	code += "outUni(1, () => average('l'))          // OUT 1: brightness\n";
	code += "outBi(2, () => pixel(0.5, 0.5), 0, 1)  // OUT 2: center brightness, ±5 V\n";
	return code;
}

} // namespace randompatch
