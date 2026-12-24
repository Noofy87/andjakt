// Vingslag – bygger änderna: kroppen, vingarna penna för penna, näbb, ögon och fötter, och en fjäderdräkt för varje art.
//
//   anderna <utmapp>
//
// Måtten är gräsandens, i meter. Näbben pekar mot -z och vingarna är utbredda. Arterna får sin storlek i spelet.
#include "djur.h"

#include <map>

using namespace djur;

enum { A_KROPP, A_HALS, A_HUVUD, A_STJART, A_V1, A_V2, A_V3, A_H1, A_H2, A_H3, A_FV, A_FH }; // lederna, se kod/src/varld.cpp
enum { D_KROPP, D_ARM, D_PENNA, D_STJART, D_NABB, D_OGA, D_FOT }; // delarna, se spel/shader/and.gdshader
enum { GRASAND, HONA, KRICKA, KNIPA, GULDAND, ARTER };
static const char *NAMN[ARTER] = { "grasand", "grasand_hona", "kricka", "knipa", "guldand" };

// ---------------------------------------------------------------- dräktens karta: 1024 x 1024

constexpr int KS = 1024, FIN = 2; // målas dubbelt så fint
constexpr float KX = 1577.f; // bildpunkter per meter längs kroppen
constexpr float Z0 = -.232f, HZ0 = -.292f, HX = 3333.f; // kroppens och huvudets början
constexpr int RUTOR = 16, RY = 608, RH = 416, RB = 64; // pennorna, bredvid varandra

static float mittlinje(float z) { // höjden som kroppen är utrullad kring
	static const Rad r{ { { -.30f, .0620f }, { -.25f, .0625f }, { -.212f, .0560f }, { -.17f, .0360f }, { -.12f, .0130f }, { -.06f, .0010f }, { .05f, .0000f }, { .15f, .0080f }, { .21f, .0130f } } };
	return r(z);
}
static float runt(V3 p) { return std::atan2(std::fabs(p.x) + 1e-5f, -(p.y - mittlinje(p.z))) / PI; } // 0 buken, 1 ryggen
static void uv_kropp(Horn &h) { h.u = (h.p.z - Z0) * KX / KS, h.v = (4 + runt(h.p) * 392) / KS; }
static void uv_huvud(Horn &h) { h.u = (704 + (h.p.z - HZ0) * HX) / KS, h.v = (4 + runt(h.p) * 292) / KS; }

struct Duk { // linjär färg, och hur mycket fjädern skimrar
	std::vector<float> d = std::vector<float>((size_t)KS * FIN * KS * FIN * 4, 0.f);
	float *vid(int x, int y) { return &d[((size_t)y * KS * FIN + x) * 4]; }
	void ruta(int x0, int y0, int b, int h, const std::function<V3(float, float, float &)> &f) { // fyller en ruta, f får läget i bildpunkter
		for (int y = y0 * FIN; y < (y0 + h) * FIN; y++) {
			for (int x = x0 * FIN; x < (x0 + b) * FIN; x++) {
				float s = 0;
				const V3 c = f((x + .5f) / FIN - x0, (y + .5f) / FIN - y0, s);
				float *q = vid(x, y);
				q[0] = c.x, q[1] = c.y, q[2] = c.z, q[3] = s;
			}
		}
	}
	Bild fardig(bool skimmer) const {
		Bild b(KS, KS);
		for (int y = 0; y < KS; y++) {
			for (int x = 0; x < KS; x++) {
				float s[4] = {};
				for (int j = 0; j < FIN * FIN; j++) {
					const float *q = &d[((size_t)(y * FIN + j / FIN) * KS * FIN + x * FIN + j % FIN) * 4];
					for (int k = 0; k < 4; k++) {
						s[k] += q[k] / (FIN * FIN);
					}
				}
				uint8_t *u = &b.d[((size_t)y * KS + x) * 4];
				for (int k = 0; k < 3; k++) {
					u[k] = (uint8_t)(till_srgb(s[k]) * 255.f + .5f);
				}
				u[3] = skimmer ? (uint8_t)(klamp(s[3], 0.f, 1.f) * 255.f + .5f) : 255;
			}
		}
		return b;
	}
};

// ---------------------------------------------------------------- en fjäder

struct Fj {
	V3 mitt{ .3f, .3f, .3f }, kant{ .3f, .3f, .3f }, morkt{ .02f, .016f, .013f }; // mitten, kanten, och det mörka i streck, prickar och vattring
	float L = .018f, W = .012f, kb = .10f; // längd, bredd, kantens del av bredden
	float skimmer = 0, vatt = 0, streck = 0, prick = 0, olika = .10f, inre = 0;
	float djup = .30f, frans = .0007f; // hur mörk basen och skuggan är, hur fransig kanten är (meter)
	float b0 = 2, b1 = 2; // band: mellan b0 och b1, och från b1 till spetsen
	V3 band0, band1;
};
static float omkrets(float t, float spets) { // fjäderns halva bredd längs skaftet, 0 basen och 1 spetsen
	const float rund = t < .74f ? bland(.60f, 1.f, mjuk(0.f, .34f, t)) : std::sqrt(std::max(0.f, 1 - std::pow((t - .74f) / .26f, 2.3f)));
	return rund * (1 - spets * .48f * mjuk(.30f, 1.f, t));
}
static V3 fjaderfarg(const Fj &f, float t, float s, float d, float r, float fas) { // t längs, s tvärs (-1..1), d meter till kanten
	V3 c = f.mitt;
	const float stral = brus3({ s * f.W / .00080f + fas * 9, t * f.L / .0090f, fas * 5 }); // strålarna: fina streck längs fjädern
	if (f.vatt > 0) {
		c = bland(c, f.morkt, f.vatt * mjuk(-.1f, .8f, std::sin(6.283f * (t * f.L / .0021f + .28f * std::sin(s * 4.2f + fas) + .10f * stral + fas))));
	}
	if (f.streck > 0) {
		c = bland(c, f.morkt, f.streck * std::exp(-s * s / .05f) * mjuk(1.f, .78f, t));
	}
	if (f.prick > 0) {
		c = bland(c, f.morkt, f.prick * mjuk(1.12f, .82f, std::hypot((t - .74f) / .19f, s / .56f) + .10f * stral));
	}
	if (f.inre > 0) { // det ljusa märket inne i fjädern
		const float g = d / f.W + .05f * stral;
		c = bland(c, f.kant, f.inre * std::exp(-(g - .27f) * (g - .27f) / .0016f) * mjuk(.30f, .62f, t));
	}
	const float kw = f.kb * f.W * (1 + .55f * stral + .45f * brus3({ s * 1.7f + fas * 3, t * 3, fas }));
	c = bland(c, f.kant, .92f * mjuk(kw, kw * .20f, d));
	const float tt = t + .012f * std::sin(s * 5.f + fas);
	if (tt > f.b0) {
		c = bland(c, f.band0, mjuk(f.b0, f.b0 + .03f, tt));
	}
	if (tt > f.b1) {
		c = bland(c, f.band1, mjuk(f.b1, f.b1 + .03f, tt));
	}
	return c * ((1 + f.olika * r) * (1 + .09f * stral));
}

// Stämplar en fjäder. Basen ligger i (x, y), ma och mt är bildpunkter per meter längs och tvärs, v en liten vridning.
static void stampla(Duk &k, float x, float y, float ma, float mt, bool nedat, float v, const Fj &f, Tarning &t, const int *ram, const V3 *karta = nullptr) {
	// karta: ritningens färg i varje bildpunkt av ramen. Där den är en annan än fjäderns slutar fjädern, så att gränserna blir mjuka linjer.
	const float co = std::cos(v), si = std::sin(v), r = t.klocka(), fas = t.f() * 6.283f, pm = .5f * (ma + mt) * FIN;
	const float rx = (nedat ? mt : ma) * (f.L + f.W * .5f) * FIN, ry = (nedat ? ma : mt) * (f.L * (nedat ? 1.f : std::fabs(si)) + f.W * .6f) * FIN;
	const float bx = x * FIN, by = y * FIN;
	const int x0 = std::max(ram[0] * FIN, (int)(bx - rx)), x1 = std::min(ram[2] * FIN - 1, (int)(bx + rx)), y0 = std::max(ram[1] * FIN, (int)(by - ry)), y1 = std::min(ram[3] * FIN - 1, (int)(by + ry));
	for (int py = y0; py <= y1; py++) {
		for (int px = x0; px <= x1; px++) {
			const float ex = (px + .5f - bx) / FIN, ey = (py + .5f - by) / FIN, a = nedat ? ey / ma : ex / ma, b = nedat ? ex / mt : ey / mt;
			const float l = (a * co + b * si) / f.L, s = (b * co - a * si) / (f.W * .5f);
			if (l < 0 || l > 1.12f || std::fabs(s) > 1.3f) {
				continue;
			}
			float d = l < .60f ? (bland(.70f, 1.f, mjuk(0.f, .45f, l)) - std::fabs(s)) * f.W * .5f : (1 - std::hypot((l - .60f) / .40f, s)) * std::min(.40f * f.L, f.W * .5f);
			float *q = k.vid(px, py);
			if (karta && langd(karta[(py - ram[1] * FIN) * (ram[2] - ram[0]) * FIN + px - ram[0] * FIN] - f.mitt) > .045f) {
				continue;
			}
			if (l > .3f) { // fransarna
				d -= f.frans * std::max(0.f, .35f + brus3({ s * f.W / .00055f + fas * 7, l * 2.5f, fas * 3 }) + .5f * brus3({ s * f.W / .0017f, l * 1.5f, fas * 11 }));
			}
			if (d < 0) { // skuggan på fjädrarna under
				const float g = l > .25f ? .55f * f.djup * mjuk(-.0011f, 0.f, d) : 0.f;
				q[0] *= 1 - g, q[1] *= 1 - g, q[2] *= 1 - g, q[3] *= 1 - g;
				if (d * pm < -.5f) {
					continue;
				}
			}
			const float w = klamp(d * pm + .5f, 0.f, 1.f), ljus = 1 - f.djup * (1 - mjuk(0.f, .60f, l));
			const V3 c = fjaderfarg(f, l, s, std::max(d, 0.f), r, fas) * ljus;
			q[0] = bland(q[0], c.x, w), q[1] = bland(q[1], c.y, w), q[2] = bland(q[2], c.z, w);
			q[3] = bland(q[3], f.skimmer * ljus * (1 + .9f * f.olika * r) * (1 - mjuk(f.b0, f.b0 + .03f, l)), w);
		}
	}
}

