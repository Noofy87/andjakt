#include "vapen.h"

namespace jakt {

static const VapenMatt MATT[V_ANTAL] = {
	// trippelpistolen
	{ .0840f, .0120f, -.1760f, -.1900f, -.0300f, { 0, .0160f, -.0660f }, { { -.0105f, .0420f, 0 }, { .0105f, .0420f, 0 }, { 0, .0602f, 0 } },
			{ 0, -.012f, -.070f }, .72f, .135f, .020f, .024f, 3, false, false, { 0, 0, 0 } },
	// drillingen: två pipor nederst och en ovanpå
	{ .0640f, -.0560f, -.7450f, -.7600f, -.0850f, { 0, -.0080f, -.1450f }, { { -.0125f, .0170f, 0 }, { .0125f, .0170f, 0 }, { 0, .0387f, 0 } },
			{ 0, -.012f, -.330f }, .62f, .075f, .034f, .034f, 3, true, false, { .0070f, .0070f, .0070f } },
	// bockbössan: den undre pipan först, den övre är trängre
	{ .0610f, -.0900f, -.7850f, -.8000f, -.0850f, { 0, .0000f, -.1380f }, { { 0, .0120f, 0 }, { 0, .0405f, 0 }, { 0, .0405f, 0 } },
			{ 0, -.011f, -.290f }, .60f, .082f, .036f, .034f, 2, true, false, { .0078f, .0060f, .0060f } },
	// sida vid sida: lätt, slår mest. Den högra pipan först, den vänstra är trängst
	{ .0400f, -.0880f, -.7750f, -.7900f, -.0800f, { 0, -.0055f, -.1350f }, { { .0142f, .0230f, 0 }, { -.0142f, .0230f, 0 }, { -.0142f, .0230f, 0 } },
			{ 0, -.006f, -.225f }, .62f, .094f, .040f, .033f, 2, true, false, { .0086f, .0060f, .0060f } },
	// halvautomaten: gasen som driver slutstycket gör rekylen mjuk
	{ .0600f, -.1960f, -.8550f, -.8700f, -.1500f, { 0, .0370f, -.1060f }, { { 0, .0370f, 0 }, { 0, .0370f, 0 }, { 0, .0370f, 0 } },
			{ 0, -.0065f, -.300f }, 0.f, .052f, .026f, .040f, 3, true, true, { .0068f, .0068f, .0068f } },
};
const VapenMatt &vapenmatt(int typ) { return MATT[typ > 0 && typ < V_ANTAL ? typ : 0]; }

// ---------------------------------------------------------------- avtryckaren

bool Avtryck::prov(int64_t t, float v, int64_t &tid) {
	if (t <= t1) { // samma avläsning en gång till
		t = t1 + 1;
	}
	const float v0 = v1;
	const int64_t t0 = t1;
	const float dt = (t - t0) * 1e-9f;
	fart0 = fart;
	fart = t0 && dt < .15f ? (v - v0) / std::max(dt, .001f) : 0.f;
	t1 = t;
	v1 = v;
	if (v < slapp) {
		spand = true;
	}
	if (v < vagg - .06f) {
		var_vagg = false;
	} else if (v >= vagg && !var_vagg) {
		var_vagg = true;
		kande_vagg = spand;
	}
	if (spand && v >= bryt) {
		spand = false;
		float u = v > v0 ? klamp((bryt - v0) / (v - v0), 0.f, 1.f) : 1.f;
		tid = t0 && dt < .15f ? t0 + (int64_t)((t - t0) * u) : t; // gäller också när bilden hackar till
		return true;
	}
	return false;
}

bool Avtryck::vanta(int64_t nu, int64_t &tid) {
	// Bara när det är säkert: fingret är nära, bromsar inte och skulle vara långt förbi brytpunkten vid nästa avläsning.
	// Den som drar till väggen och väntar där ska aldrig få ett skott.
	if (!spand || v1 < bryt * .82f || fart < fart0 * .97f || v1 + fart * .011f < bryt + .12f) {
		return false;
	}
	int64_t tp = t1 + (int64_t)((bryt - v1) / fart * 1e9f);
	if (tp - t1 > 11 * MS || nu < tp) {
		return false;
	}
	spand = false;
	tid = tp;
	return true;
}

// ---------------------------------------------------------------- läget

Vapen::Vapen() {
	for (int i = 0; i < 4; i++) {
		rek_t[i].store(0);
		rek_s[i].store(0);
	}
	par.satt(VapenPar());
	ut.satt(l);
	vaska.satt({ { 0, -9, 0 }, 0 });
}

// Vapnet slår upp och bakåt på några hundradelar och går mjukt tillbaka.
void Vapen::rekyl_vid(int64_t t, float &upp, float &bak, float &sida) const {
	const VapenMatt &m = vapenmatt(rek_typ.load(std::memory_order_relaxed));
	upp = bak = sida = 0;
	for (int i = 0; i < 4; i++) {
		const int64_t t0 = rek_t[i].load(std::memory_order_relaxed);
		const float s = rek_s[i].load(std::memory_order_relaxed);
		const float d = (t - t0) * 1e-9f;
		if (!t0 || d <= 0 || d > .6f) {
			continue;
		}
		const float u = d / m.rek_tid;
		const float f = u * std::exp(1.f - u), g = (u * .6f) * std::exp(1.f - u * .6f);
		upp += m.rek_upp * std::fabs(s) * g;
		bak += m.rek_bak * std::fabs(s) * f;
		sida += m.rek_upp * .22f * s * g;
	}
}

Pose Vapen::enhand(const HandIn &in, const VapenPar &p) {
	const bool hoger = p.hand & 1;
	Pose po;
	po.q = mul(in.q, mul(axelvinkel({ 0, 1, 0 }, hoger ? p.sida : -p.sida), axelvinkel({ 1, 0, 0 }, p.vinkel)));
	V3 fl = p.flytt;
	if (!hoger) {
		fl.x = -fl.x;
	}
	po.p = in.p + rot(po.q, fl);
	return po;
}

Pose Vapen::pose(const HandIn in[2], int64_t t, const VapenPar &p, bool rekyl) const {
	const int h = p.hand & 1;
	const VapenMatt &m = vapenmatt(p.typ);
	Pose po = enhand(in[h], p);
	const float vikt = fram_vikt.load(std::memory_order_relaxed);
	if (m.tva && p.tvahand && vikt > 0 && in[1 - h].ok) {
		// Riktningen går från bakre till främre handen. Lutningen i sidled kommer från handen med avtryckaren.
		const V3 lokal = norm(m.framgrepp), mot = in[1 - h].p - po.p;
		if (langd(mot) > .08f) {
			const V3 nu = rot(po.q, lokal), d = norm(mot);
			Kv vrid = fran_till(nu, d);
			if (vikt < 1) {
				vrid = kvnorm({ vrid.x * vikt, vrid.y * vikt, vrid.z * vikt, 1.f + (vrid.w - 1.f) * vikt });
			}
			po.q = kvnorm(mul(vrid, po.q));
		}
	}
	if (rekyl) {
		float upp, bak, sida;
		rekyl_vid(t, upp, bak, sida);
		po.q = kvnorm(mul(po.q, mul(axelvinkel({ 0, 1, 0 }, sida), axelvinkel({ 1, 0, 0 }, upp))));
		po.p += rot(po.q, { 0, bak * .25f, bak });
	}
	po.p = p.rum.ut(po.p);
	po.q = kvnorm(mul(p.rum.q, po.q));
	return po;
}

// ---------------------------------------------------------------- skott

bool Vapen::avfyra(const HandIn in[2], int64_t t, int64_t nu, bool forutsagt, Skott &s) {
	const VapenPar p = par.hamta();
	const VapenMatt &m = vapenmatt(p.typ);
	if (p.sakrad || !in[p.hand & 1].ok) {
		return false;
	}
	const Pose po = pose(in, t, p);
	int pipa = -1;
	for (int i = 0; i < m.antal && pipa < 0; i++) {
		pipa = l.patron[i] == 1 ? i : -1;
	}
	if (m.automat ? mal_oppen > .5f && !p.fritt : l.oppen > .15f || mal_oppen > .5f) { // öppet vapen: avtryckaren stänger det
		if (m.automat && pipa < 0) {
			handelse(VH_KLICK, 0, t, po.p);
		} else {
			stang(t);
		}
		return false;
	}
	if (p.fritt && pipa < 0) {
		for (int i = 0; i < m.antal; i++) {
			l.patron[i] = 1;
			l.isatt[i] = 1;
		}
		pipa = 0;
		mal_oppen = 0;
	}
	if (pipa < 0) {
		handelse(VH_KLICK, 0, t, po.p);
		return false;
	}
	l.patron[pipa] = m.automat ? 0 : 2;
	l.kvar = 0;
	for (int i = 0; i < m.antal; i++) {
		l.kvar += l.patron[i] == 1;
	}
	if (m.automat) { // slutstycket kastas bakåt och spottar ut hylsan. Efter sista skottet stannar det där.
		l.isatt[pipa] = 0;
		v_oppen = 58.f; // når precis stoppet
		handelse(VH_HYLSA, pipa, t, po.ut({ .0240f, m.pipa[0].y, -.1080f }), po.ut_rikt({ 2.5f, 1.5f, .7f }));
		if (!l.kvar && !p.fritt) {
			mal_oppen = 1;
			t_oppen = t;
		}
	}
	s = Skott();
	s.t = t;
	s.upptackt = nu;
	s.typ = p.typ;
	s.pipa = pipa;
	s.nr = ++skottnr;
	s.po = po;
	s.rikt = po.ut_rikt({ 0, 0, -1 });
	s.fran = po.ut({ 0, m.sikt_y, m.korn_z });
	s.mynning = po.ut({ m.pipa[pipa].x, m.pipa[pipa].y, m.mynning_z });
	s.forutsagt = forutsagt;
	rek_typ.store(p.typ);
	rek_s[rek_n].store(0);
	rek_t[rek_n].store(t);
	rek_s[rek_n].store(p.rekyl * (skottnr & 1 ? 1.f : -1.f) * (.88f + .12f * ((skottnr * 7) % 5) / 4.f));
	rek_n = (rek_n + 1) & 3;
	ko_skott.lagg(s);
	ut.satt(l);
	return true;
}

// ---------------------------------------------------------------- omladdning

void Vapen::fyll(int n) { fyll_nu.store(n); }

void Vapen::oppna(int64_t t, const Pose &po) {
	if (mal_oppen > .5f) {
		return;
	}
	mal_oppen = 1;
	t_oppen = t;
	handelse(VH_OPPEN, 0, t, po.p);
	const VapenMatt &m = vapenmatt(par.hamta().typ);
	for (int i = 0; i < PIPOR; i++) {
		if (l.patron[i] == 2) { // tomhylsorna hoppar ut
			handelse(VH_HYLSA, i, t, po.ut({ m.pipa[i].x, m.pipa[i].y, m.bak_z }), po.ut_rikt({ m.pipa[i].x * 30.f, 1.5f, 1.35f }));
			l.patron[i] = 0;
			l.isatt[i] = 0;
		}
	}
}

void Vapen::stang(int64_t t) {
	if (mal_oppen > .5f) {
		mal_oppen = 0;
		t_stangd = t;
	}
}

void Vapen::satt_i(int i, int64_t t, const Pose &po) {
	const VapenMatt &m = vapenmatt(par.hamta().typ);
	l.patron[i] = 1;
	l.isatt[i] = 0;
	t_patron = t;
	int f = forrad.load();
	if (f > 0) {
		forrad.compare_exchange_strong(f, f - 1);
	}
	handelse(VH_PATRON, i, t, po.ut(m.hal(i)));
}

bool Vapen::steg(const HandIn in[2], int64_t t, float dt) {
	const VapenPar p = par.hamta();
	const VapenMatt &m = vapenmatt(p.typ);
	const int h = p.hand & 1, f = 1 - h;
	const int ny = fyll_nu.exchange(-1);
	if (ny >= 0) {
		for (int i = 0; i < PIPOR; i++) {
			l.patron[i] = i < ny && i < m.antal ? 1 : 0;
			l.isatt[i] = l.patron[i];
		}
		mal_oppen = l.oppen = v_oppen = 0;
		auto_ladda = false;
	}
	l.avtryck = avt.varde();
	if (!in[h].ok) {
		ut.satt(l);
		return false;
	}
	const Pose po = pose(in, t, p, false);
	const Pose fri = { p.rum.ut(in[f].p), kvnorm(mul(p.rum.q, in[f].q)) };
	l.fria = fri.p;
	l.fria_q = fri.q;
	l.fri_ok = in[f].ok;
	int kvar = 0, tomma = 0, avfyrade = 0;
	for (int i = m.antal; i < PIPOR; i++) {
		l.patron[i] = 0;
		l.isatt[i] = 0;
	}
	for (int i = 0; i < m.antal; i++) {
		kvar += l.patron[i] == 1;
		tomma += l.patron[i] == 0;
		avfyrade += l.patron[i] == 2;
	}
	l.kvar = kvar;

	// Främre handen tar tag i geväret när den är vid framstocken, och släpper när den går sin egen väg. Det måste jämföras med hur
	// den bakre handen ensam pekar: geväret i två händer följer ju den främre vart den än tar vägen, ända ner i knät.
	const bool kram = in[f].kram > .5f;
	bool overens = false; // händerna pekar åt samma håll
	if (m.tva && in[f].ok && p.tvahand) {
		const V3 q = enhand(in[h], p).in(in[f].p);
		if (l.framgrepp) {
			const float bort = langd(q);
			overens = dot(q, norm(m.framgrepp)) > bort * (kram ? .34f : .71f); // inom 70 grader om man kramar om, annars 45
			if (overens) {
				t_overens = t;
			}
			if (bort < .12f || bort > .36f - m.framgrepp.z || t - t_overens > 250 * MS) { // ett kort vick med handleden släpper inte taget
				l.framgrepp = 0;
			}
		} else if (!l.i_hand && q.z < -.14f && q.z > m.framgrepp.z - .29f && std::sqrt(q.x * q.x + (q.y + .012f) * (q.y + .012f)) < .11f) {
			l.framgrepp = 1;
			overens = true;
			t_overens = t;
			handelse(VH_FRAMGREPP, 0, t, fri.p);
		}
	} else {
		l.framgrepp = 0;
	}
	float fv = fram_vikt.load(std::memory_order_relaxed);
	const float fv_mal = l.framgrepp && overens && (m.automat || mal_oppen < .5f) ? 1.f : 0.f;
	fv += klamp(fv_mal - fv, -dt / .12f, dt / .12f);
	fram_vikt.store(fv, std::memory_order_relaxed);

	// Vicket: snabb vridning ner öppnar, snabb vridning upp stänger. Halvautomaten börjar ladda åt vilket håll man än vickar.
	const V3 w = po.in_rikt(p.rum.ut_rikt(in[h].w));
	const bool oppet = mal_oppen > .5f, stanger = oppet && !m.automat;
	const float mot = m.automat ? std::fabs(w.x) : (oppet ? w.x : -w.x); // vridfart åt rätt håll
	if (mot > 3.2f) {
		vick += mot * dt;
	} else {
		vick = std::max(0.f, vick - dt * 3.f);
	}
	const float krav = stanger ? .16f : (kvar == 0 ? .30f : .55f);
	const bool vickar = vick > krav && mot > (stanger ? 4.0f : (kvar == 0 ? 6.0f : 9.5f));
	const bool knapp = ladda_nu.exchange(false);
	const int fr = forrad.load();
	const bool far = (avfyrade > 0 || tomma > 0) && !p.fritt && fr != 0; // får ladda, och har något att ladda
	if (m.automat) {
		if (!far) {
			auto_ladda = false;
		} else if (!auto_ladda && ((vickar && p.omladdning != 1) || knapp || (p.omladdning == 2 && kvar == 0 && t - t_oppen > 350 * MS))) {
			auto_ladda = true;
			t_patron = t;
			vick = 0;
		}
		if (oppet && (p.fritt || (kvar > 0 && t - t_patron > 90 * MS))) { // den första patronen går in i pipan, sedan slår slutstycket igen
			stang(t);
		}
	} else if (!oppet && l.oppen < .05f && far && (vickar || knapp || (p.omladdning == 2 && kvar == 0 && t - t_stangd > 350 * MS))) {
		oppna(t, po);
		auto_ladda = knapp || p.omladdning == 2;
		vick = 0;
	} else if (oppet && t - t_oppen > 160 * MS && vickar) {
		stang(t);
		vick = 0;
	} else if (oppet && (knapp || p.fritt)) { // i menyn laddar och stänger det sig självt, så att det alltid går att skjuta på skyltarna
		auto_ladda = true;
	}

	// Patronerna: ur väskan med den fria handen, eller av sig själva.
	if (in[f].ok && !l.framgrepp) {
		const Vaska v = vaska.hamta();
		if (kram && !kram_forut && !l.i_hand && fr != 0 && langd(fri.p - v.p) < v.r) {
			l.i_hand = fr > 0 ? std::min(fr, m.antal) : m.antal;
			handelse(VH_TOG, 0, t, fri.p);
		} else if (!kram && l.i_hand && !(m.automat ? tomma > 0 : oppet)) {
			l.i_hand = 0;
			handelse(VH_TAPPADE, 0, t, fri.p);
		}
	}
	kram_forut = kram;
	if (m.automat ? auto_ladda || l.i_hand : mal_oppen > .5f && l.oppen > .7f) {
		int plats = -1;
		for (int i = 0; i < m.antal && plats < 0 && fr != 0; i++) {
			if (l.patron[i] == 0) {
				plats = i;
			}
		}
		const float sedan = (t - std::max(t_oppen, t_patron)) * 1e-9f;
		if (plats >= 0) {
			if (l.i_hand && langd(fri.p - po.ut(m.hal(plats))) < .13f) {
				if (sedan > (m.automat ? .16f : .07f)) {
					satt_i(plats, t, po);
					l.i_hand--;
				}
			} else if (!l.i_hand && (auto_ladda || p.omladdning == 0) && sedan > (m.automat ? .15f : (t_patron > t_oppen ? .085f : (auto_ladda ? .10f : .26f)))) {
				satt_i(plats, t, po);
			}
		} else if (!m.automat && (auto_ladda || p.omladdning == 2) && sedan > .16f) {
			stang(t);
		}
	}
	for (int i = 0; i < PIPOR; i++) {
		if (l.patron[i] == 1) {
			l.isatt[i] = std::min(1.f, l.isatt[i] + dt / .07f);
		}
	}

	// Pipornas (eller slutstyckets) rörelse: fjädrar ut och slår i sitt stopp.
	const float styv = m.automat ? 1400.f : (mal_oppen > .5f ? 520.f : 900.f), damp = m.automat ? 22.f : (mal_oppen > .5f ? 26.f : 30.f);
	const float acc = (mal_oppen - l.oppen) * styv - v_oppen * damp;
	v_oppen += acc * dt;
	l.oppen += v_oppen * dt;
	if (l.oppen > 1.f) {
		l.oppen = 1.f;
		v_oppen *= -.25f;
	}
	if (l.oppen < 0.f) {
		if (v_oppen < -1.5f && (!m.automat || t - t_stangd < 300 * MS)) { // slutstyckets egen gång hörs i skottet
			handelse(VH_STANGD, 0, t, po.p);
		}
		l.oppen = 0.f;
		v_oppen = 0;
		auto_ladda = auto_ladda && m.automat;
	}
	ut.satt(l);
	return false;
}

} // namespace jakt
