// Gemensamt för proven: kontroller, wav-filer och filläsning.
#pragma once
#include "../src/bas.h"
#include <cstdio>
#include <string>
#include <vector>

static int s_fel = 0;
inline void krav(bool ok, const char *vad, const char *fmt = "", double a = 0, double b = 0) {
	char t[160];
	std::snprintf(t, sizeof t, fmt, a, b);
	std::printf("%s %s  %s\n", ok ? "  ok " : "  FEL", vad, t);
	if (!ok) {
		s_fel++;
	}
}
inline std::vector<uint8_t> las_fil(const std::string &p) {
	std::vector<uint8_t> d;
	if (FILE *f = std::fopen(p.c_str(), "rb")) {
		std::fseek(f, 0, SEEK_END);
		d.resize((size_t)std::ftell(f));
		std::fseek(f, 0, SEEK_SET);
		d.resize(std::fread(d.data(), 1, d.size(), f));
		std::fclose(f);
	}
	return d;
}
inline void skriv_wav(const std::string &p, const std::vector<float> &x) { // stereo, 48 kHz, 16 bit
	FILE *f = std::fopen(p.c_str(), "wb");
	if (!f) {
		return;
	}
	uint32_t n = (uint32_t)x.size() * 2, h[11] = { 0x46464952u, n + 36, 0x45564157u, 0x20746d66u, 16, 1u | (2u << 16), 48000, 192000, 4u | (16u << 16), 0x61746164u, n };
	std::fwrite(h, 4, 11, f);
	for (float v : x) {
		int16_t s = (int16_t)(jakt::klamp(v, -1.f, 1.f) * 32767.f);
		std::fwrite(&s, 2, 1, f);
	}
	std::fclose(f);
}
inline float topp(const std::vector<float> &x, size_t a = 0, size_t b = (size_t)-1) {
	float t = 0;
	for (size_t i = a * 2; i < std::min(x.size(), b == (size_t)-1 ? b : b * 2); i++) {
		t = std::max(t, std::fabs(x[i]));
	}
	return t;
}
inline float effekt(const std::vector<float> &x, size_t a, size_t b) {
	double s = 0;
	for (size_t i = a * 2; i < b * 2 && i < x.size(); i++) {
		s += (double)x[i] * x[i];
	}
	return (float)std::sqrt(s / std::max<size_t>(1, (b - a) * 2));
}
inline bool friskt(const std::vector<float> &x) {
	for (float v : x) {
		if (!std::isfinite(v)) {
			return false;
		}
	}
	return true;
}
inline float dbv(float v) { return 20.f * std::log10(std::max(v, 1e-9f)); }