// ---------------------------------------------------------------- arternas färger

static V3 guld(V3 f) { // gräsandens dräkt i guld
	const float l = .3f * f.x + .6f * f.y + .1f * f.z;
	return { .98f * std::pow(l, .58f), .62f * std::pow(l, .78f), .22f * std::pow(l, 1.05f) };
}
static Fj &guldig(Fj &f) {
	f.mitt = guld(f.mitt), f.kant = guld(f.kant), f.morkt = guld(f.morkt), f.band0 = guld(f.band0), f.band1 = guld(f.band1);
	return f;
}
static Fj satt(V3 mitt, V3 kant, float L, float W, float kb = .10f) {
	Fj f;
	f.mitt = mitt, f.kant = kant, f.L = L, f.W = W, f.kb = kb;
	return f;
}

static float krickband(float z, float a) { // krickans gröna band från ögat till nacken: under 1 är grönt
	const float w = klamp((z + .278f) / .087f, 0.f, 1.f), mitt = bland(.665f, .800f, w), hb = .026f + .115f * std::sin(PI * std::min(.92f, w * .8f + .12f));
	return z < -.2795f || z > -.1805f ? 9.f : std::fabs(a - mitt) / hb;
}

static Fj kroppsstil(int art, float z, float a) {
	const V3 vitt = lin(232, 228, 219), svart = lin(15, 16, 18);
	Fj f;
	if (art == GRASAND || art == GULDAND) {
		const float brost = bland(-.072f, -.150f, mjuk(.50f, .74f, a));
		if (z < -.1775f) {
			f = satt(lin(8, 20, 15), lin(9, 23, 17), .0078f, .0020f);
			f.skimmer = .85f, f.olika = .24f, f.djup = .35f;
		} else if (z < -.1722f && a < .93f) { // halsringen, smalare mot nacken
			f = satt(vitt, vitt, .0066f, .0022f);
			f.olika = .04f, f.djup = .08f;
		} else if (z < brost) {
			f = satt(lin(80, 46, 35), lin(90, 54, 42), .0125f, .0092f, .16f);
			f.djup = .17f, f.olika = .12f;
		} else if (z > .098f + .026f * std::exp(-(a - .49f) * (a - .49f) / .0090f)) {
			f = satt(svart, lin(24, 27, 30), .0300f, .0160f, .08f);
			f.skimmer = .22f, f.djup = .25f;
		} else if (z > .080f + .85f * (a - .47f) * (a - .47f) && a < .66f && a > .28f) { // det vita bandet bakom flanken
			f = satt(vitt, vitt, .0240f, .0150f);
			f.djup = .10f;
		} else if (a > .69f) {
			const float bak = mjuk(.02f, .10f, z);
			f = satt(bland(lin(114, 100, 87), lin(58, 50, 44), bak), bland(lin(128, 114, 100), lin(74, 65, 57), bak), z < -.05f ? .0170f : .0280f, z < -.05f ? .0115f : .0150f, .14f);
			f.vatt = .25f, f.morkt = lin(72, 61, 52);
		} else {
			const float stor = mjuk(.26f, .40f, a);
			f = satt(lin(170, 165, 157), lin(175, 170, 162), bland(.0160f, .0360f, stor), bland(.0105f, .0200f, stor), .06f);
			f.vatt = .62f, f.morkt = lin(108, 102, 97), f.olika = .035f, f.djup = .055f, f.frans = .0012f;
		}
		return art == GULDAND ? guldig(f) : f;
	}
	if (art == HONA) {
		if (z < -.150f) {
			f = satt(lin(94, 77, 62), lin(134, 114, 93), .0088f, .0024f, .25f);
			f.olika = .26f;
		} else if (z < -.070f && a < .70f) {
			f = satt(lin(72, 55, 44), lin(150, 125, 98), .0140f, .0088f, .20f);
		} else if (a < .27f) {
			f = satt(lin(118, 98, 79), lin(164, 143, 116), .0160f, .0095f, .28f);
		} else if (a < .66f) {
			f = satt(lin(72, 55, 44), lin(166, 139, 107), .0340f, .0190f, .12f);
			f.inre = .70f;
		} else {
			f = satt(lin(58, 45, 37), lin(144, 117, 89), z < -.05f ? .0180f : .0280f, z < -.05f ? .0115f : .0150f, .11f);
			f.inre = z < -.05f ? 0.f : .45f;
		}
		f.olika += .10f, f.djup = .38f, f.frans = .0011f;
		return f;
	}
	if (art == KRICKA) {
		if (z < -.176f) {
			const float e = krickband(z, a);
			f = satt(lin(110, 60, 38), lin(124, 72, 47), .0078f, .0020f, .2f);
			if (e < 1) {
				f = satt(lin(8, 24, 17), lin(9, 27, 19), .0074f, .0020f), f.skimmer = .85f;
			} else if (e < 1.22f) {
				f = satt(lin(196, 166, 120), lin(204, 176, 130), .0058f, .0019f);
			}
			f.olika = .20f, f.djup = .30f;
		} else if (z < -.085f && a < .64f) {
			f = satt(lin(204, 184, 154), lin(210, 192, 164), .0135f, .0100f);
			f.prick = .92f * mjuk(.10f, .26f, a), f.morkt = lin(36, 30, 27), f.djup = .12f;
		} else if (z > .100f && a < .60f) {
			const bool ljus = a > .14f && a < .45f;
			f = satt(ljus ? lin(226, 200, 138) : svart, ljus ? lin(230, 206, 150) : lin(26, 25, 25), .0300f, .0150f);
			f.djup = .15f;
		} else if (a > .615f && a < .660f && z > -.072f && z < .070f) {
			f = satt(vitt, vitt, .0300f, .0090f), f.djup = .08f;
		} else if (a > .588f && a <= .615f && z > -.068f && z < .068f) {
			f = satt(svart, svart, .0280f, .0076f), f.djup = .08f;
		} else if (a < .27f) {
			f = satt(lin(214, 207, 196), lin(218, 212, 202), .0160f, .0105f), f.djup = .10f;
		} else {
			f = satt(a > .66f ? lin(124, 117, 110) : lin(176, 173, 169), a > .66f ? lin(130, 123, 116) : lin(179, 176, 172), a > .66f ? .0210f : .0330f, a > .66f ? .0125f : .0180f, .07f);
			f.vatt = .72f, f.morkt = a > .66f ? lin(68, 64, 61) : lin(72, 71, 71), f.olika = .05f, f.djup = .12f, f.frans = .0011f;
		}
		return f;
	}
	// knipan
	if (z < -.194f) {
		f = satt(lin(9, 14, 13), lin(10, 17, 15), .0078f, .0020f);
		f.skimmer = .55f, f.olika = .24f, f.djup = .35f;
	} else if (z > .118f) {
		f = a < .30f ? satt(lin(210, 207, 200), vitt, .0300f, .0160f) : satt(lin(66, 62, 60), lin(80, 76, 73), .0300f, .0160f);
	} else if (a > .655f && z > -.150f) {
		f = satt(lin(22, 20, 20), lin(31, 29, 28), z < -.05f ? .0165f : .0270f, z < -.05f ? .0105f : .0150f);
	} else if (a > .565f && z > -.085f && z < .090f) {
		f = satt(vitt, vitt, .0420f, .0120f);
		f.streck = 1, f.morkt = lin(20, 19, 19), f.djup = .10f;
	} else {
		const float stor = mjuk(.28f, .42f, a) * mjuk(-.10f, -.05f, z);
		f = satt(lin(234, 231, 224), lin(238, 236, 230), bland(.0140f, .0330f, stor), bland(.0095f, .0185f, stor));
		f.olika = .035f, f.djup = .10f, f.frans = .0011f;
	}
	return f;
}

