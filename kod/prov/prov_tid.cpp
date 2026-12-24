// Headsetet räknar alltid ut en bild som visas först om en stund, 20 till 50 ms senare. Skottet däremot går nu. Här provas att
// skotten räknas rätt ändå, i headsetets riktiga takt: skyltarna i menyn, tavlorna, duvorna och änderna, nära och långt bort.
#include "../src/karna.h"
#include "prov.h"
#include <cstring>
#include <memory>
using namespace jakt;

static const char *VAPEN[] = { "pistol", "drilling", "bockbössa", "sida vid sida", "halvautomat" };
static Slump sl;

struct Fall {
	double hz, fram; // bilder i sekunden, och hur långt fram bilden visas (ms)
	int hack; // en bild som tar extra lång tid när skottet går (ms)
};
static const Fall FALL[] = { { 90, 0, 0 }, { 90, 15, 0 }, { 90, 25, 0 }, { 90, 35, 0 }, { 90, 45, 0 }, { 90, 60, 0 }, { 72, 40, 0 }, { 120, 30, 0 },
	{ 120, 50, 0 }, { 45, 60, 0 }, { 90, 35, 70 }, { 90, 35, 140 }, { 90, 35, 400 } };

enum Vad { SKYLT, FOLJ, AND, DUVA };

// Ett skott mot något på ett visst avstånd. true = träff.
static bool ett(const Fall &q, int typ, Vad vad, float avst, float &fel) {
	auto vp = std::make_unique<Varld>();
	Varld &v = *vp;
	v.s.s = 5u + (uint32_t)(sl.f() * 1e6f);
	const int64_t per = (int64_t)(1e9 / q.hz), fram = (int64_t)(q.fram * 1e6);
	int64_t nu = 100000000 * MS, sist = 0;
	const V3 oga{ .05f, 1.45f, -.3f }, start{ sl.pm() * avst * .2f, 1.6f + sl.f() * .1f * avst, -avst };
	const V3 fart = vad == AND ? V3{ 11, 0, 0 } : (vad == DUVA ? V3{ 4, 1, -14 } : (vad == FOLJ ? V3{ 1.6f, 0, 0 } : V3{}));
	const int64_t t0 = nu + 14 * per; // här är målet i start
	auto plats = [&](int64_t t) { return start + fart * ((t - t0) * 1e-9f); };
	if (vad == AND) {
		v.ny_and(0, { 0, VATTEN_Y, -avst }, 0, 30, 1);
		v.f[0].lage = F_FLYGER;
	} else if (vad == DUVA) {
		v.ny_duva(start, fart);
	}
	const int64_t skottet = t0 + (int64_t)(sl.f() * per); // någonstans mellan två bilder
	bool skjutet = false, traff = false;
	fel = 0;
	for (int b = 0; b < 60; b++) {
		nu += per + (b == 15 ? q.hack * MS : 0);
		const int64_t visas = nu + fram;
		if (!skjutet && nu >= skottet) {
			skjutet = true;
			V3 mal = plats(skottet);
			if (typ != V_PISTOL) {
				for (int z = 0; z < 4; z++) {
					mal = plats(skottet + (int64_t)(hageltid(HAGELFART, langd(mal - oga)) * 1e9f));
				}
			}
			Skott s;
			s.t = skottet;
			s.typ = typ;
			s.nr = 1;
			s.fran = s.mynning = oga;
			s.rikt = norm(mal - oga);
			s.po = { oga, fran_till({ 0, 0, -1 }, s.rikt) };
			v.skott(s);
		}
		float dt = 1.f / (float)q.hz;
		if (sist && visas - sist < 100 * MS) { // som i Jaktkarna::steg
			dt = (visas - sist) * 1e-9f;
		}
		sist = visas;
		// Målet hålls på sin bana, så att facit är känt.
		if (vad == AND && v.f[0].lage == F_FLYGER) {
			Fagel &g = v.f[0];
			g.p = plats(visas) - fart * klamp(dt, 0.f, .05f);
			g.v = fart;
			g.a = g.ryck = {};
			g.t_mal = g.t_ryck = 9;
			g.mal = g.p + V3{ 50, 0, 0 };
		} else if (vad == DUVA && v.d[0].hel) {
			v.d[0].p = plats(visas) - fart * klamp(dt, 0.f, .05f);
			v.d[0].v = fart;
		}
		v.steg(dt, visas);
		if (vad == SKYLT || vad == FOLJ) {
			v.satt_tavla(7, { plats(visas), {} }, vad == FOLJ, .85f, .17f, true, visas);
			if (vad == FOLJ) {
				v.satt_tavla(7, { plats(visas), {} }, true, .25f, .25f, true, visas);
			}
		}
		Varldshandelse w;
		while (v.ta(w)) {
			if (w.typ == W_TAVLA || w.typ == W_TRAFF || w.typ == W_DUVA) {
				traff = true;
				fel = w.typ == W_TAVLA ? std::hypot(w.a, w.b) : 0.f;
			}
		}
	}
	return traff;
}

static void rad(const char *namn, Vad vad, float avst, float hogst) {
	for (int typ = 0; typ < V_ANTAL; typ++) {
		int traff = 0, n = 0;
		float varst = 0;
		std::string bom;
		for (const Fall &q : FALL) {
			int har = 0;
			const int antal = 24;
			for (int i = 0; i < antal; i++) {
				float fel;
				har += ett(q, typ, vad, avst, fel);
				varst = std::max(varst, fel);
			}
			traff += har;
			n += antal;
			if (har < antal) {
				char t[60];
				std::snprintf(t, sizeof t, " [%.0f/s +%.0f ms%s: %d av %d]", q.hz, q.fram, q.hack ? " hack" : "", har, antal);
				bom += t;
			}
		}
		char t[90];
		std::snprintf(t, sizeof t, "%s, %s på %.1f m", VAPEN[typ], namn, avst);
		krav(traff == n && varst < hogst, t, "%.0f av %.0f", traff, n);
		if (varst >= hogst) {
			std::printf("         träffpunkten fel med %.1f mm\n", varst * 1000);
		}
		if (!bom.empty()) {
			std::printf("        %s\n", bom.c_str());
		}
	}
}

int main() {
	std::printf("Skottet går nu, bilden visas snart\n");
	for (float a : { 2.f, 5.f, 5.7f, 15.f, 30.f }) {
		rad("skylt", SKYLT, a, .012f);
	}
	for (float a : { 5.f, 12.f }) {
		rad("rörlig tavla", FOLJ, a, .035f);
	}
	for (float a : { 2.5f, 5.f, 10.f, 20.f }) {
		rad("and", AND, a, 1.f);
	}
	for (float a : { 4.f, 8.f, 15.f }) {
		rad("lerduva", DUVA, a, 1.f);
	}
	std::printf(s_fel ? "\n%d FEL\n" : "\nallt ok\n", s_fel);
	return s_fel ? 1 : 0;
}
