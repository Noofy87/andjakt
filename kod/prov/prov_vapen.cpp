// Prov: avtryckaren, siktet, svepen, framförhållningen, omladdningen och svårigheten. Körs på datorn utan headset.
#include "../src/karna.h"
#include "prov.h"

using namespace jakt;

static const char *VAPEN[V_ANTAL] = { "pistol", "drilling", "bockbössa", "sida vid sida", "halvautomat" };

static HandIn hand(V3 p, V3 rikt, float roll = 0) {
	HandIn h;
	const V3 z = norm(-rikt), x = norm(kryss({ 0, 1, 0 }, z)), y = kryss(z, x);
	const float t = x.x + y.y + z.z;
	Kv q;
	if (t > 0) {
		const float s = std::sqrt(t + 1) * 2;
		q = { (y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, .25f * s };
	} else {
		q = fran_till({ 0, 0, -1 }, norm(rikt));
	}
	h.q = kvnorm(mul(q, axelvinkel({ 0, 0, 1 }, roll)));
	h.p = p;
	h.ok = true;
	return h;
}

// Siktlinjen måste gå genom både skåran och kornet, och träffen ligga på linjen på alla avstånd.
static void traffpunkt() {
	std::printf("Träffpunkten mot siktet\n");
	Vapen v;
	Slump sl;
	for (int typ = 0; typ < V_ANTAL; typ++) {
		const VapenMatt &m = vapenmatt(typ);
		VapenPar p;
		p.typ = typ;
		p.vinkel = .21f;
		p.sida = -.03f;
		p.flytt = { .004f, -.01f, .02f };
		v.satt(p);
		float varst[3] = {};
		const float avst[3] = { 5, 15, 30 };
		for (int i = 0; i < 400; i++) {
			HandIn in[2];
			in[1] = hand({ .2f + .2f * sl.pm(), 1.3f + .2f * sl.pm(), -.4f }, norm({ sl.pm(), sl.pm() * .5f, -1.4f }), sl.pm() * .6f);
			in[0] = hand(in[1].p + V3{ sl.pm() * .1f, sl.pm() * .1f, -.35f }, { 0, 0, -1 });
			Skott s;
			v.fyll(3);
			v.steg(in, 1000 * MS + i * 2000 * MS, .002f);
			if (!v.avfyra(in, 1000 * MS + i * 2000 * MS, 0, false, s)) {
				krav(false, "skottet gick inte");
				return;
			}
			const V3 skara = s.po.ut({ 0, m.sikt_y, m.skara_z }), korn = s.po.ut({ 0, m.sikt_y, m.korn_z });
			const V3 sikt = norm(korn - skara);
			for (int k = 0; k < 3; k++) { // var ögat ser kornet mot tavlan, och var skottet hamnar
				const V3 sag = skara + sikt * (avst[k] + langd(korn - skara)), traff = s.fran + s.rikt * avst[k];
				varst[k] = std::max(varst[k], langd(sag - traff));
			}
		}
		for (int k = 0; k < 3; k++) {
			char n[80];
			std::snprintf(n, sizeof n, "%s på %.0f m", VAPEN[typ], avst[k]);
			krav(varst[k] < .001f, n, "största fel %.3f mm", varst[k] * 1000);
		}
	}
	// Mot riktiga tavlor i världen: sikta på en punkt, skjut, jämför med träffens läge på tavlan.
	for (int typ = 0; typ < V_ANTAL; typ++) {
		for (float d : { 5.f, 15.f, 30.f }) {
			float varst = 0;
			int traff = 0;
			for (int i = 0; i < 60; i++) {
				Karna k;
				VapenPar p;
				p.typ = typ;
				k.vapen.satt(p);
				Pose po;
				po.p = { sl.pm() * 2, 1.2f, -d };
				k.varld.satt_tavla(7, po, true, .5f, .5f, true, 1000 * MS);
				const V3 mal = po.p + V3{ sl.pm() * .3f, sl.pm() * .3f, 0 };
				HandIn in[2];
				const VapenMatt &m = vapenmatt(typ);
				V3 h0{ .15f, 1.25f, -.35f };
				in[1] = hand(h0, norm(mal - h0));
				for (int z = 0; z < 6; z++) { // rikta så att siktlinjen går genom punkten
					const Pose q = k.vapen.pose(in, 0, p, false);
					const V3 o = q.ut({ 0, m.sikt_y, 0 });
					in[1] = hand(h0, norm(mal - o));
				}
				k.vapen.fyll(3);
				k.vapen.steg(in, 1000 * MS, .002f);
				Skott s;
				k.vapen.avfyra(in, 1000 * MS, 0, false, s);
				k.varld.skott(s);
				for (int f = 0; f < 20; f++) {
					k.varld.satt_tavla(7, po, true, .5f, .5f, true, 1000 * MS + (f + 1) * 11 * MS);
					k.varld.steg(.011f, 1000 * MS + (f + 1) * 11 * MS);
				}
				Varldshandelse w;
				while (k.varld.ta(w)) {
					if (w.typ == W_TAVLA) {
						traff++;
						varst = std::max(varst, std::hypot(w.a - (mal.x - po.p.x), w.b - (mal.y - po.p.y)));
					}
				}
			}
			char n[80];
			std::snprintf(n, sizeof n, "%s mot tavla på %.0f m", VAPEN[typ], d);
			krav(traff == 60 && varst < .004f, n, "%.0f av 60 träffar, största fel %.2f mm", traff, varst * 1000);
		}
	}
}

// Ett fingers rörelse från 0 till mål: jämn (0) eller mjukt accelererad och bromsad som i verkligheten (1).
static double finger(double u, int sort) {
	u = std::min(1., std::max(0., u));
	return sort ? u * u * u * (10 - 15 * u + 6 * u * u) : u;
}

// Avtryckaren läses var 11:e ms. Räknas brytpunkten ut rätt?
static void avtryckare() {
	std::printf("Avtryckaren\n");
	Slump sl;
	for (int sort = 0; sort < 2; sort++) {
		double summa = 0, varst = 0, sen = 0;
		int n = 0, forut = 0, dubbel = 0;
		for (int i = 0; i < 4000; i++) {
			Avtryck a;
			const int64_t t0 = 1000000 * MS;
			const double drag = (sort ? .055 : .035) + (sort ? .14 : .10) * sl.f(); // sekunder från 0 till 1
			const double start = .040 + sl.f() * .02;
			double ratt = start;
			while (finger((ratt - start) / drag, sort) < a.bryt) {
				ratt += 1e-6;
			}
			int skott = 0;
			int64_t tid = 0;
			double nar = 0, nasta = sl.f() * .011;
			for (double t = 0; t < .5; t += .002) {
				while (nasta <= t) {
					const double v = finger((nasta - start) / drag, sort) - (nasta > .3 ? std::min(1., (nasta - .3) / .05) : 0);
					int64_t q;
					if (a.prov(t0 + (int64_t)(nasta * 1e9), (float)std::max(0., v), q)) {
						skott++;
						tid = q;
						nar = t;
					}
					nasta += .0111;
				}
				int64_t q;
				if (a.vanta(t0 + (int64_t)(t * 1e9), q)) {
					skott++;
					forut++;
					tid = q;
					nar = t;
				}
			}
			if (skott != 1) {
				dubbel++;
				continue;
			}
			const double fel = std::fabs((tid - t0) * 1e-9 - ratt) * 1e3;
			summa += fel;
			varst = std::max(varst, fel);
			sen += (nar - ratt) * 1e3;
			n++;
		}
		std::printf("       %s\n", sort ? "mjukt tryck" : "jämnt tryck");
		krav(dubbel == 0, "ett skott per tryck", "%.0f fel av 4000", dubbel);
		krav(summa / n < 1.0 && varst < 4, "brytpunktens tid", "medelfel %.2f ms, som mest %.2f ms", summa / n, varst);
		krav(sen / n < 6.5, "väntan på att upptäcka", "medel %.2f ms, %.0f procent förutsagda", sen / n, 100.0 * forut / n);
		// Ett finger som stannar före brytpunkten får inte ge skott, hur fort det än kom dit.
		int fel = 0;
		for (int i = 0; i < 4000; i++) {
			Avtryck b;
			const double stopp = (sort ? .30 : .26) + (sort ? .22 : .18) * sl.f(), dr = .04 + .1 * sl.f();
			int64_t q;
			double nasta = sl.f() * .011;
			for (double t = 0; t < .4; t += .002) {
				while (nasta <= t) {
					fel += b.prov(1000 * MS + (int64_t)(nasta * 1e9), (float)(stopp * finger((nasta - .05) / dr, sort)), q);
					nasta += .0111;
				}
				fel += b.vanta(1000 * MS + (int64_t)(t * 1e9), q);
			}
		}
		krav(fel <= 4, "stannar före brytpunkten", "%.0f oönskade skott av 4000", fel);
	}
}

// Hackar bilden till ska skottet ändå få rätt tid, så nära det går att veta.
static void hack() {
	std::printf("När bilden hackar\n");
	Slump sl;
	for (int glapp : { 33, 66, 100 }) {
		double varst = 0;
		int skott = 0;
		for (int i = 0; i < 2000; i++) {
			Avtryck a;
			const int64_t t0 = 1000000 * MS;
			const double drag = .12 + .08 * sl.f(), start = .100, ratt = start + drag * a.bryt, fas = sl.f() * glapp * .001;
			int64_t tid = 0;
			double fore = 0, efter = 0;
			a.prov(t0, 0, tid);
			for (double t = fas; t < .4; t += glapp * .001) {
				if (a.prov(t0 + (int64_t)(t * 1e9), (float)klamp((float)((t - start) / drag), 0.f, 1.f), tid)) {
					fore = t - glapp * .001;
					efter = t;
					break;
				}
			}
			skott += tid > 0;
			const double fel = std::fabs((tid - t0) * 1e-9 - ratt) * 1e3;
			if (fore > start && efter < start + drag) { // båda avläsningarna under rörelsen: då går det att räkna ut exakt
				varst = std::max(varst, fel);
			}
		}
		char namn[80];
		std::snprintf(namn, sizeof namn, "%d ms mellan avläsningarna", glapp);
		krav(skott == 2000 && varst < .2, namn, "som mest %.2f ms fel", varst);
	}
}

// Snabbt svep: skottet ska hamna där vapnet pekade när brytpunkten passerades, inte där det var i nästa bild.
static void svep() {
	std::printf("Snabba svep\n");
	Vapen v;
	VapenPar p;
	v.satt(p);
	const float grader = 420.f; // per sekund
	auto vid = [&](double t) {
		HandIn in = hand({ .2f, 1.3f, -.4f }, { 0, 0, -1 });
		in.q = mul(axelvinkel({ 0, 1, 0 }, (float)(-t * grader * PI / 180)), in.q);
		return in;
	};
	double varst = 0, varst_bild = 0;
	Slump sl;
	for (int i = 0; i < 300; i++) {
		Avtryck a;
		const double fas = sl.f() * .011, start = .06, drag = .05, ratt = start + drag * a.bryt;
		double nasta = fas;
		for (double t = 0; t < .2; t += .002) {
			int64_t tid = 0;
			bool sk = false;
			while (nasta <= t) {
				sk |= a.prov((int64_t)((nasta + 1) * 1e9), (float)klamp((float)((nasta - start) / drag), 0.f, 1.f), tid);
				nasta += .0111;
			}
			if (!sk) {
				sk = a.vanta((int64_t)((t + 1) * 1e9), tid);
			}
			if (sk) {
				HandIn in[2];
				in[1] = vid(tid * 1e-9 - 1);
				const V3 d = v.pose(in, 0, p, false).ut_rikt({ 0, 0, -1 });
				in[1] = vid(ratt);
				const V3 r = v.pose(in, 0, p, false).ut_rikt({ 0, 0, -1 });
				in[1] = vid(nasta); // så blev det om man väntade på nästa bild
				const V3 b = v.pose(in, 0, p, false).ut_rikt({ 0, 0, -1 });
				varst = std::max(varst, std::acos(std::min(1., (double)dot(d, r))) * 180 / PI);
				varst_bild = std::max(varst_bild, std::acos(std::min(1., (double)dot(b, r))) * 180 / PI);
				break;
			}
		}
	}
	krav(varst < .5, "svep i 420 grader per sekund", "största fel %.2f grader (nästa bild hade gett %.1f)", varst, varst_bild);
}

// Två händer på geväret: det pekar från den ena till den andra. När den främre går sin väg ska geväret genast följa handen som håller
// i avtryckaren, var den fria handen än vilar. Annars går det inte att sikta.
static void framhanden() {
	std::printf("Främre handen\n");
	Slump sl;
	const char *PLATS[] = { "i knät", "vid höften", "hängande", "framför magen", "bredvid", "lyft åt sidan" };
	const V3 vila[] = { { -.10f, .75f, -.20f }, { -.25f, .80f, -.05f }, { -.28f, .65f, 0 }, { -.12f, 1.05f, -.32f }, { -.22f, 1.22f, -.38f }, { -.40f, 1.45f, -.30f } };
	for (int typ = V_HAGEL; typ < V_ANTAL; typ++) {
		const VapenMatt &m = vapenmatt(typ);
		float tva = 0, en = 0;
		int hall = 0, vickat = 0, slappt = 0, igen = 0, n = 0;
		std::string kvar;
		for (int i = 0; i < 180; i++) {
			Vapen v;
			VapenPar p;
			p.typ = typ;
			p.hand = i & 1;
			p.vinkel = sl.pm() * .3f;
			v.satt(p);
			const int h = p.hand, f = 1 - h;
			const float sp = h ? 1.f : -1.f; // vänsterhänta: allt spegelvänt
			const V3 bak{ .15f * sp, 1.25f, -.35f };
			int64_t t = 1000 * MS;
			auto riktning = [&] { return norm({ sl.pm() * .7f, -.3f + 2.2f * sl.f(), -1 }); };
			HandIn in[2];
			auto stalla = [&](V3 d) { // bakre handen så att geväret ensamt pekar åt d
				in[h] = hand(bak, d);
				in[h].q = mul(in[h].q, axelvinkel({ 1, 0, 0 }, -p.vinkel));
			};
			auto fel = [&](V3 d) { return std::acos(std::min(1.f, dot(norm(d), v.pose(in, t, p, false).ut_rikt({ 0, 0, -1 })))) * 180 / PI; };
			auto gor = [&](int steg) {
				for (int k = 0; k < steg; k++) {
					t += 2 * MS;
					v.steg(in, t, .002f);
				}
			};
			// Fatta om framstocken, och svep sedan dit anden är utan att handleden riktigt hinner med.
			stalla({ 0, 0, -1 });
			in[f] = hand(v.pose(in, t, p, false).ut(m.framgrepp), { 0, 0, -1 });
			gor(100);
			const V3 d = riktning(), sned = norm(kryss(d, norm({ sl.pm(), sl.pm(), sl.pm() })));
			const float avst = klamp(-m.framgrepp.z + .12f * sl.pm(), .14f, .52f), lat = 38 * PI / 180 * sl.f();
			for (int k = 1; k <= 100; k++) {
				const V3 nu = norm(bland(V3{ 0, 0, -1 }, d, k / 100.f));
				stalla(rot(axelvinkel(sned, lat * k / 100.f), nu));
				in[f].p = bak + nu * avst;
				gor(1);
			}
			gor(50);
			hall += v.lage().framgrepp;
			const V3 lokal = norm(m.framgrepp), linje = v.pose(in, t, p, false).ut_rikt(lokal);
			tva = std::max(tva, std::acos(std::min(1.f, dot(linje, d))) * 180 / PI);
			// Vicka till med handleden som när man laddar om: 65 grader ner och upp igen på en kvarts sekund.
			const HandIn stilla = in[h];
			for (int k = 1; k <= 125; k++) {
				in[h].q = mul(stilla.q, axelvinkel({ 1, 0, 0 }, -65 * PI / 180 * std::sin(PI * k / 125.f)));
				gor(1);
			}
			in[h] = stilla;
			gor(100);
			vickat += v.lage().framgrepp && std::acos(std::min(1.f, dot(v.pose(in, t, p, false).ut_rikt(lokal), d))) < .002f;
			// Släpp taget och låt handen vila någonstans. Den andra handen siktar på en skylt.
			const int pl = i % 6;
			const V3 dit{ vila[pl].x * sp, vila[pl].y, vila[pl].z }, fran = in[f].p, mal = norm({ sl.pm() * .25f, .02f + sl.pm() * .15f, -1 });
			for (int k = 1; k <= 175; k++) {
				in[f].p = bland(fran, dit, k / 175.f);
				stalla(mal);
				gor(1);
			}
			gor(100);
			n++;
			const bool ok = !v.lage().framgrepp && fel(mal) < .05f;
			slappt += ok;
			en = std::max(en, ok ? fel(mal) : 0.f);
			if (!ok && kvar.find(PLATS[pl]) == std::string::npos) {
				kvar += std::string(" ") + PLATS[pl];
			}
			// Och tag igen.
			in[f].p = v.pose(in, t, p, false).ut(m.framgrepp);
			gor(100);
			igen += v.lage().framgrepp;
		}
		char s[120];
		std::snprintf(s, sizeof s, "%s: greppet håller i svepen", VAPEN[typ]);
		krav(hall == n && tva < .1f, s, "%.0f av 180, största fel %.3f grader", hall, tva);
		std::snprintf(s, sizeof s, "%s: greppet håller när man vickar till", VAPEN[typ]);
		krav(vickat == n, s, "%.0f av 180", vickat);
		std::snprintf(s, sizeof s, "%s: släpper när handen går%s%s", VAPEN[typ], kvar.empty() ? "" : ", men inte", kvar.c_str());
		krav(slappt == n, s, "%.0f av 180, största fel %.3f grader", slappt, en);
		std::snprintf(s, sizeof s, "%s: tar tag igen", VAPEN[typ]);
		krav(igen == n, s, "%.0f av 180", igen);
	}
}

// Headsetets klocka hoppar till, som när det vaknar, och rättas sedan. Skotten ska räknas mot anden så som den syns.
static void klockan() {
	std::printf("Klockan\n");
	for (double hopp : { 0., .4, 7200., -.4, -7200. }) {
		int traff = 0;
		for (int i = 0; i < 60; i++) {
			Karna k;
			k.varld.s.s = 77u + (uint32_t)i * 7919u;
			k.varld.traffyta = .4f; // bara rätt läge räknas
			k.varld.ny_and(i % 3, { -4, VATTEN_Y, -14 }, .1f, 20.f, 1.4f);
			int64_t t = 100000000 * MS;
			V3 forra;
			for (int b = 0; b < 230; b++) {
				t += 11111111;
				k.varld.steg(1 / 90.f, t + (b >= 120 && b < 160 ? (int64_t)(hopp * 1e9) : 0));
				const V3 nu_ = k.varld.f[0].p;
				if (b == (i & 1 ? 160 : 200)) { // skottet gick 4 ms före bilden, hälften av dem just när klockan rättats
					const V3 mal = bland(nu_, forra, 4.f / 11.111f), oga{ 0, 1.5f, 0 };
					Skott s;
					s.t = t - 4 * MS;
					s.typ = V_PISTOL;
					s.fran = oga;
					s.mynning = oga;
					s.rikt = norm(mal - oga);
					s.po = { oga, fran_till({ 0, 0, -1 }, s.rikt) };
					k.varld.skott(s);
				}
				forra = nu_;
			}
			traff += k.varld.f[0].lage >= F_TRAFFAD;
		}
		char n[80];
		std::snprintf(n, sizeof n, "klockan hoppar %.1f s och rättas", hopp);
		krav(traff == 60, n, "%.0f av 60 änder träffade", traff);
	}
}

struct Skytt { // en låtsasspelare: siktar med ett visst fel, skjuter när siktet är nära
	float fel = .3f; // grader
	float framfor = 1.f; // hur bra framförhållningen är, 1 = rätt
	Slump s;
};

// Skjuter mot flygande änder på riktiga avstånd. Ger andel träffade och hur många skott det tog.
static void duell(int typ, int art, float svar, float yta, Skytt sk, int antal, float &andel, float &per_skott, float &avst) {
	int traff = 0, skott = 0;
	double as = 0;
	for (int i = 0; i < antal; i++) {
		Karna k;
		k.varld.s.s = 77u + (uint32_t)i * 7919u;
		k.varld.traffyta = yta;
		VapenPar p;
		p.typ = typ;
		k.vapen.satt(p);
		k.vapen.fyll(3);
		const float az = sk.s.pm() * .7f, r = 12 + 8 * sk.s.f();
		k.varld.ny_and(art, { std::sin(az) * r, VATTEN_Y, -std::cos(az) * r }, .5f, 7.f, svar);
		int64_t t = 1000000 * MS;
		float vantan = 1.1f + .5f * sk.s.f();
		int kvar = 3;
		bool klar = false;
		for (int b = 0; b < 1100 && !klar; b++) {
			const float dt = 1 / 90.f;
			t += (int64_t)(dt * 1e9);
			k.varld.steg(dt, t);
			vantan -= dt;
			Fagel &g = k.varld.f[0];
			if (vantan < 0 && kvar > 0 && g.pa && g.lage >= F_LYFTER && g.lage <= F_FLYR && g.tl > .3f) {
				const V3 oga{ .05f, 1.45f, -.3f };
				V3 mal = g.p;
				if (typ != V_PISTOL) {
					for (int z = 0; z < 3; z++) {
						mal = g.p + g.v * (hageltid(HAGELFART, langd(mal - oga)) * sk.framfor);
					}
				}
				V3 d = norm(mal - oga);
				const V3 h = norm(kryss(d, { 0, 1, 0 })), u = kryss(h, d);
				const float f = sk.fel * PI / 180;
				d = norm(d + h * (sk.s.pm() + sk.s.pm()) * f + u * (sk.s.pm() + sk.s.pm()) * f);
				Skott s;
				s.t = t;
				s.typ = typ;
				s.pipa = (3 - kvar) % vapenmatt(typ).antal;
				s.nr = ++skott;
				s.fran = oga;
				s.mynning = oga + d * .3f;
				s.rikt = d;
				s.po = { oga, fran_till({ 0, 0, -1 }, d) };
				k.varld.skott(s);
				as += langd(g.p);
				kvar--;
				vantan = .75f;
			}
			Varldshandelse w;
			while (k.varld.ta(w)) {
				if (w.typ == W_TRAFF) {
					traff++;
				}
				klar |= w.typ == W_IVAG || w.typ == W_NERE;
			}
		}
	}
	andel = 100.f * traff / antal;
	per_skott = 100.f * traff / std::max(1, skott);
	avst = (float)(as / std::max(1, skott));
}

static void jakt_() {
	std::printf("Hela släpp mot flygande änder (låtsasspelare)\n");
	const char *N[] = { "gräsand", "gräsandshona", "kricka", "knipa", "guldand" };
	for (int typ = 0; typ < V_ANTAL; typ++) {
		for (int art : { 0, 2, 3 }) {
			if (typ > V_HAGEL && art == 3) {
				continue; // de nya gevären skiljer bara i spridning: två arter räcker
			}
			float a[3], q, av = 0;
			const float fel[3] = { .25f, .7f, 1.5f };
			for (int i = 0; i < 3; i++) {
				Skytt s;
				s.fel = fel[i];
				s.s.s = 99u + (uint32_t)(typ * 10 + art);
				duell(typ, art, .8f, 1.35f, s, 120, a[i], q, av);
			}
			std::printf("       %-13s %-8s van %.0f %%, medel %.0f %%, nybörjare %.0f %% (medelavstånd %.0f m)\n", VAPEN[typ], N[art], a[0], a[1], a[2], av);
			krav(a[0] >= 75 && a[0] >= a[2], "rimlig svårighet", "van %.0f procent", a[0]);
		}
	}
	Skytt bra, utan;
	bra.fel = utan.fel = .3f;
	utan.framfor = 0;
	float a, b, q, av;
	duell(V_HAGEL, 0, 1.1f, 1.f, bra, 160, a, q, av);
	const float med = q;
	duell(V_HAGEL, 0, 1.1f, 1.f, utan, 160, b, q, av);
	krav(med > 80 && med > q + 30, "hagel kräver framförhållning", "med %.0f procent per skott, utan %.0f", med, q);
}

static void omladdning() {
	std::printf("Omladdning\n");
	for (int typ = V_PISTOL; typ < V_ANTAL; typ++) {
		const VapenMatt &m = vapenmatt(typ);
		std::printf("       %s\n", VAPEN[typ]);
		for (int satt = 0; satt < 4; satt++) { // vick, för hand, automatisk, knapp
			Vapen v;
			VapenPar p;
			p.typ = typ;
			p.tvahand = 0;
			p.omladdning = satt == 3 ? 0 : satt;
			v.satt(p);
			v.satt_vaska({ -.25f, .85f, -.05f }, .2f);
			v.fyll(3);
			int64_t t = 1000 * MS;
			HandIn in[2];
			in[1] = hand({ .15f, 1.2f, -.2f }, { 0, 0, -1 });
			in[0] = hand({ -.3f, 1.0f, -.4f }, { 0, 0, -1 });
			auto kor = [&](float sek, V3 w = {}) {
				for (float x = 0; x < sek; x += .002f) {
					t += 2 * MS;
					in[1].w = w;
					if (langd(w) > 0) {
						in[1].q = kvnorm(mul(axelvinkel(norm(w), langd(w) * .002f), in[1].q));
					}
					v.steg(in, t, .002f);
				}
			};
			kor(.1f);
			Skott s;
			int gick = 0;
			for (int i = 0; i < m.antal; i++) {
				gick += v.avfyra(in, t, t, false, s);
				kor(.3f);
			}
			const bool tom = !v.avfyra(in, t, t, false, s) && gick == m.antal;
			const int64_t borjan = t;
			if (satt == 3) {
				v.knapp_ladda();
				kor(1.0f);
			} else if (satt == 2) {
				kor(1.6f);
			} else {
				kor(.09f, { -11, 0, 0 });
				kor(.5f);
				if (satt == 1) { // hämta patroner i väskan och för dem till vapnet
					in[0].p = { -.25f, .85f, -.05f };
					kor(.1f);
					in[0].kram = 1;
					kor(.1f);
					in[0].p = v.pose(in, t, p).ut(m.hal(0));
					kor(.60f);
					in[0].kram = 0;
				}
				if (!m.automat) {
					kor(.09f, { 11, 0, 0 });
				}
				kor(.4f);
			}
			int h[9] = {};
			VapenHandelse w;
			while (v.ta_handelse(w)) {
				h[w.typ]++;
			}
			const VapenLage l = v.lage();
			const char *N[] = { "vick", "för hand", "automatisk", "knapp" };
			krav(tom && l.kvar == m.antal && l.oppen < .01f && h[VH_HYLSA] == m.antal && h[VH_PATRON] == m.antal && h[VH_STANGD] == 1, N[satt], "%.0f patroner, %.2f s", l.kvar,
					(t - borjan) * 1e-9);
			krav(v.avfyra(in, t, t, false, s), "skjuter igen");
		}
		{ // Under ett släpp finns tre skott, varken fler eller färre, hur man än laddar.
			Vapen v;
			VapenPar p;
			p.typ = typ;
			p.tvahand = 0;
			v.satt(p);
			v.fyll(3);
			v.satt_forrad(3 - m.antal);
			HandIn in[2];
			in[1] = hand({ .15f, 1.2f, -.2f }, { 0, 0, -1 });
			int64_t t = 1000 * MS;
			int gick = 0;
			for (int i = 0; i < 12000; i++) {
				t += 2 * MS;
				if (i % 90 == 40) {
					v.knapp_ladda();
				}
				v.steg(in, t, .002f);
				if (i % 170 == 10) {
					Skott s;
					gick += v.avfyra(in, t, t, false, s);
				}
			}
			krav(gick == 3 && v.forradet() == 0 && v.lage().kvar == 0, "tre skott per släpp", "%.0f skott på 24 s", gick);
		}
	}
	{ // Halvautomaten: tre snabba skott utan att vapnet öppnas emellan, och slutstycket hinner fram varje gång.
		Vapen v;
		VapenPar p;
		p.typ = V_AUTO;
		v.satt(p);
		v.fyll(3);
		v.satt_forrad(0);
		HandIn in[2];
		in[1] = hand({ .15f, 1.2f, -.2f }, { 0, 0, -1 });
		int64_t t = 1000 * MS;
		int gick = 0, bak = 0, fram = 0;
		for (int i = 0; i < 20; i++, t += 2 * MS) { // laddas
			v.steg(in, t, .002f);
		}
		for (int i = 0; i < 3; i++) {
			Skott s;
			gick += v.avfyra(in, t, t, false, s);
			float hogst = 0;
			for (int k = 0; k < 75; k++) { // 0,15 s
				t += 2 * MS;
				v.steg(in, t, .002f);
				hogst = std::max(hogst, v.lage().oppen);
			}
			bak += hogst > .95f;
			fram += v.lage().oppen < .02f;
		}
		krav(gick == 3 && bak == 3 && fram == 2 && v.lage().oppen > .95f, "slutstycket går av sig självt", "%.0f skott, %.0f gånger ända bak och sedan kvar där", gick, bak);
	}
	{ // Pausar man med vapnet brutet ska det stänga sig självt, annars går menyn inte att skjuta på.
		Vapen v;
		VapenPar p;
		p.typ = V_HAGEL;
		p.tvahand = 0;
		v.satt(p);
		v.fyll(0);
		HandIn in[2];
		in[1] = hand({ .15f, 1.2f, -.2f }, { 0, 0, -1 });
		int64_t t = 1000 * MS;
		auto kor = [&](float sek, V3 w) {
			for (float x = 0; x < sek; x += .002f) {
				t += 2 * MS;
				in[1].w = w;
				v.steg(in, t, .002f);
			}
		};
		kor(.1f, {});
		kor(.09f, { -11, 0, 0 });
		kor(.2f, {});
		const bool var_oppet = v.lage().oppen > .5f;
		p.fritt = true;
		v.satt(p);
		kor(1.2f, {});
		Skott s;
		krav(var_oppet && v.lage().oppen < .01f && v.avfyra(in, t, t, false, s), "stänger sig självt i menyn");
	}
	// Vanligt siktande med snabba svep ska aldrig öppna vapnet med patroner kvar.
	Vapen v;
	VapenPar p;
	v.satt(p);
	v.fyll(3);
	HandIn in[2];
	Slump sl;
	int64_t t = 1000 * MS;
	in[1] = hand({ .15f, 1.2f, -.2f }, { 0, 0, -1 });
	Skott s;
	v.steg(in, t, .002f);
	v.avfyra(in, t, t, false, s);
	V3 w;
	for (int i = 0; i < 60 * 500; i++) {
		t += 2 * MS;
		if (i % 100 == 0) {
			w = { sl.pm() * 5.5f, sl.pm() * 9.f, sl.pm() * 3.f };
		}
		in[1].w = w;
		v.steg(in, t, .002f);
	}
	VapenHandelse h;
	int oppnad = 0;
	while (v.ta_handelse(h)) {
		oppnad += h.typ == VH_OPPEN;
	}
	krav(oppnad == 0, "öppnas inte av svep", "%.0f gånger på en minut", oppnad);
}

// Den som siktar mitt på duvan där den syns ska träffa, och den som siktar en meter bredvid ska inte det.
static void duvor() {
	std::printf("\nlerduvor med pistol\n");
	int traff = 0, bredvid = 0;
	Slump s;
	for (int n = 0; n < 200; n++) {
		auto k = std::make_unique<Varld>();
		int64_t t = 1000 * MS;
		k->ny_duva({ s.f() * 6 - 3, .3f, -4.3f }, { s.f() * 8 - 4, 9.f + s.f() * 2, -14 - s.f() * 5 });
		const int steg = 30 + (int)(s.f() * 60);
		V3 p0, p1;
		for (int i = 0; i < steg; i++) {
			t += 11111111;
			k->steg(.0111111f, t);
			p0 = p1;
			p1 = k->d[0].p;
		}
		const float u = s.f(); // skottet går någonstans mellan de två senaste bilderna
		const V3 oga{ .2f, 1.5f, 0 }, mal = p0 + (p1 - p0) * u;
		const int64_t ts = t - (int64_t)((1 - u) * 11111111);
		const V3 r = norm(mal - oga);
		bredvid += k->traffa_linje(oga, norm(mal + V3{ 1, 0, 0 } - oga), ts, 200, 1, false);
		traff += k->traffa_linje(oga, r, ts, 200, 1, true);
	}
	krav(traff == 200 && bredvid == 0, "duvan träffas där den syns", "%.0f av 200, %.0f träffar en meter bredvid", traff, bredvid);
}

static void flykt() {
	std::printf("Flykten\n");
	for (int art = 0; art < 4; art++) {
		float maxv = 0, maxa = 0, maxh = 0, minr = 1e9f;
		int ivag = 0;
		bool friskt_ = true;
		for (int i = 0; i < 30; i++) {
			Varld v;
			v.s.s = 5u + (uint32_t)i * 101u;
			v.ny_and(art, { v.s.pm() * 9.f, VATTEN_Y, -13.f - 5.f * v.s.f() }, .2f, 6.f, 1.f);
			for (int b = 0; b < 90 * 16; b++) {
				v.steg(1 / 90.f, (b + 1) * 11111111LL);
				const Fagel &g = v.f[0];
				if (!g.pa) {
					break;
				}
				friskt_ &= std::isfinite(g.p.x + g.p.y + g.p.z + g.q.w);
				for (float x : g.ben) {
					friskt_ &= std::isfinite(x) && std::fabs(x) < 5;
				}
				if (g.lage == F_FLYGER) {
					maxv = std::max(maxv, langd(g.v));
					maxa = std::max(maxa, langd(g.a));
					maxh = std::max(maxh, g.p.y);
					minr = std::min(minr, langd(g.p));
				}
			}
			Varldshandelse w;
			while (v.ta(w)) {
				ivag += w.typ == W_IVAG;
			}
		}
		std::printf("       art %d: högsta fart %.1f m/s, största sväng %.1f m/s2, högst %.1f m, närmast %.1f m\n", art, maxv, maxa, maxh, minr);
		krav(friskt_ && ivag == 30 && minr > 5 && maxh < 26, "flyger och flyr till sist", "%.0f av 30", ivag);
	}
}

int main() {
	traffpunkt();
	avtryckare();
	hack();
	svep();
	framhanden();
	omladdning();
	duvor();
	flykt();
	jakt_();
	klockan();
	std::printf(s_fel ? "\n%d FEL\n" : "\nallt ok\n", s_fel);
	return s_fel ? 1 : 0;
}