static V3 nabbfarg(int art, float t, float a, V3 p) { // t från roten till spetsen, a från undersidan till näbbryggen
	V3 c;
	const float fl = brus3(p * 160.f) + .5f * brus3(p * 420.f);
	if (art == GRASAND || art == GULDAND) {
		c = art == GRASAND ? bland(lin(190, 154, 42), lin(146, 134, 58), mjuk(.62f, .98f, a)) : lin(238, 168, 46);
		c = bland(c, c * .72f, mjuk(.16f, .0f, t) * .6f); // mörkare in mot fjädrarna
	} else if (art == HONA) {
		c = bland(lin(206, 124, 56), lin(72, 57, 47), mjuk(.50f, .72f, a + .16f * fl) * mjuk(.98f, .80f, t) * mjuk(.02f, .20f, t));
	} else {
		c = art == KRICKA ? lin(50, 51, 55) : lin(31, 31, 33);
	}
	const V3 mork = art == KRICKA || art == KNIPA ? lin(16, 16, 17) : lin(38, 32, 26);
	c = bland(c, mork, .92f * mjuk(.918f, .945f, t) * mjuk(.42f, .56f, a)); // nageln
	c = bland(c, mork, .85f * mjuk(1.f, .70f, std::hypot((t - .30f) / .062f, (a - .80f) / .050f))); // näsborren
	c = bland(c, mork, .75f * std::exp(-(a - .405f) * (a - .405f) / .0004f) * mjuk(1.f, .93f, t)); // munspringan
	return c * (1 + .07f * fl);
}
static float nabbgrans(float a) { // hit fram når fjädrarna: en spets på pannan, bakåt i mungipan
	static const Rad r{ { { .00f, -.2790f }, { .28f, -.2790f }, { .40f, -.2742f }, { .52f, -.2800f }, { .68f, -.2815f }, { .84f, -.2797f }, { .93f, -.2808f }, { 1.f, -.2835f } } };
	return r(a);
}
static Fj huvudstil(int art, float z, float a) { // sammetslena, håriga fjädrar
	Fj f = satt(lin(8, 20, 15), lin(9, 23, 17), .0074f, .0015f);
	f.olika = .24f, f.djup = .35f, f.frans = .0004f;
	if (art == GRASAND || art == GULDAND) {
		f.skimmer = .95f;
		return art == GULDAND ? guldig(f) : f;
	}
	if (art == HONA) {
		f = satt(lin(112, 93, 75), lin(146, 126, 103), .0074f, .0017f, .25f);
		const float ogat = std::fabs(a - .632f - .25f * (z + .258f));
		if (a < .26f) {
			f = satt(lin(158, 138, 113), lin(170, 151, 126), .0070f, .0017f, .25f);
		} else if (a > .80f - .03f * mjuk(-.26f, -.22f, z)) {
			f = satt(lin(62, 49, 40), lin(96, 77, 61), .0074f, .0017f, .25f); // mörk hjässa
		} else if (ogat < .034f) {
			f = satt(lin(60, 47, 38), lin(80, 64, 51), .0070f, .0016f, .2f); // strecket genom ögat
		} else if (a > .64f && ogat < .095f) {
			f = satt(lin(150, 130, 105), lin(162, 143, 118), .0070f, .0017f, .25f); // ljust ögonbryn
		}
		f.olika = .22f, f.djup = .30f, f.frans = .0004f;
		return f;
	}
	if (art == KRICKA) {
		const float e = krickband(z, a);
		if (e < 1) {
			f.skimmer = .90f;
			return f;
		}
		f = e < 1.20f ? satt(lin(200, 170, 124), lin(208, 180, 134), .0052f, .0014f) : satt(a > .84f ? lin(92, 50, 33) : lin(114, 61, 37), lin(128, 74, 47), .0072f, .0016f, .2f);
		f.olika = .17f, f.djup = .28f, f.frans = .0004f;
		return f;
	}
	f.skimmer = .55f;
	if (std::hypot((z + .2655f) / .0092f, (a - .462f) / .118f) < 1) { // knipans vita fläck
		f = satt(lin(238, 236, 230), lin(240, 238, 233), .0050f, .0018f);
		f.olika = .03f, f.djup = .08f, f.frans = .0004f;
	}
	return f;
}

// Täckfjädrarna på vingens ovansida: ut är meter från kroppens mitt, c 0 framkanten och 1 bakkanten.
static Fj tackstil(int art, float ut, float c) {
	const V3 vitt = lin(236, 233, 226), svart = lin(13, 13, 15);
	const bool hand = ut > .240f, stora = c > .56f;
	V3 m = lin(118, 107, 97), k = lin(134, 123, 113);
	if (art == HONA) {
		m = lin(103, 89, 77), k = lin(134, 118, 102);
	} else if (art == KRICKA) {
		m = lin(104, 96, 89), k = lin(118, 110, 103);
	} else if (art == KNIPA) {
		m = lin(30, 28, 27), k = lin(46, 43, 41);
	}
	Fj f = satt(m, k, stora ? .0330f : (c > .28f ? .0200f : .0110f), stora ? .0135f : (c > .28f ? .0125f : .0080f), .10f);
	f.olika = .08f, f.djup = .22f;
	if (stora && !hand) {
		if (art == GRASAND || art == GULDAND || art == HONA) { // det vita och det svarta bandet framför spegeln
			f.b0 = ut < .080f ? 2.f : .66f, f.b1 = .85f, f.band0 = vitt, f.band1 = svart;
		} else if (art == KRICKA) {
			f.b0 = ut < .085f ? 2.f : .70f, f.band0 = bland(lin(222, 176, 116), vitt, mjuk(.19f, .10f, ut)), f.band1 = f.band0;
		}
	}
	if (art == KNIPA && ut > .070f && ut < .215f && c > .30f) {
		f.mitt = vitt, f.kant = vitt, f.olika = .04f;
	}
	return art == GULDAND ? guldig(f) : f;
}

struct Pennstil {
	Fj f;
	float spets = 0, skaft = 0; // hur spetsig den är, och var skaftet sitter (-1..1)
	V3 ut, skaftfarg; // ytterfanet, skaftet
	float utv = 0; // hur mycket ytterfanet skiljer sig
	V3 topp; // mot spetsen
	float toppv = 0;
};
static Pennstil pennstil(int art, int ruta) {
	const V3 vitt = lin(238, 235, 229), svart = lin(12, 12, 14);
	const bool gras = art == GRASAND || art == GULDAND || art == HONA;
	Pennstil p;
	p.skaftfarg = lin(150, 132, 112);
	Fj &f = p.f;
	f.L = .17f, f.W = .028f;
	if (ruta < 4) { // handpennorna
		f = satt(lin(122, 109, 98), lin(130, 118, 107), .17f, .026f, .03f);
		p.ut = lin(80, 70, 62), p.utv = .9f, p.topp = lin(66, 57, 51), p.toppv = .8f, p.skaft = .34f, p.spets = ruta == 0 ? .75f : (ruta == 1 ? .55f : .20f);
		if (art == KRICKA) {
			f.mitt = lin(112, 101, 92), p.ut = lin(74, 66, 60), p.topp = lin(62, 55, 50);
		} else if (art == KNIPA) {
			f.mitt = lin(46, 43, 41), f.kant = lin(54, 50, 48), p.ut = lin(28, 26, 25), p.topp = lin(22, 20, 20), p.skaftfarg = lin(60, 54, 50);
		}
	} else if (ruta < 8) { // armpennorna, med spegeln
		f = satt(lin(116, 106, 98), lin(130, 120, 112), .118f, .027f, .03f);
		p.skaft = .18f, p.skaftfarg = lin(60, 52, 48);
		if (gras) {
			const bool full = ruta < 7;
			f.b0 = .80f, f.b1 = .875f, f.band0 = svart, f.band1 = vitt;
			if (full) {
				p.ut = lin(12, 14, 36), p.utv = 1;
			}
		} else if (art == KRICKA) {
			f.b0 = .925f, f.b1 = 2, f.band0 = vitt;
			p.ut = ruta < 6 ? lin(15, 15, 17) : lin(8, 24, 17), p.utv = 1;
		} else {
			f.mitt = f.kant = ruta == 4 ? lin(30, 28, 27) : vitt, p.skaftfarg = ruta == 4 ? lin(50, 46, 44) : lin(196, 190, 182);
		}
	} else if (ruta < 10) { // armbågens långa fjädrar
		f = satt(lin(136, 121, 106), lin(158, 144, 129), .135f, .034f, .05f);
		p.spets = .45f, p.ut = lin(98, 78, 64), p.utv = .7f;
		if (art == HONA) {
			f = satt(lin(74, 58, 47), lin(168, 140, 108), .135f, .034f, .09f), p.utv = 0;
		} else if (art == KRICKA) {
			f.mitt = lin(124, 116, 109), p.ut = ruta == 8 ? svart : lin(104, 97, 91), p.utv = .9f;
		} else if (art == KNIPA) {
			f.mitt = lin(26, 24, 24), f.kant = lin(38, 35, 34), p.utv = 0;
		}
	} else if (ruta < 13) { // stjärten
		f = satt(ruta == 10 ? lin(206, 201, 192) : lin(168, 160, 150), lin(230, 226, 218), .088f, .024f, .18f);
		p.spets = .35f;
		if (art == HONA) {
			f = satt(lin(98, 78, 61), lin(204, 184, 152), .088f, .024f, .22f);
		} else if (art == KRICKA) {
			f = satt(lin(108, 100, 94), lin(160, 152, 144), .088f, .024f, .08f);
		} else if (art == KNIPA) {
			f = satt(lin(66, 62, 60), lin(84, 80, 77), .088f, .024f, .08f);
		}
		if (ruta == 12 && (art == GRASAND || art == GULDAND)) { // de svarta lockarna
			f = satt(svart, svart, .05f, .008f);
			f.skimmer = .4f;
		}
	} else if (ruta < 15) { // skulderfjädrarna
		f = satt(ruta == 13 ? lin(178, 171, 161) : lin(120, 101, 83), ruta == 13 ? lin(196, 190, 181) : lin(142, 123, 103), .090f, .028f, .05f);
		p.spets = .60f;
		f.vatt = ruta == 13 ? .5f : .2f, f.morkt = ruta == 13 ? lin(116, 108, 100) : lin(78, 62, 50);
		if (art == HONA) {
			f = satt(lin(60, 45, 36), lin(170, 138, 104), .090f, .028f, .11f);
		} else if (art == KRICKA) {
			f = satt(ruta == 13 ? lin(228, 219, 200) : lin(168, 165, 162), ruta == 13 ? svart : lin(176, 173, 170), .090f, .024f, ruta == 13 ? .13f : .06f);
			f.vatt = ruta == 13 ? 0.f : .7f, f.morkt = lin(66, 65, 66);
		} else if (art == KNIPA) {
			f = satt(ruta == 13 ? vitt : lin(26, 24, 24), svart, .090f, .024f, ruta == 13 ? .12f : .05f);
		}
	} else { // tumvingen
		f = satt(lin(112, 102, 94), lin(140, 130, 121), .055f, .015f, .08f);
		p.spets = .5f;
		if (art == KNIPA) {
			f.mitt = lin(28, 26, 26), f.kant = lin(42, 39, 38);
		}
	}
	if (art == GULDAND) {
		guldig(f);
		p.ut = guld(p.ut), p.topp = guld(p.topp), p.skaftfarg = guld(p.skaftfarg);
	}
	return p;
}

