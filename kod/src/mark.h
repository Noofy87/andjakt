// Vingslag – våtmarkens form. Samma mått används av bilden, hunden, fåglarna och skotten.
// Spelaren står i origo på en brygga med golvet på y = 0. Vattnet ligger åt -z.
#pragma once
#include "bas.h"

namespace jakt {

constexpr float VATTEN_Y = -.52f;
constexpr float GOLV_RUM = -.27f; // genomsikt: det riktiga golvet ligger i höjd med ängen
constexpr float BRYGGA_X = 1.70f, BRYGGA_FRAM = -1.15f, BRYGGA_BAK = 1.55f;

inline float brus1(float x) { // mjuk våg utan upprepning som märks
	return std::sin(x) * .5f + std::sin(x * 2.17f + 1.3f) * .27f + std::sin(x * 4.31f + 4.1f) * .14f;
}
// Strandlinjen framför spelaren: på vilket z vattnet börjar.
inline float strand_z(float x) { return -9.2f + brus1(x * .21f + .6f) * 1.5f - std::fabs(x) * .06f + mjuk(9.f, 26.f, std::fabs(x)) * 5.f; }

// Markens höjd. Under vattenytan är det botten.
inline float markhojd(float x, float z) {
	const float r = std::sqrt(x * x + z * z);
	const float ut = strand_z(x) - z; // hur långt ut i vattnet, meter
	float h = -.27f - mjuk(-6.5f, 0.f, ut) * .27f; // ängen sluttar mjukt ner mot vattnet
	h -= mjuk(0.f, 5.f, ut) * .55f;
	h += brus1(x * .9f + z * .5f) * .022f + brus1(z * 1.1f - x * .4f + 2.f) * .018f;
	// bortre stranden
	const float fram = -z / std::max(r, .01f); // 1 = rakt fram
	const float rs = 86.f + brus1(std::atan2(x, -z) * 5.f) * 7.f;
	const float bort = mjuk(rs - 5.f, rs + 9.f, r) * mjuk(-.35f, .1f, fram);
	h = bland(h, .35f + mjuk(rs, rs + 90.f, r) * 5.f, ut > 0 ? bort : 0.f);
	if (ut <= 0) {
		h += mjuk(26.f, 90.f, r) * 2.2f;
	}
	return h;
}
enum Underlag : int32_t { U_LUFT, U_VATTEN, U_VASS, U_MARK, U_BRYGGA };
inline float vasshojd(float x, float z) { // vassen är låg mitt fram, så att vattnet syns, och hög som en ridå åt sidorna
	const float v = std::fabs(x / std::max(-z, 4.f) + .03f + .07f * brus1(z * .35f + 1.f));
	return z < -17.f ? 1.f : klamp(bland(.43f, 1.04f, mjuk(.27f, .62f, v)) + .09f * brus1(x * 1.1f + z * .6f), .36f, 1.1f);
}
inline float vasstathet(float x, float z) { // 0..1, hur tät vassen är
	const float ut = strand_z(x) - z, ax = std::fabs(x);
	float t = mjuk(-1.0f, .6f, ut) * (1.f - mjuk(3.2f + ax * .10f, 5.6f + ax * .26f, ut));
	// öar av vass ute i vattnet
	static const float O[6][4] = { { -17, -27, 4.6f, 2.8f }, { 13, -24, 3.6f, 2.4f }, { 3, -41, 6.4f, 2.6f }, { -30, -45, 8.f, 4.f }, { 31, -40, 7.f, 4.f },
		{ -6, -58, 8.f, 3.f } };
	for (const auto &o : O) {
		const float dx = (x - o[0]) / o[2], dz = (z - o[1]) / o[3];
		t = std::max(t, 1.f - mjuk(.55f, 1.f, std::sqrt(dx * dx + dz * dz) + .18f * brus1(x * .8f + z * 1.3f)));
	}
	return t;
}
inline int underlag(float x, float z) {
	if (std::fabs(x) < BRYGGA_X && z > BRYGGA_FRAM && z < BRYGGA_BAK) {
		return U_BRYGGA;
	}
	if (vasstathet(x, z) > .45f) {
		return U_VASS;
	}
	return markhojd(x, z) < VATTEN_Y ? U_VATTEN : U_MARK;
}

} // namespace jakt
