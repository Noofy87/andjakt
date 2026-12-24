#include "../src/karna.h"
#include "prov.h"
using namespace jakt;
int main() {
	Slump sl;
	double vt = 0, avs = 0, led = 0; int n = 0, hist[8] = {};
	for (int i = 0; i < 200; i++) {
		Varld v; v.s.s = 77u + i * 7919u;
		const float az = sl.pm() * .7f, r = 12 + 8 * sl.f();
		v.ny_and(i % 3, { std::sin(az) * r, VATTEN_Y, -std::cos(az) * r }, .5f, 7.f, 1.1f);
		int64_t t = 1000000 * MS;
		for (int b = 0; b < 90 * 6; b++) {
			t += 11111111; v.steg(1 / 90.f, t);
			const Fagel &g = v.f[0];
			if (g.pa && g.lage >= F_LYFTER && g.lage <= F_FLYR && b > 120 && b % 45 == 0) {
				const V3 d = norm(g.p - V3{ 0, 1.45f, 0 });
				const float vp = langd(g.v - d * dot(g.v, d)), a = langd(g.p), l = vp * hageltid(HAGELFART, a);
				vt += vp; avs += a; led += l; n++; hist[std::min(7, (int)(l / .1f))]++;
			}
		}
	}
	std::printf("medel tvärfart %.1f m/s, avstånd %.1f m, framförhållning %.2f m\n", vt / n, avs / n, led / n);
	for (int i = 0; i < 8; i++) std::printf("%.1f-%.1f m: %d\n", i * .1, i * .1 + .1, hist[i]);
	// En and som flyger rakt åt sidan på 20 m: träff med och utan framförhållning
	for (float fram : { 0.f, .5f, 1.f, 1.5f }) for (float avst : { 12.f, 20.f, 28.f }) {
		int tr = 0;
		for (int i = 0; i < 100; i++) {
			Varld v; v.s.s = 5u + i * 77u;
			v.ny_and(0, { 0, VATTEN_Y, -avst }, 0, 30, 1);
			Fagel &g = v.f[0];
			int64_t t = 1000 * MS;
			g.lage = F_FLYGER; g.p = { 0, 6, -avst };
			auto tvinga = [&] { g.v = { 11, 0, 0 }; g.a = {}; g.t_mal = 9; g.t_ryck = 9; g.ryck = {}; g.mal = g.p + V3{ 50, 0, 0 }; };
			for (int b = 0; b < 20; b++) { tvinga(); t += 11111111; v.steg(1 / 90.f, t); }
			tvinga();
			Skott s; s.t = t; s.typ = V_HAGEL; s.nr = 1; s.fran = { 0, 1.45f, 0 };
			s.rikt = norm(g.p + g.v * (hageltid(HAGELFART, langd(g.p)) * fram) - s.fran);
			s.po = { s.fran, fran_till({ 0, 0, -1 }, s.rikt) };
			v.skott(s);
			for (int b = 0; b < 25; b++) { if (g.lage == F_FLYGER) tvinga(); t += 11111111; v.steg(1 / 90.f, t); }
			Varldshandelse w; while (v.ta(w)) tr += w.typ == W_TRAFF;
		}
		std::printf("framförhållning %.1f på %.0f m: %d %%\n", fram, avst, tr);
	}
}