static void mala_penna(Duk &k, int art, int ruta) {
	const Pennstil p = pennstil(art, ruta);
	const bool spegel = ruta >= 4 && ruta < 7 && (art == GRASAND || art == GULDAND || art == HONA), gron = art == KRICKA && (ruta == 6 || ruta == 7), hel = spegel || (art == KRICKA && ruta >= 4 && ruta < 8);
	const float fas = ruta * 1.7f;
	k.ruta(ruta * RB, RY, RB, RH, [&](float x, float y, float &sk) {
		const float s = klamp((x - RB * .5f) / 29.f, -1.08f, 1.08f), t = klamp((y - 4) / (RH - 8.f), 0.f, 1.f), bred = omkrets(t, p.spets) * 1.0f;
		const float d = std::max(0.f, (bred - std::fabs(s)) * p.f.W * .5f), u = s - p.skaft * bred;
		V3 c = fjaderfarg(p.f, t, s, d, 0, fas);
		const float ute = (hel ? mjuk(-.70f, -.55f, u) : mjuk(-.04f, .06f, u)) * p.utv; // spegeln täcker nästan hela pennan
		float skim = p.f.skimmer;
		if (spegel || gron) { // spegeln
			const float w = ute * mjuk(.24f, .32f, t) * (1 - mjuk(p.f.b0, p.f.b0 + .02f, t));
			c = bland(c, p.ut, w), skim = .95f * w;
		} else {
			c = bland(c, p.ut, ute * (1 - mjuk(p.f.b0, p.f.b0 + .02f, t)));
		}
		c = bland(c, p.topp, p.toppv * mjuk(.45f, 1.f, t));
		const float str = std::sin((t * p.f.L + (u > 0 ? -1.f : -1.f) * std::fabs(u) * p.f.W * .62f) * 6.283f / .0026f + fas); // strålarna snett ut från skaftet
		c = c * (1 + .075f * str);
		c = c * (1 + .06f * brus3(V3{ s * 2.f, t * p.f.L * 160.f, ruta * 3.f }));
		c = bland(c, p.skaftfarg, .85f * mjuk(.055f, .025f, std::fabs(u)) * mjuk(1.f, .93f, t));
		c = c * (.72f + .28f * mjuk(-1.f, -.35f, s)); // innerfanet ligger under nästa penna
		sk = skim;
		return c;
	});
}

