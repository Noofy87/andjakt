// Eget rum: flyger änderna in och ut genom öppningen, går de fria från spelarens huvud, och flyger de mjukt hela vägen?
#include "../src/karna.h"
#include "../src/mark.h"
#include "prov.h"
using namespace jakt;

int main() {
	Slump sl;
	sl.s = 4711;
	const float V = -2.4f, dt = 1 / 90.f;
	int ander = 0, besok = 0, pass = 0, fel_vagg = 0, fel_rum = 0;
	float x_max = 0, h_min = 9, h_max = 0, nara_st = 9, nara_si = 9, tak = 0, golv = 9, hopp = 0, kraft = 0, kraft_fri = 0, vrid = 0, vrid_nara = 0, vrid_fri = 0, fart_max = 0, fart_min = 99, djup = 99;
	double inne_tid = 0;
	for (int i = 0; i < 4000; i++) {
		Varld v;
		v.s.s = 13u + i * 7919u;
		v.rum = true;
		v.vagg_z = V;
		v.sektor = .50f;
		const int art = i % 5;
		const float x = (i & 1 ? 1 : -1) * (.6f + 2.4f * sl.f());
		v.ny_and(art, { x, VATTEN_Y + .05f, -16.5f + 5.5f * sl.f() }, .2f, 14.f, .85f + .9f * sl.f());
		ander++;
		int64_t t = 1000000 * MS;
		Fagel &g = v.f[0];
		V3 p0 = g.p, v0 = g.v;
		Kv q0 = g.q;
		bool forra = false, var_inne = false;
		for (int b = 0; b < 90 * 24 && g.pa; b++) {
			t += 11111111;
			v.steg(dt, t);
			if (!g.pa) {
				break;
			}
			const bool inne = g.p.z > V;
			const float h = g.p.y - GOLV_RUM;
			if (b > 40) {
				hopp = std::max(hopp, langd(g.p - p0 - (g.v + v0) * (.5f * dt)));
				const float a = langd(g.v - v0) / dt;
				(g.runda == 2 ? kraft : kraft_fri) = std::max(g.runda == 2 ? kraft : kraft_fri, a);
				const float c = std::min(1.f, std::fabs(g.q.x * q0.x + g.q.y * q0.y + g.q.z * q0.z + g.q.w * q0.w));
				float &hur = g.runda != 2 ? vrid_fri : g.p.z > V - 3.f ? vrid_nara : vrid;
				hur = std::max(hur, 2 * std::acos(c) / dt * 180 / PI);
				if (g.runda != 2) {
					djup = std::min(djup, V - g.p.z);
				}
			}
			if (inne != forra) {
				pass++;
				const float u = (V - p0.z) / (g.p.z - p0.z);
				const V3 k = bland(p0, g.p, u);
				const float kh = k.y - GOLV_RUM;
				x_max = std::max(x_max, std::fabs(k.x));
				h_min = std::min(h_min, kh);
				h_max = std::max(h_max, kh);
				fel_vagg += std::fabs(k.x) > 1.70f - .50f || kh < .35f + .45f || kh > 2.40f - .40f; // hela vingbredden ska få plats
			}
			if (inne) {
				var_inne = true;
				inne_tid += dt;
				nara_st = std::min(nara_st, langd(g.p - V3{ 0, 1.62f + GOLV_RUM, 0 }));
				nara_si = std::min(nara_si, langd(g.p - V3{ 0, 1.18f + GOLV_RUM, 0 }));
				tak = std::max(tak, h);
				golv = std::min(golv, h);
				fart_max = std::max(fart_max, langd(g.v));
				fart_min = std::min(fart_min, langd(g.v));
			}
			forra = inne;
			p0 = g.p;
			v0 = g.v;
			q0 = g.q;
		}
		besok += var_inne;
		fel_rum += forra; // ska aldrig bli kvar inne
	}
	std::printf("%d änder, %d besök i rummet (%.0f %%), %d passager, %d utanför öppningen, %d kvar inne\n", ander, besok, 100.0 * besok / ander, pass, fel_vagg, fel_rum);
	std::printf("genom öppningen: högst %.2f m från mitten, höjd %.2f till %.2f m (hålet är ±1,70 och 0,35 till 2,40)\n", x_max, h_min, h_max);
	std::printf("inne: %.1f s per besök, %.1f till %.1f m/s, höjd %.2f till %.2f m, som närmast %.2f m från ögat (stående) och %.2f m (sittande)\n", inne_tid / std::max(1, besok), fart_min, fart_max, golv, tak, nara_st, nara_si);
	std::printf("mjukhet: största hopp %.4f m, sidkraft på kurvan %.0f m/s² (fri flykt %.0f), vridning %.0f grader/s nära och %.0f längre bort (fri flykt %.0f). Fri flykt som närmast %.1f m från väggen\n", hopp, kraft, kraft_fri, vrid_nara, vrid, vrid_fri, djup);

	// Skjuten på kurvan: faller den in genom öppningen eller stannar den på sin sida om väggen?
	int skjutna = 0, inne = 0, ute = 0, genom = 0;
	for (int i = 0; i < 6000; i++) {
		Varld v;
		v.s.s = 5u + i * 104729u;
		v.rum = true;
		v.vagg_z = V;
		v.sektor = .50f;
		v.ny_and(i % 4, { (i & 1 ? 1.f : -1.f) * 2.f, VATTEN_Y + .05f, -13.f }, .1f, 30.f, 1.f);
		Fagel &g = v.f[0];
		int64_t t = 1000 * MS;
		const float vid = V - 3.5f + 5.f * sl.f(); // när den passerar här skjuts den
		const bool in = i & 2;
		bool skjuten = false;
		V3 p0 = g.p;
		for (int b = 0; b < 90 * 26 && g.pa; b++) {
			t += 11111111;
			v.steg(dt, t);
			if (!skjuten && b < 90 * 20 && g.runda == 2 && (in ? p0.z < vid && g.p.z >= vid : p0.z > vid && g.p.z <= vid)) {
				Skott s;
				s.t = t;
				s.typ = V_PISTOL;
				s.nr = 1;
				s.fran = { 0, 1.35f, .2f };
				s.rikt = norm(g.p - s.fran);
				s.po = { s.fran, fran_till({ 0, 0, -1 }, s.rikt) };
				v.skott(s);
				skjuten = g.lage == F_TRAFFAD;
				skjutna += skjuten;
			}
			if (skjuten && (p0.z > V) != (g.p.z > V)) {
				const float h = g.p.y - GOLV_RUM;
				genom += std::fabs(g.p.x) > 1.70f || h < .35f || h > 2.40f;
			}
			p0 = g.p;
			if (g.lage == F_NERE) {
				(g.p.z > V ? inne : ute)++;
				break;
			}
		}
	}
	std::printf("skjutna på kurvan: %d, landade inne %d, ute %d, genom väggen %d\n", skjutna, inne, ute, genom);
	const bool ok = besok > ander / 5 && !fel_vagg && !fel_rum && !genom && skjutna == inne + ute && skjutna > 500 && nara_st > .95f && tak < 2.25f && hopp < .02f && vrid_nara < 400 && vrid < std::max(500.f, vrid_fri) && djup > 1.5f;
	std::printf(ok ? "ok\n" : "FEL\n");
	return ok ? 0 : 1;
}