static Bild mala(int art, Bild *visning) {
	std::printf("  målar %s\n", NAMN[art]);
	std::fflush(stdout);
	Duk k;
	Tarning t(400u + (uint32_t)art);
	struct St {
		float z, a;
		Fj f;
	};
	static const float KL[] = { .0072f, .0130f, .0170f, .0260f, .0360f }; // fjäderstorlekar
	auto klass = [&](float L) {
		int b = 0;
		for (int i = 1; i < 5; i++) {
			if (std::fabs(std::log(L / KL[i])) < std::fabs(std::log(L / KL[b]))) {
				b = i;
			}
		}
		return b;
	};
	// kroppen: halva varvet runt, från buken upp till ryggen
	auto halvvarv = [](float z) { // meter
		static const Rad r{ { { -.24f, .062f }, { -.20f, .074f }, { -.16f, .125f }, { -.12f, .185f }, { -.05f, .218f }, { .03f, .212f }, { .09f, .176f }, { .15f, .118f }, { .21f, .070f } } };
		return r(z);
	};
	auto darr = [](float z, float a) { // gränserna mellan färgerna är lite ojämna
		const float v = bland(.22f, .75f, mjuk(-.165f, -.140f, z));
		return V3{ (brus3({ z * 60, a * 9, 1 }) * .006f + brus3({ z * 160, a * 30, 4 }) * .003f) * v, brus3({ z * 60, a * 9, 7 }) * .014f * v, 0 };
	};
	k.ruta(0, 0, 702, 402, [&](float x, float y, float &s) {
		const Fj f = kroppsstil(art, Z0 + x / KX, klamp((y - 4) / 392, 0.f, 1.f));
		s = f.skimmer * .5f;
		return f.mitt * .7f;
	});
	std::vector<St> al;
	for (int c = 0; c < 5; c++) {
		const float L = KL[c], dz = L * (c == 0 ? .30f : .38f);
		int rad = 0;
		for (float z = Z0 - L; z < Z0 + 702 / KX; z += dz, rad++) {
			const float hv = halvvarv(z), db = (c == 0 ? .0018f : (c == 1 ? .0082f : (c == 2 ? .0095f : (c == 3 ? .0145f : .0170f)))) * .82f / hv;
			for (float a = (rad & 1) * .5f * db - db; a < 1 + db; a += db) {
				const float aa = klamp(a + db * .16f * t.g(), 0.f, 1.f), zz = z + dz * .22f * t.g();
				const V3 j = darr(zz, aa);
				const Fj f = kroppsstil(art, zz + L * .7f + j.x, klamp(aa + j.y, 0.f, 1.f)); // spetsen syns, så den bestämmer färgen
				if (klass(f.L) == c) {
					al.push_back({ zz, a, f });
				}
			}
		}
	}
	std::sort(al.begin(), al.end(), [](const St &p, const St &q) { return p.z > q.z; });
	const int ram[4] = { 0, 0, 702, 402 };
	auto kartan = [&](const int *r, std::function<V3(float, float)> f) {
		std::vector<V3> ut((size_t)(r[2] - r[0]) * FIN * (r[3] - r[1]) * FIN);
		size_t i = 0;
		for (int y = r[1] * FIN; y < r[3] * FIN; y++) {
			for (int x = r[0] * FIN; x < r[2] * FIN; x++) {
				ut[i++] = f((x + .5f) / FIN, (y + .5f) / FIN);
			}
		}
		return ut;
	};
	const std::vector<V3> kk = kartan(ram, [&](float x, float y) { // fjädrarnas fransar sticker ut någon millimeter bakåt
		const float z = Z0 + x / KX, a = klamp((y - 4) / 392, 0.f, 1.f), m = a * halvvarv(z);
		const V3 j = darr(z, a);
		const float frans = .0026f * std::max(0.f, brus3({ m / .0011f, z * 90, 9 }) + .6f * brus3({ m / .0040f, z * 50, 11 }));
		return kroppsstil(art, z + j.x * .8f - frans, klamp(a + j.y * .7f + .0035f * brus3({ z / .0035f, a * 40, 5 }), 0.f, 1.f)).mitt;
	});
	for (const St &q : al) {
		stampla(k, (q.z - Z0) * KX, 4 + q.a * 392, KX, 392 / halvvarv(q.z), false, .10f * t.klocka(), q.f, t, ram, kk.data());
	}
	// huvudet: korta, håriga fjädrar
	const int hram[4] = { 704, 0, 1024, 302 };
	auto nabbkant = [&](float z, float a) { return z < nabbgrans(a) + .0008f * brus3({ z * 700, a * 60, 2 }); };
	k.ruta(704, 0, 320, 302, [&](float x, float y, float &s) {
		const Fj f = huvudstil(art, HZ0 + x / HX, klamp((y - 4) / 292, 0.f, 1.f));
		s = f.skimmer * .5f;
		return f.mitt * .7f;
	});
	al.clear();
	{
		const float L = .0072f, dz = L * .26f;
		int rad = 0;
		for (float z = HZ0 - L; z < HZ0 + 322 / HX; z += dz, rad++) {
			const float db = .0015f * .85f / .066f;
			for (float a = (rad & 1) * .5f * db; a < 1; a += db) {
				const float aa = klamp(a + db * .3f * t.g(), 0.f, 1.f), zz = z + dz * .4f * t.g();
				al.push_back({ zz, aa, huvudstil(art, zz + L * .7f, klamp(aa + .012f * brus3({ zz * 200, aa * 20, 3 }), 0.f, 1.f)) });
			}
		}
	}
	std::sort(al.begin(), al.end(), [](const St &p, const St &q) { return p.z > q.z; });
	for (const St &q : al) {
		stampla(k, 704 + (q.z - HZ0) * HX, 4 + q.a * 292, HX, 292 / .066f, false, .22f * t.klocka(), q.f, t, hram);
	}
	for (int y = 0; y < 302 * FIN; y++) { // näbbens färg där fjädrarna slutar
		for (int x = 704 * FIN; x < 1024 * FIN; x++) {
			const float z = HZ0 + ((x + .5f) / FIN - 704) / HX, a = klamp(((y + .5f) / FIN - 4) / 292, 0.f, 1.f);
			if (nabbkant(z, a)) {
				const V3 c = nabbfarg(art, 0, a, { a * .03f, 0, z });
				float *q = k.vid(x, y);
				q[0] = c.x, q[1] = c.y, q[2] = c.z, q[3] = 0;
			}
		}
	}
	k.ruta(704, 304, 320, 96, [&](float x, float y, float &) {
		const float tt = klamp((x - 8) / 304, 0.f, 1.f), a = klamp((y - 4) / 88, 0.f, 1.f);
		return nabbfarg(art, tt, a, { a * .03f, .01f, -.28f - tt * .055f });
	});
	// vingens täckfjädrar, rad för rad bakifrån och fram
	k.ruta(0, 402, 702, 204, [&](float x, float y, float &) { return tackstil(art, .030f + x / 700 * .320f, klamp((y - 2) / 192, 0.f, 1.f)).mitt * .7f; });
	const int aram[4] = { 0, 402, 702, 606 };
	static const float RAD[] = { .66f, .50f, .37f, .26f, .16f, .07f, -.02f };
	for (int r = 0; r < 7; r++) {
		const bool stora = r == 0;
		const float W = stora ? .0135f : (r < 3 ? .0125f : .0080f);
		for (float ut = .020f + (r & 1) * W * .36f; ut < .355f; ut += W * .72f) {
			const float korda = bland(.094f, .040f, mjuk(.18f, .34f, ut)), c = RAD[r] + .012f * t.g();
			Fj f = tackstil(art, ut, stora ? .8f : std::max(0.f, c + .12f));
			f.W = W * 1.05f;
			f.L = stora ? .36f * korda : (r < 3 ? .27f : .20f) * korda;
			stampla(k, (ut - .030f) / .320f * 700, 404 + c * 192, 192 / korda, 700 / .320f, true, -.10f + .06f * t.klocka(), f, t, aram);
		}
	}
	k.ruta(704, 402, 320, 104, [&](float x, float y, float &) { // fötterna: fjäll
		V3 c = art == KRICKA ? lin(98, 97, 92) : (art == KNIPA ? lin(222, 146, 44) : (art == GULDAND ? lin(240, 160, 40) : lin(230, 98, 34)));
		const Cell q = cell3({ x * .11f, y * .11f, art * 5.f }, 1.f, 3);
		return c * (.80f + .24f * mjuk(.62f, .30f, q.d) + .10f * (q.r - .5f)) * (art == KNIPA && x > 190 ? .45f : 1.f);
	});
	for (int r = 0; r < RUTOR; r++) {
		mala_penna(k, art, r);
	}
	if (visning) { // skimret syns bara i spelet, så förhandsbilden får det inmålat
		Duk v = k;
		const V3 a = art == KRICKA ? V3{ .02f, .30f, .13f } : (art == GULDAND ? V3{ .40f, .24f, .05f } : V3{ .02f, .26f, .12f }), b = art == KRICKA ? a : (art == GULDAND ? a : V3{ .03f, .07f, .42f });
		for (int y = 0; y < KS * FIN; y++) {
			for (int x = 0; x < KS * FIN; x++) {
				float *q = v.vid(x, y);
				const V3 &c = y > RY * FIN ? b : a;
				q[0] += c.x * q[3] * .6f, q[1] += c.y * q[3] * .6f, q[2] += c.z * q[3] * .6f;
			}
		}
		*visning = v.fardig(false);
	}
	return k.fardig(true);
}

// ---------------------------------------------------------------- formen

static void satt(Horn &h, float r, float g, float b, int del) {
	h.c1[0] = (uint8_t)(klamp(r, 0.f, 1.f) * 255.f + .5f), h.c1[1] = (uint8_t)(klamp(g, 0.f, 1.f) * 255.f + .5f), h.c1[2] = (uint8_t)(klamp(b, 0.f, 1.f) * 255.f + .5f), h.c1[3] = (uint8_t)del;
}
static void vikt(Horn &h, int a, int b, float w) { h.c0[0] = (uint8_t)a, h.c0[1] = (uint8_t)b, h.c0[2] = (uint8_t)(klamp(w, 0.f, 1.f) * 255.f + .5f); }
static void tri(Nat &m, uint32_t a, uint32_t b, uint32_t c) { // framsidan åt samma håll som riktningarna
	const V3 n = kryss(m.h[b].p - m.h[a].p, m.h[c].p - m.h[a].p);
	if (langd(n) < 1e-12f) {
		return;
	}
	if (dot(n, m.h[a].n + m.h[b].n + m.h[c].n) < 0) {
		std::swap(b, c);
	}
	m.hi.insert(m.hi.end(), { a, b, c });
}

static Snitt huvudet(int art) {
	Snitt s{
		{ { { -.2850f, .0692f }, { -.2790f, .0762f }, { -.2720f, .0826f }, { -.2620f, .0884f }, { -.2500f, .0916f }, { -.2380f, .0913f }, { -.2260f, .0880f }, { -.2120f, .0812f }, { -.1980f, .0738f } } },
		{ { { -.2850f, .0500f }, { -.2790f, .0474f }, { -.2700f, .0436f }, { -.2580f, .0400f }, { -.2440f, .0374f }, { -.2280f, .0348f }, { -.2120f, .0310f }, { -.1980f, .0270f } } },
		{ { { -.2850f, .0100f }, { -.2790f, .0122f }, { -.2720f, .0152f }, { -.2620f, .0186f }, { -.2500f, .0207f }, { -.2380f, .0212f }, { -.2260f, .0209f }, { -.2120f, .0207f }, { -.1980f, .0214f } } },
		{ { { -.2850f, .0590f }, { -.2500f, .0600f }, { -.2250f, .0560f }, { -.1980f, .0490f } } },
		{ { { -.29f, 2.2f }, { -.19f, 2.15f } } }, { { { -.29f, 2.1f }, { -.19f, 2.0f } } }, -.2850f, -.1980f
	};
	if (art == KNIPA) { // stort huvud med spetsig hjässa
		s.topp.p = { { -.2850f, .0690f }, { -.2790f, .0765f }, { -.2720f, .0840f }, { -.2620f, .0935f }, { -.2520f, .1005f }, { -.2420f, .1022f }, { -.2300f, .0960f }, { -.2160f, .0850f }, { -.1980f, .0740f } };
		s.bredd.p = { { -.2850f, .0104f }, { -.2790f, .0132f }, { -.2720f, .0168f }, { -.2620f, .0208f }, { -.2500f, .0232f }, { -.2380f, .0238f }, { -.2260f, .0234f }, { -.2120f, .0232f }, { -.1980f, .0240f } };
		s.nu.p = { { -.29f, 2.1f }, { -.25f, 1.75f }, { -.19f, 1.9f } };
	} else if (art == KRICKA) {
		for (auto &q : s.topp.p) {
			q.second += .0022f * mjuk(-.285f, -.262f, q.first);
		}
	}
	return s;
}
static const Snitt &bal() {
	static const Snitt s{
		{ { { -.1700f, .0420f }, { -.1520f, .0520f }, { -.1250f, .0620f }, { -.0850f, .0690f }, { -.0350f, .0712f }, { .0250f, .0675f }, { .0800f, .0580f }, { .1250f, .0460f }, { .1650f, .0335f }, { .2000f, .0235f } } },
		{ { { -.1700f, .0020f }, { -.1520f, -.0200f }, { -.1250f, -.0430f }, { -.0850f, -.0625f }, { -.0350f, -.0720f }, { .0200f, -.0705f }, { .0700f, -.0600f }, { .1100f, -.0430f }, { .1500f, -.0220f }, { .1800f, -.0060f }, { .2000f, .0040f } } },
		{ { { -.1700f, .0200f }, { -.1520f, .0350f }, { -.1250f, .0520f }, { -.0850f, .0660f }, { -.0350f, .0725f }, { .0250f, .0705f }, { .0800f, .0600f }, { .1250f, .0465f }, { .1650f, .0320f }, { .2000f, .0200f } } },
		{ { { -.1700f, .0200f }, { -.1200f, .0050f }, { -.0500f, -.0020f }, { .0500f, -.0010f }, { .1200f, .0070f }, { .2000f, .0140f } } },
		{ { { -.17f, 2.0f }, { .00f, 2.1f }, { .20f, 2.0f } } }, { { { -.17f, 2.0f }, { .00f, 2.15f }, { .20f, 2.0f } } }, -.1700f, .2000f
	};
	return s;
}

static void nabb(Nat &m, int art, int lod) {
	const Rad yc{ { { 0, .0560f }, { .3f, .0523f }, { .6f, .0494f }, { .85f, .0480f }, { 1, .0466f } } };
	Rad upp{ { { 0, .0166f }, { .15f, .0138f }, { .35f, .0099f }, { .6f, .0070f }, { .85f, .0057f }, { .95f, .0045f }, { 1, .0016f } } }, ner{ { { 0, .0080f }, { .3f, .0066f }, { .6f, .0053f }, { .85f, .0041f }, { .95f, .0027f }, { 1, .0009f } } },
			br{ { { 0, .0101f }, { .15f, .0094f }, { .35f, .0092f }, { .6f, .0108f }, { .8f, .0122f }, { .92f, .0106f }, { .98f, .0062f }, { 1, .0018f } } };
	float L = .0575f;
	if (art == KNIPA) { // kort och hög
		L = .0400f, upp.p = { { 0, .0176f }, { .25f, .0138f }, { .5f, .0098f }, { .8f, .0056f }, { .95f, .0034f }, { 1, .0010f } }, br.p = { { 0, .0112f }, { .4f, .0098f }, { .75f, .0086f }, { .93f, .0064f }, { 1, .0018f } };
	} else if (art == KRICKA) { // smal, jämnbred
		L = .0540f, br.p = { { 0, .0092f }, { .3f, .0080f }, { .7f, .0082f }, { .9f, .0076f }, { .98f, .0046f }, { 1, .0015f } };
	}
	const int NT = lod ? 3 : 13, NA = lod ? 6 : 18;
	const uint32_t o = (uint32_t)m.h.size();
	auto vid = [&](float t, float v) { // v runt, 0 underst
		const float c = -std::cos(v), s = std::sin(v), h = c > 0 ? upp(t) : ner(t);
		const float lapp = c < .02f ? .93f : 1.f; // underkäken ligger innanför
		const float y = c > 0 ? std::pow(c, .92f) : -std::pow(-c, .8f);
		return V3{ br(t) * lapp * (s < 0 ? -1.f : 1.f) * std::pow(std::fabs(s), .85f), yc(t) + y * h, -.2780f - L * t };
	};
	for (int i = 0; i <= NT; i++) {
		const float w = i / (float)NT, t = lod ? w : bland(w, 1 - (1 - w) * (1 - w), .55f);
		for (int j = 0; j <= NA; j++) {
			const float v = 2 * PI * j / NA;
			Horn h;
			h.p = vid(t, v);
			const float e = .02f;
			h.n = norm(kryss(vid(t, v + e) - vid(t, v - e), vid(std::min(1.f, t + e), v) - vid(std::max(0.f, t - e), v)), { 0, 1, 0 });
			if (dot(h.n, h.p - V3{ 0, yc(t), h.p.z }) < 0) {
				h.n = -h.n;
			}
			if (i == NT) {
				h.n = norm(h.n + V3{ 0, 0, -1.4f });
			}
			h.u = (704 + 8 + t * 304) / KS, h.v = (304 + 4 + (.5f - .5f * std::cos(v)) * 88) / KS;
			vikt(h, A_HUVUD, A_HUVUD, 1);
			h.c0[3] = (uint8_t)(255 * bland(.55f, 1.f, mjuk(-.9f, .1f, -std::cos(v))));
			satt(h, 0, 0, 0, D_NABB);
			m.h.push_back(h);
		}
	}
	for (int i = 0; i < NT; i++) {
		for (int j = 0; j < NA; j++) {
			const uint32_t q = o + (uint32_t)(i * (NA + 1) + j), r = q + (uint32_t)NA + 1;
			tri(m, q, q + 1, r);
			tri(m, q + 1, r + 1, r);
		}
	}
}

static void ogon(Nat &m, int art) {
	const Snitt h_ = huvudet(art);
	for (int s = -1; s < 2; s += 2) {
		constexpr int NA = 6, NB = 12;
		const float R = art == KNIPA ? .0058f : .0053f, z = -.2590f, y = art == KNIPA ? .0745f : .0695f;
		V3 c{ s * .010f, y, z };
		while (h_.vid(c) < -.0026f) {
			c.x += s * .0002f;
		}
		const uint32_t o = (uint32_t)m.h.size();
		for (int i = 0; i <= NA; i++) { // en halv kula som buktar ut åt sidan
			const float a = i / (float)NA * PI * .56f;
			for (int j = 0; j <= NB; j++) {
				const float b = 2 * PI * j / NB;
				Horn h;
				h.n = { s * std::cos(a), std::sin(a) * std::sin(b), std::sin(a) * std::cos(b) };
				h.p = c + h.n * R;
				h.u = h.v = 0;
				vikt(h, A_HUVUD, A_HUVUD, 1);
				h.c0[3] = 255;
				satt(h, i / (float)NA, .5f + .5f * h.n.y, .5f + .5f * h.n.z, D_OGA);
				m.h.push_back(h);
			}
		}
		for (int i = 0; i < NA; i++) {
			for (int j = 0; j < NB; j++) {
				const uint32_t q = o + (uint32_t)(i * (NB + 1) + j), r = q + NB + 1;
				tri(m, q, q + 1, r);
				tri(m, q + 1, r + 1, r);
			}
		}
	}
}

struct Penna {
	V3 bas;
	float v, L, W; // riktning (0 rakt ut från kroppen, 90 grader bakåt), längd, bredd
	int ruta, b0, b1;
	float w0, w1, spets; // hur mycket den följer b0 vid basen och i spetsen
	float bojd = .008f, fall = 0; // hur mycket den kröker sig nedåt, hur mycket den lutar
	int sort = D_PENNA;
	V3 upp{ 0, 1, 0 };
	float bak = 0; // lutar uppåt
};
static void penna(Nat &m, const Penna &q, float x, int lod) {
	static const float T0[8] = { 0, .24f, .48f, .70f, .84f, .93f, .98f, 1.f }, T1[4] = { 0, .60f, .90f, 1.f };
	const int N = lod ? 4 : 8;
	const float *T = lod ? T1 : T0;
	const V3 l = norm(V3{ x * std::cos(q.v), -q.fall + q.bak, std::sin(q.v) }), fram = V3{ x * std::sin(q.v), 0, -std::cos(q.v) }; // fram = ytterfanets håll
	V3 upp = norm(kryss(fram, l));
	if (dot(upp, q.upp) < 0) {
		upp = -upp;
	}
	const uint32_t o = (uint32_t)m.h.size();
	for (int i = 0; i < N; i++) {
		const float t = T[i], w = std::max(.02f, omkrets(t, q.spets));
		for (int j = -1; j < 2; j++) {
			Horn h;
			h.p = q.bas + l * (t * q.L) + fram * (j * w * q.W * .5f) - upp * (q.bojd * t * t) - upp * (std::fabs((float)j) * w * q.W * .055f);
			h.n = norm(upp + fram * (j * .24f) + l * (2 * q.bojd * t / q.L));
			h.u = (q.ruta * RB + RB * .5f + j * w * 29) / KS, h.v = (RY + 4 + t * (RH - 8)) / KS;
			vikt(h, q.b0, q.b1, bland(q.w0, q.w1, t));
			h.c0[3] = (uint8_t)(255 * bland(.55f, 1.f, mjuk(0.f, .55f, t)));
			satt(h, j * .5f + .5f, t, 0, q.sort);
			m.h.push_back(h);
		}
	}
	for (int i = 0; i + 1 < N; i++) {
		for (int j = 0; j < 2; j++) {
			const uint32_t a = o + (uint32_t)(i * 3 + j);
			tri(m, a, a + 1, a + 3);
			tri(m, a + 1, a + 4, a + 3);
		}
	}
}

static void vinge(Nat &m, int art, int s, int lod) { // s = 0 vänster, 1 höger
	const float x = s ? 1.f : -1.f, smal = art == KRICKA ? .93f : 1.f, kort = art == KNIPA ? .93f : 1.f;
	const int B = s ? A_H1 : A_V1;
	static const Rad fram{ { { .030f, -.052f }, { .060f, -.067f }, { .095f, -.081f }, { .130f, -.0885f }, { .165f, -.0915f }, { .200f, -.0925f }, { .232f, -.0910f }, { .260f, -.0855f }, { .290f, -.0800f }, { .318f, -.0735f }, { .350f, -.0630f } } };
	static const Rad bak{ { { .030f, .040f }, { .060f, .032f }, { .095f, .020f }, { .130f, .012f }, { .165f, .007f }, { .200f, .002f }, { .232f, -.005f }, { .260f, -.016f }, { .290f, -.029f }, { .318f, -.041f }, { .350f, -.0540f } } };
	static const Rad tjock{ { { .030f, .0200f }, { .095f, .0180f }, { .165f, .0145f }, { .232f, .0118f }, { .290f, .0078f }, { .350f, .0036f } } };
	static const Rad hojd{ { { .030f, .0490f }, { .095f, .0520f }, { .165f, .0540f }, { .232f, .0535f }, { .290f, .0525f }, { .350f, .0510f } } };
	auto yta = [&](float ut, float c, bool under) { // vingens profil: rund framkant, tunn bakkant
		const float z0 = fram(ut), k = (bak(ut) - z0) * smal, T = tjock(ut), prof = 2.6f * std::sqrt(std::max(c, 0.f)) * (1 - c), valv = k * .060f * std::sin(PI * std::pow(c, .8f));
		return V3{ x * ut, hojd(ut) + valv + T * prof * (under ? -.36f : .64f) - .0035f * c, z0 + k * c };
	};
	auto yta_vikt = [&](Horn &h, float ut, float c) {
		if (ut < .110f) {
			vikt(h, B, A_KROPP, bland(.42f, 1.f, mjuk(.030f, .110f, ut)) * bland(1.f, .72f, c * mjuk(.12f, .04f, ut)));
		} else if (ut < .285f) {
			vikt(h, B + 1, B, mjuk(.200f, .275f, ut));
		} else {
			vikt(h, B + 2, B + 1, .75f * mjuk(.300f, .372f, ut));
		}
	};
	const int NX = lod ? 6 : 16, NC = lod ? 2 : 7;
	for (int under = 0; under < 2; under++) {
		const uint32_t o = (uint32_t)m.h.size();
		for (int i = 0; i <= NX; i++) {
			const float ut = bland(.030f, .348f, i / (float)NX);
			for (int j = 0; j <= NC; j++) {
				const float w = j / (float)NC, c = w * w * .35f + w * .65f, e = .004f, ec = .03f;
				Horn h;
				h.p = yta(ut, c, under);
				const float ca = std::max(.0008f, c - ec), cb = std::min(1.f, c + ec);
				h.n = norm(kryss(yta(ut + e, std::max(c, .004f), under) - yta(ut - e, std::max(c, .004f), under), yta(ut, cb, under) - yta(ut, ca, under)));
				if ((h.n.y < 0) != (under == 1) && c > .05f) {
					h.n = -h.n;
				}
				if (j == 0) {
					h.n = norm(V3{ 0, under ? -.25f : .25f, -1 });
				}
				h.u = (ut - .030f) / .320f * 700 / KS, h.v = (404 + c * 192) / KS;
				yta_vikt(h, ut, c);
				h.c0[3] = (uint8_t)(255 * (under ? bland(.62f, .85f, mjuk(.05f, .16f, ut)) : bland(.70f, 1.f, mjuk(.04f, .09f, ut))));
				satt(h, .5f, c, (float)under, D_ARM);
				m.h.push_back(h);
			}
		}
		for (int i = 0; i < NX; i++) {
			for (int j = 0; j < NC; j++) {
				const uint32_t q = o + (uint32_t)(i * (NC + 1) + j), r = q + (uint32_t)NC + 1;
				tri(m, q, q + 1, r);
				tri(m, q + 1, r + 1, r);
			}
		}
	}
	const float G = PI / 180, bredare = lod ? 1.9f : 1.f;
	const int steg_ = lod ? 2 : 1;
	for (int i = 0; i < 10; i += steg_) { // handpennorna, innerst till ytterst
		const float t = std::min(9, i + (lod ? 1 : 0)) / 9.f, ut = .243f + .092f * t;
		static const Rad langd_{ { { 0, .124f }, { .25f, .143f }, { .5f, .164f }, { .75f, .181f }, { .9f, .186f }, { 1, .178f } } };
		Penna p;
		p.bas = { x * ut, hojd(ut) + .0042f - .0004f * i, bland(fram(ut), bak(ut), .52f) };
		p.v = (81 - 66 * std::pow(t, .90f)) * G, p.L = langd_(t) * kort, p.W = bland(.0300f, .0215f, t) * bredare * smal, p.spets = t > .85f ? .75f : (t > .5f ? .55f : .20f);
		p.ruta = i > 7 ? 0 : (i > 4 ? 1 : (i > 1 ? 2 : 3));
		p.bojd = .009f, p.fall = .012f;
		if (i < 4) {
			p.b0 = B + 1, p.b1 = B, p.w0 = p.w1 = .52f + .12f * i;
		} else {
			p.b0 = B + 2, p.b1 = B + 1, p.w0 = .10f + .06f * (i - 4), p.w1 = .45f + .10f * (i - 4);
		}
		penna(m, p, x, lod);
	}
	for (int i = 0; i < 10; i += steg_) { // armpennorna, ytterst till innerst
		const float t = i / 9.f, ut = bland(.232f, .098f, t);
		Penna p;
		p.bas = { x * ut, hojd(ut) + .0030f + .0004f * i, bland(fram(ut), bak(ut), .50f) };
		p.v = bland(84.f, 99.f, t) * G, p.L = bland(.116f, .122f, t) * smal, p.W = .0265f * bredare, p.spets = 0;
		p.ruta = i < 2 ? 4 : (i < 5 ? 5 : (i < 8 ? 6 : 7));
		p.bojd = .010f, p.fall = .02f;
		if (i < 3) {
			p.b0 = B + 1, p.b1 = B, p.w0 = p.w1 = .36f - .12f * i;
		} else {
			p.b0 = B, p.b1 = A_KROPP, p.w0 = 1, p.w1 = 1 - .20f * mjuk(.5f, 1.f, t);
		}
		penna(m, p, x, lod);
	}
	for (int i = 0; i < 4; i += steg_) { // de långa fjädrarna vid armbågen
		const float t = i / 3.f, ut = bland(.088f, .060f, t);
		Penna p;
		p.bas = { x * ut, hojd(ut) + .0090f + .0012f * i, bland(-.020f, -.030f, t) };
		p.v = bland(97.f, 104.f, t) * G, p.L = bland(.122f, .136f, t) * smal, p.W = .034f * (lod ? 1.4f : 1.f), p.spets = .45f;
		p.ruta = i < 2 ? 8 : 9, p.bojd = .012f, p.fall = .05f;
		p.b0 = B, p.b1 = A_KROPP, p.w0 = .85f - .10f * i, p.w1 = .70f - .13f * i;
		penna(m, p, x, lod);
	}
	for (int i = 0; i < 6 && !lod; i++) { // skulderfjädrarna ligger över vingens fäste
		const float t = i / 5.f;
		Penna p;
		p.bas = { x * bland(.044f, .026f, t), bland(.0640f, .0705f, t), bland(-.062f, -.030f, std::fmod(i * .37f, 1.f)) };
		p.v = bland(82.f, 90.f, t) * G, p.L = bland(.078f, .092f, t), p.W = .026f, p.spets = .60f;
		p.ruta = i < 3 ? 13 : 14, p.bojd = .011f, p.fall = .05f, p.sort = D_STJART;
		p.upp = norm(V3{ x * .5f, 1, 0 });
		p.b0 = A_KROPP, p.b1 = B, p.w0 = 1, p.w1 = bland(.80f, 1.f, t);
		penna(m, p, x, lod);
	}
	for (int i = 0; i < 3 && !lod; i++) { // tumvingen
		const float ut = .238f + .010f * i;
		Penna p;
		p.bas = { x * ut, hojd(ut) + .0068f - .0012f * i, fram(ut) + .006f };
		p.v = bland(34.f, 14.f, i / 2.f) * G, p.L = bland(.042f, .054f, i / 2.f), p.W = .0135f, p.spets = .5f, p.ruta = 15, p.bojd = .003f, p.fall = .02f;
		p.b0 = B + 1, p.b1 = B, p.w0 = p.w1 = .85f;
		penna(m, p, x, lod);
	}
}

static Nat anden(int art, int lod) {
	Form f;
	f.ben = A_KROPP;
	f.k = .030f;
	const Snitt hu = huvudet(art);
	const float rund = art == KNIPA ? 1.05f : 1.f;
	f.fn([rund](V3 p) { return bal().vid({ p.x / rund, p.y, p.z }); }, { 0, 0, .015f }, .215f);
	f.ben = A_HALS;
	f.k = .034f;
	const float hr = art == KNIPA ? 1.18f : (art == KRICKA ? 1.08f : 1.f);
	f.kon({ 0, .020f, -.118f }, { 0, .0535f, -.208f }, .0430f * std::sqrt(hr), .0225f * hr);
	f.ben = A_HUVUD;
	f.k = .014f;
	f.fn([&hu](V3 p) { return hu.vid(p); }, { 0, .058f, -.242f }, .060f);
	const Form kropp = f;
	auto leder = [](Horn &h) {
		const float z = h.p.z, hv = mjuk(-.206f, -.234f, z), ha = mjuk(-.108f, -.172f, z);
		if (z < -.206f) {
			vikt(h, A_HUVUD, A_HALS, hv);
		} else if (z < -.100f) {
			vikt(h, A_HALS, A_KROPP, ha);
		} else {
			vikt(h, A_STJART, A_KROPP, .85f * mjuk(.135f, .195f, z));
		}
	};
	Nat a = gor(f, f, lod ? .0125f : .0050f, lod ? 340 : 2300, lod ? .0025f : .0010f, .003f, .09f, [&](Horn &h) {
		leder(h);
		satt(h, .5f, .5f, 0, D_KROPP);
	});
	Nat m; // huvudet har en egen, finare ruta i kartan: hörnen i skarven dubbleras
	{
		std::map<std::pair<uint32_t, int>, uint32_t> ny;
		for (size_t t = 0; t < a.hi.size(); t += 3) {
			const float z = (a.h[a.hi[t]].p.z + a.h[a.hi[t + 1]].p.z + a.h[a.hi[t + 2]].p.z) / 3;
			const int del = z < -.213f;
			for (int k = 0; k < 3; k++) {
				const auto nyckel = std::make_pair(a.hi[t + (size_t)k], del);
				auto i = ny.find(nyckel);
				if (i == ny.end()) {
					Horn h = a.h[nyckel.first];
					del ? uv_huvud(h) : uv_kropp(h);
					i = ny.emplace(nyckel, (uint32_t)m.h.size()).first;
					m.h.push_back(h);
				}
				m.hi.push_back(i->second);
			}
		}
	}
	nabb(m, art, lod);
	if (!lod) {
		ogon(m, art);
	}
	vinge(m, art, 0, lod);
	vinge(m, art, 1, lod);
	const int SF = lod ? 5 : 14;
	for (int i = 0; i < SF; i++) { // stjärten, som en solfjäder
		const float u = SF > 1 ? i / (SF - 1.f) * 2 - 1 : 0.f, au = std::fabs(u);
		Penna p;
		p.bas = { u * .017f, .0190f - .0040f * au + .0006f * (i & 1), .146f };
		p.v = PI / 2 - std::fabs(u) * .36f * 1.f, p.L = bland(art == KNIPA ? .112f : .098f, .080f, au * au), p.W = lod ? .044f : .024f, p.spets = .35f;
		p.ruta = au > .55f ? 10 : 11, p.b0 = A_STJART, p.b1 = A_KROPP, p.w0 = .75f, p.w1 = 1, p.sort = D_STJART, p.bojd = .002f, p.fall = .045f;
		penna(m, p, u < 0 ? -1.f : 1.f, lod);
	}
	if (!lod && (art == GRASAND || art == GULDAND)) { // andrakens svarta lockar
		for (int s = -1; s < 2; s += 2) {
			constexpr int NL = 14, NR = 6;
			const uint32_t o = (uint32_t)m.h.size();
			V3 fast{ s * .0055f, .070f, .134f + (s > 0 ? .006f : 0.f) };
			while (bal().vid(fast) > 0 && fast.y > -.05f) {
				fast.y -= .0004f;
			}
			fast.y -= .0035f;
			const float R = s > 0 ? .0125f : .0108f;
			auto kurva = [&](float t) { // först bakåt längs ryggen, sedan upp och runt
				if (t < .30f) {
					return fast + V3{ 0, .0045f * t / .30f, .026f * t / .30f };
				}
				const float v = (t - .30f) / .70f * 4.7f, r = R * (1 - .36f * (t - .30f) / .70f);
				return fast + V3{ s * .0045f * (t - .30f), .0045f + R - r * std::cos(v), .026f + r * std::sin(v) };
			};
			for (int i = 0; i <= NL; i++) {
				const float t = i / (float)NL, tj = .0021f * std::sqrt(std::max(.02f, 1 - t * t * t)), br = .0044f * std::sqrt(std::max(.02f, 1 - t * t * t * t));
				const V3 l = norm(kurva(std::min(1.f, t + .02f)) - kurva(std::max(0.f, t - .02f))), ut = norm(kryss(l, { 1, 0, 0 }));
				for (int j = 0; j <= NR; j++) {
					const float v = 2 * PI * j / NR;
					Horn h;
					h.p = kurva(t) + V3{ br * std::cos(v), 0, 0 } + ut * (tj * std::sin(v));
					h.n = norm(V3{ std::cos(v) * tj, 0, 0 } + ut * (std::sin(v) * br));
					h.u = (12 * RB + 32 + std::cos(v) * 14) / (float)KS, h.v = (RY + 40 + t * 300) / (float)KS;
					vikt(h, A_STJART, A_KROPP, .8f);
					h.c0[3] = (uint8_t)(150 + 100 * t);
					satt(h, .5f, t, 0, D_STJART);
					m.h.push_back(h);
				}
			}
			for (int i = 0; i < NL; i++) {
				for (int j = 0; j < NR; j++) {
					const uint32_t q = o + (uint32_t)(i * (NR + 1) + j), r = q + NR + 1;
					tri(m, q, q + 1, r);
					tri(m, q + 1, r + 1, r);
				}
			}
		}
	}
	for (int s = 0; s < 2 && !lod; s++) { // fötterna, bakåtsträckta med hopfällda tår
		const float x = s ? 1.f : -1.f;
		Form g;
		g.k = .005f;
		g.kon({ x * .030f, -.0480f, .078f }, { x * .0305f, -.0470f, .122f }, .0062f, .0040f);
		g.kon({ x * .0305f, -.0470f, .122f }, { x * .0310f, -.0420f, .158f }, .0038f, .0031f);
		for (int t = -1; t < 2; t++) {
			g.kon({ x * .0310f, -.0418f, .156f }, { x * .0310f + t * .0125f, -.0375f, .208f - std::abs(t) * .006f }, .0032f, .0015f);
			g.kon({ x * .0310f + t * .0060f, -.0396f, .180f }, { x * .0310f + t * .0118f, -.0372f, .200f }, .0016f, .0010f); // simhuden
		}
		g.kon({ x * .0305f, -.0430f, .160f }, { x * .0275f, -.0480f, .170f }, .0022f, .0010f); // baktån
		Nat q = gor(g, g, .0024f, 320, .0011f, .0010f, .02f, [&](Horn &h) {
			h.u = (704 + 10 + klamp((h.p.z - .070f) / .150f, 0.f, 1.f) * 300) / KS, h.v = (404 + 50 + klamp(h.p.y + .043f + (h.p.x - x * .031f), -.02f, .02f) * 2000) / KS;
			satt(h, .5f, .5f, 0, D_FOT);
		});
		for (Horn &h : q.h) {
			vikt(h, s ? A_FH : A_FV, A_KROPP, 1);
		}
		m.lagg(q);
	}
	std::printf("    %s%s: %zu trianglar, %zu hörn\n", NAMN[art], lod ? " långt bort" : "", m.hi.size() / 3, m.h.size());
	std::fflush(stdout);
	return m;
}

int main(int antal, char **arg) {
	if (antal < 2) {
		std::printf("anderna <utmapp>\n");
		return 1;
	}
	const std::string ut = std::string(arg[1]) + "/";
	std::printf("Änderna\n");
	std::ofstream f(ut + "anderna.dat", std::ios::binary);
	const float H = PI / 2;
	for (int art = 0; art < ARTER; art++) {
		Bild visning;
		mala(art, &visning).skriv(ut + "and_" + NAMN[art] + ".rgba");
		if (art == GULDAND) { // samma form som gräsanden
			continue;
		}
		const Nat m = anden(art, 0), l = anden(art, 1);
		skriv(f, std::string("and_") + NAMN[art], m);
		skriv(f, std::string("and_") + NAMN[art] + "_langt", l);
		Visa v;
		v.d.push_back({ &m, &visning, nullptr, 2 });
		v.rita(ut + "and_" + NAMN[art] + ".ppm", { 0, .01f, -.03f }, 1.08f, { { .35f, 1.15f }, { H + .35f, .12f }, { PI - .6f, -.35f } }, 620, .62f);
		v.rita(ut + "nara_" + NAMN[art] + ".ppm", { 0, .045f, -.235f }, .24f, { { H, .05f }, { PI - .55f, .2f }, { H, .9f } }, 520, .8f);
	}
	return 0;
}
