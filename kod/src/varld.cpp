#include "varld.h"

namespace jakt {

static const ArtPar ARTER[ART_ANTAL] = {
	// skala fart  sving slag  amp   radie halva lyft ryck poäng
	{ 1.18f, 11.5f, 11.f, 7.6f, .98f, .175f, .20f, .82f, .25f, 100 }, // gräsand
	{ 1.12f, 11.0f, 11.f, 7.9f, .98f, .170f, .19f, .82f, .25f, 100 }, // gräsandshona
	{ .82f, 15.5f, 20.f, 11.0f, .88f, .130f, .14f, .95f, 1.0f, 250 }, // kricka: liten, snabb och ryckig
	{ 1.02f, 17.0f, 9.f, 12.0f, .74f, .155f, .17f, .30f, .06f, 200 }, // knipa: låg start, rak och fort, visslande vingar
	{ 1.12f, 18.5f, 18.f, 10.f, .92f, .165f, .19f, .75f, .8f, 1000 }, // guldanden
};
const ArtPar &artpar(int art) { return ARTER[art < 0 || art >= ART_ANTAL ? 0 : art]; }

constexpr float HK = .0145f; // hagelns bromsning per meter
float hagelvag(float v0, float t) { return t <= 0 ? 0.f : std::log(1.f + HK * v0 * t) / HK; }
float hageltid(float v0, float s) { return (std::exp(HK * s) - 1.f) / (HK * v0); }

static Kv slerp(Kv a, Kv b, float t) {
	float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
	if (d < 0) {
		b = { -b.x, -b.y, -b.z, -b.w };
	}
	return kvnorm({ bland(a.x, b.x, t), bland(a.y, b.y, t), bland(a.z, b.z, t), bland(a.w, b.w, t) });
}
static Kv fran_axlar(V3 x, V3 y, V3 z) {
	const float t = x.x + y.y + z.z;
	if (t > 0) {
		const float s = std::sqrt(t + 1.f) * 2.f;
		return kvnorm({ (y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, .25f * s });
	}
	if (x.x > y.y && x.x > z.z) {
		const float s = std::sqrt(1.f + x.x - y.y - z.z) * 2.f;
		return kvnorm({ .25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s });
	}
	if (y.y > z.z) {
		const float s = std::sqrt(1.f + y.y - x.x - z.z) * 2.f;
		return kvnorm({ (y.x + x.y) / s, .25f * s, (z.y + y.z) / s, (z.x - x.z) / s });
	}
	const float s = std::sqrt(1.f + z.z - x.x - y.y) * 2.f;
	return kvnorm({ (z.x + x.z) / s, (z.y + y.z) / s, .25f * s, (x.y - y.x) / s });
}
static Kv blickrikt(V3 fram, V3 upp) { // -z mot fram
	const V3 z = norm(-fram), x = norm(kryss(upp, z), { 1, 0, 0 });
	return fran_axlar(x, kryss(z, x), z);
}

void Minne::vid(int64_t tid, V3 &pp, Kv &qq) const {
	if (!n) {
		return;
	}
	if (tid >= t[i]) {
		pp = p[i];
		qq = q[i];
		if (n > 1) { // lite framåt i tiden: fortsätt rakt fram
			const int j = (i - 1) & (N - 1);
			const float dt = (t[i] - t[j]) * 1e-9f, u = std::min(.03f, (tid - t[i]) * 1e-9f);
			if (dt > 1e-4f) {
				pp += (p[i] - p[j]) * (u / dt);
			}
		}
		return;
	}
	for (int k = 1; k < n; k++) {
		const int b = (i - k + 1) & (N - 1), a = (i - k) & (N - 1);
		if (t[a] <= tid) {
			const float u = t[b] > t[a] ? (float)(tid - t[a]) / (float)(t[b] - t[a]) : 0.f;
			pp = bland(p[a], p[b], u);
			qq = slerp(q[a], q[b], u);
			return;
		}
	}
	const int a = (i - n + 1) & (N - 1);
	pp = p[a];
	qq = q[a];
}

// ---------------------------------------------------------------- upp i luften

int Varld::ny_and(int art, V3 fran, float vantar, float tid, float svarighet) {
	for (Fagel &g : f) {
		if (g.pa) {
			continue;
		}
		const uint32_t fro = s.u() | 1u;
		g = Fagel();
		g.s.s = fro;
		g.id = nasta_id++;
		g.art = art;
		g.pa = true;
		g.p = fran;
		g.t = g.tl = -vantar;
		g.tid = tid;
		g.svarighet = svarighet;
		const ArtPar &a = artpar(art);
		g.fart = a.fart * svarighet * (.92f + .16f * g.s.f());
		if (rum) { // genom öppningen syns de bara en kort stund: de snabbaste får sakta ner mest
			g.fart = 16.f * std::tanh(g.fart / 16.f);
		}
		g.frekvens = a.slag;
		g.fas = g.s.f() * 6.28f;
		const V3 ut = norm({ fran.x + g.s.pm() * 6.f, 0, fran.z - 2.f }, { 0, 0, -1 });
		g.v = ut * .5f;
		g.q = blickrikt(ut, { 0, 1, 0 });
		valj_mal(g);
		return g.id;
	}
	return -1;
}

Fagel *Varld::hitta(int id) {
	for (Fagel &g : f) {
		if (g.pa && g.id == id) {
			return &g;
		}
	}
	return nullptr;
}
void Varld::hamta(int id) {
	if (Fagel *g = hitta(id)) {
		g->pa = false;
	}
}
void Varld::fly(int id) {
	if (Fagel *g = hitta(id)) {
		if (g->runda > 1) { // den är inne i rummet: låt den flyga ut först
			g->tid = g->t;
			return;
		}
		if (g->lage == F_FLYGER || g->lage == F_LYFTER) {
			g->lage = F_FLYR;
			g->tl = 0;
			const float rakt = std::atan2(g->p.x, -g->p.z), az = (rum ? klamp(rakt, -.8f, .8f) : rakt) + g->s.pm() * .4f;
			g->mal = { std::sin(az) * 170.f, 42.f + 26.f * g->s.f(), -std::cos(az) * 170.f };
		}
	}
}

// Nästa punkt att flyga mot: oftast över till andra sidan, så att anden korsar framför spelaren.
void Varld::valj_mal(Fagel &g) {
	const float nu = std::atan2(g.p.x, -g.p.z);
	float az = g.s.pm() * sektor;
	if (g.s.f() < .62f && std::fabs(az - nu) < sektor * .55f) {
		az = nu > 0 ? -sektor * (.25f + .7f * g.s.f()) : sektor * (.25f + .7f * g.s.f());
	}
	const float r = 13.f + 17.f * g.s.f(), h = g.art == A_KNIPA ? 2.2f + 5.f * g.s.f() : 3.5f + 10.f * g.s.f() * g.s.f() + 1.5f * g.s.f();
	g.mal = { std::sin(az) * r, h, -std::cos(az) * r };
	g.t_mal = 1.2f + 1.6f * g.s.f();
	if (rum && g.lage == F_FLYGER && !g.runda && g.rundor < 1 && g.s.f() < .40f) { // in genom öppningen
		g.runda = 1;
		g.vag = 0; // tid sedan den bestämde sig
		g.rundsida = g.p.x > 0 ? -1.f : 1.f;
		g.vid = .95f + .12f * g.s.f();
		g.infart = 3.6f + .7f * g.s.f();
	}
}

// Genomsikt: vägen in genom öppningen, ett varv runt spelaren och ut igen. En kubisk B-spline, så att även krängningen blir mjuk.
// Höjden räknas från golvet och djupet från väggen. Punkterna 7-13 är varvet. rundsida -1 spegelvänder.
constexpr int KURVSLUT = 19;
static V3 kurvpunkt(const Fagel &g, int i, float vagg_z) {
	static const V3 IN[7] = { { -4.2f, 4.6f, -17.f }, { -2.9f, 3.7f, -12.4f }, { -1.75f, 2.9f, -8.2f }, { -.95f, 2.3f, -4.9f }, { -.40f, 1.90f, -2.5f }, { -.05f, 1.72f, -.85f }, { .20f, 1.78f, .40f } };
	static const V3 UT[7] = { { -.20f, 1.80f, .40f }, { .08f, 1.80f, -.85f }, { .50f, 2.05f, -2.5f }, { 1.2f, 2.6f, -4.9f }, { 2.2f, 3.4f, -8.2f }, { 3.4f, 4.4f, -12.4f }, { 4.8f, 5.6f, -17.f } };
	V3 p;
	if (i < 7 || i > 13) {
		p = i < 7 ? IN[i] : UT[i - 14];
		p.z += vagg_z;
	} else {
		const float a = (48 + 44 * (i - 7)) * PI / 180, r = 1.50f * g.vid;
		p = { std::sin(a) * r, 1.95f + .06f * std::sin(i * 2.1f + g.id), -std::cos(a) * r };
	}
	return { p.x * g.rundsida, p.y + GOLV_RUM, p.z };
}
static void kurva(const Fagel &g, float u, float vagg_z, V3 &p, V3 &d, V3 &dd) { // läge, första och andra derivatan
	const int i = std::max(1, std::min(KURVSLUT - 1, (int)u));
	const float t = u - i, q = 1 - t;
	const V3 a = kurvpunkt(g, i - 1, vagg_z), b = kurvpunkt(g, i, vagg_z), c = kurvpunkt(g, i + 1, vagg_z), e = kurvpunkt(g, i + 2, vagg_z);
	p = (a * (q * q * q) + b * (3 * t * t * t - 6 * t * t + 4) + c * (-3 * t * t * t + 3 * t * t + 3 * t + 1) + e * (t * t * t)) * (1 / 6.f);
	d = ((b - a) * (q * q) + (c - b) * (1 + 2 * t - 2 * t * t) + (e - c) * (t * t)) * .5f;
	dd = (c - b * 2.f + a) * q + (e - c * 2.f + b) * t;
}
// Fram till vag0 en mjuk övergång från den fria flykten, därefter kurvan.
void Varld::rumskurva(const Fagel &g, float u, V3 &p, V3 &d, V3 &dd) const {
	const float t = u - (g.vag0 - 1);
	if (t >= 1.f) {
		kurva(g, u, vagg_z, p, d, dd);
		return;
	}
	V3 p1, d1;
	kurva(g, (float)g.vag0, vagg_z, p1, d1, dd);
	const V3 p0 = g.vagp, m0 = g.vagd, m1 = norm(d1) * langd(m0);
	const float t2 = t * t, t3 = t2 * t;
	p = p0 * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + p1 * (3 * t2 - 2 * t3) + m1 * (t3 - t2);
	d = (p0 - p1) * (6 * t2 - 6 * t) + m0 * (3 * t2 - 4 * t + 1) + m1 * (3 * t2 - 2 * t);
	dd = (p0 - p1) * (12 * t - 6) + m0 * (6 * t - 4) + m1 * (6 * t - 2);
}
static V3 krokning(V3 d, V3 dd) { // sidkraften per fart i kvadrat
	const V3 t = norm(d);
	return (dd - t * dot(dd, t)) * (1.f / std::max(dot(d, d), 1e-3f));
}
float Varld::rumsfart(const Fagel &g, V3 p) const { // bromsar in mot öppningen och ökar när den är ute igen
	const float s = vagg_z - .3f - p.z;
	return s <= 0 ? g.infart : std::min(g.fart, std::sqrt(g.infart * g.infart + 9.f * s));
}
// Går det att svänga in på kurvan härifrån utan att det blir för tvärt? Då börjar den.
bool Varld::in_i_rummet(Fagel &g) {
	const float fart = langd(g.v);
	for (int k = 1; k <= 3; k++) {
		V3 p, d, dd;
		kurva(g, (float)k, vagg_z, p, d, dd);
		const float l = langd(p - g.p);
		if (l < 4.f || g.p.z > p.z + 6.f) {
			continue;
		}
		g.vag0 = k;
		g.vagp = g.p;
		g.vagd = norm(g.v) * (l * 1.1f);
		bool bra = true;
		for (int i = 0; i <= 24 && bra; i++) {
			rumskurva(g, k - 1 + i / 24.f, p, d, dd);
			const float v = i < 7 ? std::max(fart, rumsfart(g, p)) : rumsfart(g, p);
			bra = langd(d) > l * .45f && std::fabs(d.y) < langd(d) * .6f && langd(krokning(d, dd)) * v * v < 24.f && p.z < vagg_z - 3.f && p.y > 1.1f && fart < rumsfart(g, p) + 4.f;
		}
		if (bra) {
			g.runda = 2;
			g.vag = (float)(k - 1);
			return true;
		}
	}
	return false;
}
void Varld::genom_rummet(Fagel &g, float dt) {
	V3 p, d, dd;
	rumskurva(g, g.vag, p, d, dd);
	const float fore = langd(g.v);
	float v = fore;
	V3 pf, df, ddf; // en tiondels sekund framåt: krängningen börjar strax före svängen
	rumskurva(g, std::min((float)KURVSLUT, g.vag + v * .11f / std::max(langd(d), .1f)), pf, df, ddf);
	const V3 kr = krokning(df, ddf);
	const float mal = std::min(rumsfart(g, p), std::sqrt(26.f / std::max(langd(kr), 1e-3f)));
	v = std::max(1.f, v + klamp(mal - v, -9.f * dt, 6.f * dt));
	float kvar = v * dt; // så här långt ska den, även över skarven där övergången blir kurva
	for (int i = 0; i < 2 && kvar > 0; i++) {
		rumskurva(g, g.vag, p, d, dd);
		rumskurva(g, g.vag + kvar * .5f / std::max(langd(d), .1f), pf, df, ddf);
		const float l = std::max(langd(g.vag < g.vag0 && g.vag + kvar * .5f / std::max(langd(d), .1f) >= g.vag0 ? d : df), .1f);
		if (g.vag < g.vag0 && g.vag + kvar / l > g.vag0) {
			kvar -= (g.vag0 - g.vag) * l;
			g.vag = (float)g.vag0;
		} else {
			g.vag += kvar / l;
			kvar = 0;
		}
	}
	const bool klar = g.vag >= KURVSLUT;
	rumskurva(g, std::min(g.vag, (float)KURVSLUT), p, d, dd);
	g.p = p + d * std::max(0.f, g.vag - KURVSLUT);
	g.v = norm(d) * v;
	g.a = bland(g.a, kr * (v * v) + norm(d) * ((v - fore) / std::max(dt, 1e-4f)), 1.f - std::exp(-dt * 9.f));
	const float sakta = 1.f - mjuk(4.5f, 9.f, v);
	g.amp += (.95f + .22f * sakta - g.amp) * std::min(1.f, dt * 5.f);
	g.frekvens = artpar(g.art).slag * (1.f + .10f * sakta);
	g.glid += (0.f - g.glid) * std::min(1.f, dt * 4.f);
	vrid(g, .06f + .24f * sakta, dt); // reser sig när den bromsar
	if (klar) {
		g.runda = 0;
		g.rundor++;
		g.t_mal = 0;
	}
}

void Varld::flyg(Fagel &g, float dt) {
	if (g.runda == 1 && in_i_rummet(g)) {
		g.ryck = {};
	}
	if (g.runda == 2) {
		genom_rummet(g, dt);
		return;
	}
	const ArtPar &a = artpar(g.art);
	V3 onskad;
	float kraft = a.sving * (.8f + .4f * g.svarighet), fram = 7.f;
	float nick = .06f;
	if (g.lage == F_LYFTER) {
		const float u = g.tl;
		const V3 ut = norm({ g.mal.x - g.p.x, 0, g.mal.z - g.p.z });
		const float vy = a.lyft * 6.0f * mjuk(-.02f, .18f, u) * (1.f - .35f * mjuk(.7f, 1.5f, u)), vx = g.fart * mjuk(.0f, 1.5f, u) * .9f + .8f;
		onskad = ut * vx + V3{ 0, vy, 0 };
		kraft = 26.f;
		fram = 26.f;
		nick = (g.art == A_KNIPA ? .30f : .72f) * (1.f - mjuk(.45f, 1.5f, u));
		g.amp += (1.28f - g.amp) * std::min(1.f, dt * 14.f);
		g.frekvens = a.slag * 1.16f;
		if (u > 1.25f) {
			g.lage = F_FLYGER;
			g.tl = 0;
		}
	} else {
		float fart = g.fart;
		if (g.lage == F_FLYR) {
			fart *= 1.30f;
		} else {
			g.t_mal -= dt;
			if (g.t_mal < 0 || langd(g.mal - g.p) < 3.5f) {
				valj_mal(g);
			}
			g.t_ryck -= dt;
			if (g.t_ryck < 0) { // krickan kastar sig
				g.t_ryck = .35f + .9f * g.s.f();
				g.ryck = V3{ g.s.pm(), g.s.pm() * .55f, g.s.pm() * .4f } * (a.ryck * a.sving * .75f);
			}
			g.ryck = g.ryck * std::exp(-dt * 3.4f);
		}
		V3 mot = g.mal - g.p;
		onskad = norm(mot) * fart;
		if (g.runda == 1) { // mot kurvans början. Går det inte att svänga in på den blir det inget besök
			V3 p, d, dd;
			kurva(g, 1.f, vagg_z, p, d, dd);
			onskad = norm(p - norm(d) * 4.f - g.p) * fart;
			g.ryck = {};
			g.t_mal = 1.f;
			g.vag += dt;
			if (g.vag > 3.5f) {
				g.runda = 0;
				g.rundor++;
				g.t_mal = 0;
			}
		}
		if (rum) { // aldrig fritt mot väggen: den bromsar och viker av i tid
			const float djup = vagg_z - 6.f - g.p.z, mest = djup > 0 ? std::sqrt(15.f * djup) : 3.f * djup;
			onskad.z = std::min(onskad.z, mest);
			if (g.v.z > mest) {
				onskad.x += (std::fabs(g.v.x) > 2.5f ? (g.v.x > 0 ? 1.f : -1.f) : (g.p.x > 0 ? -1.f : 1.f)) * (g.v.z - mest) * 4.f;
				g.ryck = {};
				kraft = std::max(kraft, 40.f);
			}
		}
		if (g.p.y < 1.4f && onskad.y < .6f && !g.runda) {
			onskad.y = 1.8f;
		}
		const float r = std::sqrt(g.p.x * g.p.x + g.p.z * g.p.z);
		if (r < 9.f && !rum) { // aldrig rakt över huvudet
			const V3 ut = { g.p.x / r, 0, g.p.z / r };
			onskad = onskad + ut * ((9.f - r) * 2.2f);
		}
		const float stiger = klamp(g.v.y / std::max(3.f, g.fart), -.5f, .6f);
		const float amp = klamp(.80f + stiger * .75f + .16f * std::sin(g.t * 1.1f + g.id), .32f, 1.2f);
		g.amp += (amp - g.amp) * std::min(1.f, dt * 5.f);
		g.frekvens = a.slag * (g.lage == F_FLYR ? 1.12f : 1.f) * (.96f + .10f * stiger);
		g.glid += ((stiger < -.14f ? 1.f : 0.f) - g.glid) * std::min(1.f, dt * 4.f); // glider när den sjunker
	}
	// Kraften delas i framåt och åt sidan. Svängarna blir mjuka och anden lutar sig in i dem.
	const V3 d = norm(g.v, norm(onskad));
	V3 acc = (onskad - g.v) * 3.2f + g.ryck;
	float langs = dot(acc, d);
	V3 tvars = acc - d * langs;
	const float tl = langd(tvars);
	if (tl > kraft) {
		tvars = tvars * (kraft / tl);
	}
	langs = klamp(langs, -8.f, fram);
	acc = d * langs + tvars;
	g.a = bland(g.a, acc, 1.f - std::exp(-dt * 9.f));
	g.v += g.a * dt;
	g.p += g.v * dt;
	if (rum && g.p.z > vagg_z - 1.2f) { // händer inte, men ingen and får komma genom väggen
		g.p.z = vagg_z - 1.2f;
		g.v.z = std::min(g.v.z, 0.f);
	}
	vrid(g, nick, dt);
}

// Vridningen: nosen dit den flyger, ryggen dit kraften pekar.
void Varld::vrid(Fagel &g, float nick, float dt) {
	V3 fr = norm(g.v, { 0, 0, -1 });
	const V3 plan = norm({ fr.x, 0, fr.z }, { 0, 0, -1 });
	fr = norm(plan * std::max(.25f, std::sqrt(std::max(0.f, 1.f - fr.y * fr.y))) + V3{ 0, fr.y * .8f + nick, 0 });
	V3 lat = g.a - fr * dot(g.a, fr);
	lat.y *= .25f;
	const V3 upp = norm(V3{ 0, 9.81f, 0 } + lat * 1.05f);
	const Kv mal = blickrikt(fr, upp);
	g.q = slerp(g.q, mal, 1.f - std::exp(-dt * 9.f));
}

// ---------------------------------------------------------------- träffad

void Varld::falla(Fagel &g, V3 rikt, float kraft, int hagel, float avst, int skott_id) {
	g.lage = F_TRAFFAD;
	g.tl = 0;
	g.hagel = hagel;
	g.v = g.v * .52f + rikt * (1.6f * kraft) + V3{ 0, .8f, 0 };
	const V3 ax = norm(kryss(rikt, { 0, 1, 0 }));
	g.w = ax * (-3.5f - 3.f * g.s.f()) + norm(g.v) * (g.s.pm() * 7.f) + V3{ 0, g.s.pm() * 4.f, 0 };
	fjadrar(g.p, g.v * .45f + rikt * 2.2f, g.art, 16 + (int)(8 * kraft), kraft);
	Varldshandelse h;
	h.typ = W_TRAFF;
	h.id = g.id;
	h.art = g.art;
	h.a = avst;
	h.b = (float)hagel;
	h.c = langd(g.v);
	h.p = g.p;
	h.v = g.v;
	h.skott = skott_id;
	lagg(h);
}

void Varld::fall(Fagel &g, float dt) {
	const float fart = langd(g.v);
	V3 acc = V3{ 0, -9.4f, 0 } - g.v * (.062f * fart) + vind * .25f;
	const V3 fore = g.p;
	g.v += acc * dt;
	g.p += g.v * dt;
	if (rum && (fore.z > vagg_z) != (g.p.z > vagg_z)) { // genom öppningen eller mot väggen?
		const float h = g.p.y - GOLV_RUM;
		if (std::fabs(g.p.x) > 1.58f || h < .45f || h > 2.30f) {
			g.p.z = fore.z;
			g.v = { g.v.x * .5f, g.v.y, g.v.z * -.25f };
		}
	}
	const float wl = langd(g.w);
	if (wl > 1e-4f) {
		g.q = kvnorm(mul(axelvinkel(g.w * (1.f / wl), wl * dt), g.q));
	}
	g.w = g.w * std::exp(-dt * .35f);
	g.amp += (.35f - g.amp) * std::min(1.f, dt * 7.f);
	g.frekvens = 5.f;
	if (g.s.f() < dt * 16.f) { // några fjädrar på vägen ner
		fjadrar(g.p, g.v * .3f, g.art, 1, .3f);
	}
	const bool inne = rum && g.p.z > vagg_z;
	const int u = inne ? U_BRYGGA : underlag(g.p.x, g.p.z);
	const float mark = inne ? GOLV_RUM : (u == U_BRYGGA ? 0.f : std::max(VATTEN_Y, markhojd(g.p.x, g.p.z)));
	if (g.p.y < mark + .05f || (u == U_VASS && g.p.y < mark + .5f && g.tl > .3f && fart < 9.f)) {
		const bool vatten = u == U_VATTEN || (u == U_VASS && markhojd(g.p.x, g.p.z) < VATTEN_Y);
		g.p.y = mark + (vatten ? -.02f : .06f);
		g.lage = F_NERE;
		g.tl = 0;
		g.v = {};
		g.w = {};
		const V3 plan = g.q.w == 0 ? V3{ 0, 0, -1 } : rot(g.q, { 0, 0, -1 });
		g.q = mul(blickrikt(norm({ plan.x, 0, plan.z }, { 0, 0, -1 }), { 0, 1, 0 }), axelvinkel({ 0, 0, 1 }, 2.7f + .3f * g.s.pm())); // på rygg
		if (vatten) {
			plask(g.p, u == U_VASS ? .75f : 1.f);
		} else {
			damm(g.p, 7);
			fjadrar(g.p + V3{ 0, .15f, 0 }, { 0, 1.2f, 0 }, g.art, 6, .5f);
		}
		Varldshandelse h;
		h.typ = W_NERE;
		h.id = g.id;
		h.art = g.art;
		h.a = (float)u;
		h.b = fart;
		h.p = g.p;
		lagg(h);
	}
}

// ---------------------------------------------------------------- skelettet

struct M34 { // rader: x y z + flytt
	float m[12];
};
static M34 fran_kv(Kv q, V3 p, float sx = 1) {
	const V3 x = rot(q, { 1, 0, 0 }) * sx, y = rot(q, { 0, 1, 0 }), z = rot(q, { 0, 0, 1 });
	return { { x.x, y.x, z.x, p.x, x.y, y.y, z.y, p.y, x.z, y.z, z.z, p.z } };
}
static M34 mul(const M34 &a, const M34 &b) {
	M34 r;
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 4; j++) {
			r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j] + (j == 3 ? a.m[i * 4 + 3] : 0.f);
		}
	}
	return r;
}
static M34 kring(V3 led, Kv q, float sx = 1) { // vridning kring en led
	M34 a = fran_kv(q, led, sx);
	const V3 r = { a.m[0] * led.x + a.m[1] * led.y + a.m[2] * led.z, a.m[4] * led.x + a.m[5] * led.y + a.m[6] * led.z,
		a.m[8] * led.x + a.m[9] * led.y + a.m[10] * led.z };
	a.m[3] = led.x - r.x;
	a.m[7] = led.y - r.y;
	a.m[11] = led.z - r.z;
	return a;
}

void Varld::animera(Fagel &g, float dt) {
	const float fas0 = g.fas;
	const bool dod = g.lage >= F_TRAFFAD;
	const float glid = dod ? 0.f : g.glid;
	g.fas += dt * g.frekvens * 6.28318f * (1.f - .75f * glid);
	if (!dod && g.lage != F_GOMD && std::floor(g.fas / 6.28318f) > std::floor(fas0 / 6.28318f) && glid < .5f) {
		Varldshandelse h; // ett vingslag nedåt börjar
		h.typ = W_VINGSLAG;
		h.id = g.id;
		h.art = g.art;
		h.a = klamp(g.amp, 0.f, 1.3f);
		h.p = g.p;
		h.v = g.v;
		h.skott = (int)g.slagnr++;
		lagg(h);
	}
	const float A = artpar(g.art).amp * g.amp * (1.f - .85f * glid);
	const float c = std::cos(g.fas), sn = std::sin(g.fas), ner = std::max(0.f, sn), upp = std::max(0.f, -sn);
	// En levande fågel slår lika med båda vingarna. När den är träffad eller buren hänger de olika: sned = 1 för den som är lösast.
	const V3 axl{ .052f, .046f, -.050f }, hand{ .235f, .052f, -.078f }, topp{ .372f, .052f, -.052f };
	M34 vb[2][3];
	for (int sida = 0; sida < 2; sida++) {
		const float sned = ((g.id ^ sida) & 1) ? 1.f : 0.f;
		float vik = 0, uppat = 0; // hopfälld, uppfläkt av luften
		if (g.lage == F_TRAFFAD) {
			uppat = mjuk(.10f, .45f, g.tl) * (bland(.62f, .92f, sned) + .2f * std::sin(g.tl * bland(13.f, 17.f, sned) + sida * 2.f));
			vik = mjuk(.10f, .50f, g.tl) * .30f * (1.f - sned);
		} else if (g.lage == F_NERE) {
			vik = mjuk(0.f, .5f, g.tl) * bland(.66f, .42f, sned);
		} else if (g.lage == F_HAMTAD || g.lage == F_BUREN) {
			vik = bland(.86f, .52f, sned);
		} else if (g.lage == F_GOMD) {
			vik = 1;
		}
		const float lev = 1.f - std::max(vik, uppat);
		float elev = (.13f + A * c * .92f) * lev + uppat * 1.15f + vik * -.30f;
		float svep = (-.08f + .30f * sn * g.amp) * lev + uppat * -.25f + vik * .35f; // + = framåt
		const float vrid = (-.34f * ner + .42f * upp) * g.amp * lev;
		float e2 = (-.12f - .80f * upp * g.amp + .16f * ner) * lev + uppat * .35f - vik * .1f;
		const float s2 = -(.10f + .72f * upp * g.amp) * lev - uppat * .3f - vik * 1.95f;
		const float e3 = (.34f * ner - .26f * upp) * g.amp * lev + uppat * .3f, s3 = -(.10f + .30f * upp) * lev - vik * .15f;
		if (g.lage == F_HAMTAD || g.lage == F_BUREN) { // den ena ligger mot kroppen, den andra hänger löst och öppen
			elev = bland(-.34f, -.80f, sned);
			svep = bland(.30f, -.12f, sned);
			e2 = bland(-.12f, -.34f, sned);
		}
		// + svep = framåt: kring y-axeln vrids +x mot -z med positiv vinkel
		M34 *w = vb[sida];
		w[0] = kring(axl, mul(axelvinkel({ 0, 1, 0 }, svep), mul(axelvinkel({ 0, 0, 1 }, elev), axelvinkel({ 1, 0, 0 }, vrid))), 1.f - vik * .24f - .31f * mjuk(.86f, 1.f, vik));
		w[1] = mul(w[0], kring(hand, mul(axelvinkel({ 0, 1, 0 }, s2), axelvinkel({ 0, 0, 1 }, e2))));
		w[2] = mul(w[1], kring(topp, mul(axelvinkel({ 0, 1, 0 }, s3), axelvinkel({ 0, 0, 1 }, e3))));
	}

	// Kroppen gungar i takt med vingarna medan huvudet hålls stilla.
	const float gung = dod ? 0.f : -.016f * A * c;
	M34 b[FAGELBEN];
	b[0] = fran_kv(axelvinkel({ 1, 0, 0 }, dod ? 0.f : .035f * sn * g.amp), { 0, gung, 0 });
	const V3 hals{ 0, .034f, -.118f }, huvud{ 0, .060f, -.232f }, stjart{ 0, .012f, .165f };
	float hn = 0, hs = 0, halsn = 0;
	if (g.lage == F_LYFTER) {
		halsn = -.45f * (1.f - mjuk(.5f, 1.4f, g.tl));
		hn = .15f;
	} else if (g.lage == F_TRAFFAD) {
		halsn = -.7f + .3f * std::sin(g.tl * 11.f);
		hn = -.4f;
		hs = .5f * std::sin(g.tl * 9.f);
	} else if (g.lage == F_BUREN) {
		halsn = -1.10f;
		hn = -.95f;
		hs = .2f;
	} else if (g.lage == F_NERE || g.lage == F_HAMTAD) {
		halsn = -.55f;
		hn = -.5f;
		hs = .35f;
	} else if (g.lage != F_GOMD) {
		hs = klamp(g.blick.x, -.6f, .6f);
		hn = klamp(g.blick.y, -.4f, .4f);
	} else {
		halsn = .75f;
		hn = -.7f;
	}
	b[1] = mul(b[0], kring(hals, axelvinkel({ 1, 0, 0 }, halsn - gung * 5.f)));
	b[2] = mul(b[1], kring(huvud, mul(axelvinkel({ 0, 1, 0 }, -hs), axelvinkel({ 1, 0, 0 }, hn + gung * 3.f))));
	if (g.lage == F_BUREN) { // Skvätts käkar trycker ihop halsens fjädrar
		constexpr float KLAM = .92f, uy = .9372f, uz = .3488f, cy = .0475f, cz = -.192f; // tvärs halsen, och halsens mitt
		const float a = 1 + (KLAM - 1) * uy * uy, c_ = (KLAM - 1) * uy * uz, d_ = 1 + (KLAM - 1) * uz * uz;
		M34 k = fran_kv(axelvinkel({ 1, 0, 0 }, 0), { 0, cy - a * cy - c_ * cz, cz - c_ * cy - d_ * cz });
		k.m[5] = a, k.m[6] = c_, k.m[9] = c_, k.m[10] = d_;
		b[1] = mul(b[1], k);
	}
	const float broms = g.lage == F_LYFTER ? .5f * (1.f - mjuk(.4f, 1.3f, g.tl)) : 0.f;
	b[3] = mul(b[0], kring(stjart, axelvinkel({ 1, 0, 0 }, -broms - .05f * sn + (dod ? -.4f : 0.f)), 1.f + broms * 1.1f));
	for (int k = 0; k < 3; k++) {
		b[7 + k] = mul(b[0], vb[1][k]);
		M34 sp = vb[0][k]; // vänster vinge är höger i spegel
		sp.m[1] = -sp.m[1];
		sp.m[2] = -sp.m[2];
		sp.m[3] = -sp.m[3];
		sp.m[4] = -sp.m[4];
		sp.m[8] = -sp.m[8];
		b[4 + k] = mul(b[0], sp);
	}
	const float dingla = g.lage == F_LYFTER ? 1.25f * (1.f - mjuk(.5f, 1.3f, g.tl)) : (dod ? .9f : 0.f);
	for (int k = 0; k < 2; k++) {
		b[10 + k] = mul(b[0], kring({ k ? .03f : -.03f, -.052f, .085f }, axelvinkel({ 1, 0, 0 }, dingla + .1f * std::sin(g.t * 13.f + k * 2.f) * dingla)));
	}
	std::memcpy(g.ben, b, sizeof g.ben);
}

void Varld::buren(float *ut) {
	Fagel g;
	g.lage = F_BUREN;
	animera(g, 0);
	std::memcpy(ut, g.ben, sizeof g.ben);
}

// ---------------------------------------------------------------- lerduvor och tavlor

int Varld::ny_duva(V3 fran, V3 fart) {
	for (Duva &q : d) {
		if (!q.pa) {
			q = Duva();
			q.id = nasta_id++;
			q.pa = true;
			q.p = fran;
			q.v = fart;
			return q.id;
		}
	}
	return -1;
}

void Varld::satt_tavla(int id, const Pose &po, bool rund, float bx, float by, bool pa, int64_t tid) {
	Tavla *ledig = nullptr;
	for (Tavla &q : tavlor) {
		if (q.pa && q.id == id) {
			ledig = &q;
			break;
		}
		if (!q.pa && !ledig) {
			ledig = &q;
		}
	}
	if (!ledig || (!pa && ledig->id != id)) {
		return;
	}
	if (!ledig->pa || ledig->id != id) {
		ledig->minne.nolla();
	}
	ledig->id = id;
	ledig->pa = pa;
	ledig->rund = rund;
	ledig->po = po;
	ledig->bx = bx;
	ledig->by = by;
	ledig->minne.lagg(tid, po.p, po.q);
}

void Varld::rensa(bool tavlor_ocksa) {
	for (Fagel &g : f) {
		g.pa = false;
	}
	for (Duva &q : d) {
		q.pa = false;
	}
	for (Svarm &q : svarmar) {
		q.pa = false;
	}
	if (tavlor_ocksa) {
		for (Tavla &q : tavlor) {
			q.pa = false;
			q.id = -1;
		}
	}
}

// ---------------------------------------------------------------- träffar

// Kortaste avståndet mellan en sträcka (p0-p1) och en annan (q0-q1). Ger också var på den första.
static float strackor(V3 p0, V3 p1, V3 q0, V3 q1, float &u) {
	const V3 d1 = p1 - p0, d2 = q1 - q0, r = p0 - q0;
	const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r), c = dot(d1, r), b = dot(d1, d2), den = a * e - b * b;
	if (e <= 1e-9f) { // en punkt, som lerduvan
		u = a > 1e-9f ? klamp(-c / a, 0.f, 1.f) : 0.f;
		return langd(p0 + d1 * u - q0);
	}
	float sa = den > 1e-9f ? klamp((b * f - c * e) / den, 0.f, 1.f) : 0.f;
	float ta = e > 1e-9f ? (b * sa + f) / e : 0.f;
	if (ta < 0) {
		ta = 0;
		sa = a > 1e-9f ? klamp(-c / a, 0.f, 1.f) : 0.f;
	} else if (ta > 1) {
		ta = 1;
		sa = a > 1e-9f ? klamp((b - c) / a, 0.f, 1.f) : 0.f;
	}
	u = sa;
	return langd(p0 + d1 * sa - q0 - d2 * ta);
}

bool Varld::traffa_linje(V3 o, V3 r, int64_t t, float max_l, int skott_id, bool rapport) {
	float bast = max_l;
	Tavla *bt = nullptr;
	float tx = 0, ty = 0;
	for (Tavla &q : tavlor) {
		if (!q.pa) {
			continue;
		}
		Pose po = q.po;
		q.minne.vid(t, po.p, po.q);
		const V3 n = po.ut_rikt({ 0, 0, 1 });
		const float nd = dot(n, r);
		if (nd > -.05f) {
			continue;
		}
		const float l = dot(po.p - o, n) / nd;
		if (l < 0 || l > bast) {
			continue;
		}
		const V3 k = po.in(o + r * l);
		if (q.rund ? k.x * k.x + k.y * k.y <= q.bx * q.bx : (std::fabs(k.x) <= q.bx && std::fabs(k.y) <= q.by)) {
			bast = l;
			bt = &q;
			tx = k.x;
			ty = k.y;
		}
	}
	Duva *bd = nullptr;
	for (Duva &q : d) {
		if (!q.pa || !q.hel) {
			continue;
		}
		V3 p = q.p;
		Kv kq;
		q.minne.vid(t, p, kq);
		float u;
		const float av = strackor(o, o + r * bast, p, p, u);
		if (av < .115f * traffyta) {
			bast *= u;
			bd = &q;
			bt = nullptr;
		}
	}
	Fagel *bf = nullptr, *narm = nullptr;
	float nv = 1e9f;
	V3 nd_, nfart;
	for (Fagel &g : f) {
		if (!g.pa || (g.lage != F_LYFTER && g.lage != F_FLYGER && g.lage != F_FLYR)) {
			continue;
		}
		V3 p = g.p;
		Kv q = g.q;
		g.minne.vid(t, p, q);
		const ArtPar &a = artpar(g.art);
		const V3 ax = rot(q, { 0, .02f, -1 }) * (a.halva * a.skala);
		float u;
		const float av = strackor(o, o + r * bast, p - ax * .8f, p + ax, u);
		if (av < a.radie * traffyta) {
			bast *= u;
			bf = &g;
			bt = nullptr;
			bd = nullptr;
		}
		const float l = std::max(1.f, dot(p - o, r));
		const V3 fel = o + r * l - p;
		if (langd(fel) / l < nv) {
			nv = langd(fel) / l;
			narm = &g;
			nd_ = fel;
			nfart = g.v;
		}
	}
	if (!rapport) {
		return bt || bd || bf;
	}
	Varldshandelse h;
	h.skott = skott_id;
	h.p = o + r * bast;
	if (bf) {
		falla(*bf, r, 1.f, 1, bast, skott_id);
		return true;
	}
	if (bd) {
		bd->hel = false;
		bd->pa = false;
		skarvor(bd->p, bd->v * .55f + r * 5.f);
		h.typ = W_DUVA;
		h.id = bd->id;
		h.a = bast;
		h.b = 1;
		lagg(h);
		return true;
	}
	if (bt) {
		h.typ = W_TAVLA;
		h.id = bt->id;
		h.a = tx;
		h.b = ty;
		h.c = bast;
		lagg(h);
		return true;
	}
	// Bom: var skottet slog ner, och hur det låg mot närmaste and.
	float l = 0;
	bool slog = false;
	for (float s1 = 2.f; s1 < 95.f && r.y < .02f; s1 += 1.f + s1 * .03f) {
		const V3 q = o + r * s1;
		if (q.y < std::max(VATTEN_Y, markhojd(q.x, q.z))) {
			float a = l, b = s1;
			for (int k = 0; k < 12; k++) {
				const float m = (a + b) * .5f;
				const V3 w = o + r * m;
				(w.y < std::max(VATTEN_Y, markhojd(w.x, w.z)) ? b : a) = m;
			}
			l = b;
			slog = true;
			break;
		}
		l = s1;
	}
	if (slog) {
		h.typ = W_NEDSLAG;
		h.p = o + r * l;
		h.id = underlag(h.p.x, h.p.z);
		h.a = l;
		if (h.id == U_VATTEN || h.id == U_VASS) {
			plask(h.p, .42f);
		} else {
			damm(h.p, 6);
		}
		lagg(h);
	}
	h.typ = W_BOM;
	h.id = narm ? narm->id : 0;
	h.a = h.b = 0;
	h.c = narm ? nv : -1.f;
	if (narm) {
		const V3 fr = norm(nfart);
		h.a = dot(nd_, fr);
		h.b = nd_.y - fr.y * h.a;
		h.p = narm->p;
	}
	lagg(h);
	return false;
}

void Varld::skott(const Skott &k) {
	mynning(k);
	if (k.typ == V_PISTOL) {
		const V3 oga_bak = k.fran; // siktlinjen börjar vid kornet
		traffa_linje(oga_bak, k.rikt, k.t, 160.f, k.nr, true);
		return;
	}
	Svarm *q = &svarmar[0];
	for (Svarm &x : svarmar) {
		if (!x.pa) {
			q = &x;
			break;
		}
		if (x.t0 < q->t0) {
			q = &x;
		}
	}
	*q = Svarm();
	q->pa = true;
	q->t0 = q->till = k.t;
	q->skott = k.nr;
	q->o = k.fran;
	q->d = k.rikt;
	const V3 hoger = k.po.ut_rikt({ 1, 0, 0 }), upp = k.po.ut_rikt({ 0, 1, 0 });
	const float spridning = vapenmatt(k.typ).spridning[std::min(std::max((int)k.pipa, 0), PIPOR - 1)];
	for (int i = 0; i < HAGEL; i++) {
		const float r = i == 0 ? 0.f : spridning * std::sqrt(-2.f * std::log(1.f - .985f * s.f())), v = s.f() * 6.28318f;
		q->rikt[i] = norm(k.rikt + hoger * (r * std::cos(v)) + upp * (r * std::sin(v)));
		q->v0[i] = HAGELFART * (i == 0 ? 1.f : 1.f + .035f * s.pm() - .03f * s.f());
		q->lever[i] = 1;
	}
}

// Bilden som räknas nu visas först om 20 till 50 ms, men skottet gick alldeles nyss. Haglen följs därför alltid från mynningen och
// vidare utan glapp. Började de vid förra bildens tid skulle allt som är närmare än tio meter redan vara passerat.
void Varld::folj(Svarm &q, int64_t tid, float dt) {
	if (q.till >= tid) { // klockan går fel: haglen ska flyga ändå
		const int64_t bak = q.till - (tid - (int64_t)(dt * 1e9f));
		q.till -= bak;
		q.t0 -= bak;
	}
	while (q.pa && q.till < tid) { // korta bitar, så att det stämmer även när en bild har hackat
		const int64_t b = std::min(tid, q.till + 12 * MS);
		svarmsteg(q, q.till, b);
		q.till = b;
	}
}

// Haglen flyger i verklig fart. Under varje bit jämförs varje hagels väg med fågelns väg under samma tid.
void Varld::svarmsteg(Svarm &q, int64_t ta, int64_t tb) {
	const float a = std::max(0.f, (ta - q.t0) * 1e-9f), b = (tb - q.t0) * 1e-9f;
	if (b <= a) {
		return;
	}
	V3 p0[HAGEL], p1[HAGEL];
	for (int i = 0; i < HAGEL; i++) {
		p0[i] = q.o + q.rikt[i] * hagelvag(q.v0[i], a);
		p1[i] = q.o + q.rikt[i] * hagelvag(q.v0[i], b);
	}
	q.s = hagelvag(HAGELFART, b);
	Tavla *bt = nullptr; // tavlor: första haglet är svärmens mitt
	Pose bpo;
	V3 bk;
	float bast = 1e9f;
	for (Tavla &g : tavlor) {
		if (!g.pa || q.slog) {
			continue;
		}
		Pose fore = g.po, po = g.po;
		g.minne.vid(ta, fore.p, fore.q);
		g.minne.vid(tb, po.p, po.q);
		const V3 k0 = fore.in(p0[0]), k1 = po.in(p1[0]);
		if (k0.z <= 0 || k1.z > 0) {
			continue;
		}
		const float u = k0.z / (k0.z - k1.z);
		const V3 k = bland(k0, k1, u);
		// Svärmen är bred, så kanten räknas också. Men den skylt som siktet verkligen är på går alltid före grannen.
		const float kant = .12f * (g.rund ? g.bx : std::min(g.bx, g.by));
		const float utanfor = g.rund ? std::sqrt(k.x * k.x + k.y * k.y) - g.bx : std::max(std::fabs(k.x) - g.bx, std::fabs(k.y) - g.by);
		const float ordning = u + (utanfor > 0 ? 2.f : 0.f);
		if (utanfor <= kant && ordning < bast) {
			bast = ordning;
			bt = &g;
			bpo = po;
			bk = k;
		}
	}
	if (bt) {
		Varldshandelse h;
		h.typ = W_TAVLA;
		h.id = bt->id;
		h.a = bk.x;
		h.b = bk.y;
		h.c = bland(hagelvag(HAGELFART, a), q.s, bast >= 2.f ? bast - 2.f : bast);
		h.p = bpo.ut({ bk.x, bk.y, 0 });
		h.skott = q.skott;
		lagg(h);
		q.slog = true;
		q.traffar++;
		for (int i = 0; i < HAGEL; i++) { // hagel som träffar samma tavla stannar där
			const V3 z = bpo.in(q.o + q.rikt[i] * h.c);
			if (std::fabs(z.x) < bt->bx && std::fabs(z.y) < (bt->rund ? bt->bx : bt->by)) {
				q.lever[i] = 0;
			}
		}
	}
	for (Duva &g : d) {
		if (!g.pa || !g.hel) {
			continue;
		}
		V3 g0 = g.p, g1 = g.p;
		Kv kq;
		g.minne.vid(std::max(ta, q.t0), g0, kq);
		g.minne.vid(tb, g1, kq);
		int n = 0;
		for (int i = 0; i < HAGEL; i++) {
			float u;
			if (q.lever[i] && strackor(p0[i] - g0, p1[i] - g1, {}, {}, u) < .085f * traffyta) {
				q.lever[i] = 0;
				n++;
			}
		}
		g.hagel += n;
		if (g.hagel >= 1) {
			g.hel = false;
			g.pa = false;
			skarvor(g.p, g.v * .55f + q.d * 4.f);
			q.traffar++;
			Varldshandelse h;
			h.typ = W_DUVA;
			h.id = g.id;
			h.a = langd(g.p - q.o);
			h.b = (float)g.hagel;
			h.p = g.p;
			h.skott = q.skott;
			lagg(h);
		}
	}
	for (Fagel &g : f) {
		if (!g.pa || (g.lage != F_LYFTER && g.lage != F_FLYGER && g.lage != F_FLYR)) {
			continue;
		}
		V3 g0 = g.p, g1 = g.p;
		Kv kq = g.q;
		g.minne.vid(std::max(ta, q.t0), g0, kq);
		g.minne.vid(tb, g1, kq);
		const ArtPar &ar = artpar(g.art);
		const V3 ax = rot(kq, { 0, .02f, -1 }) * (ar.halva * ar.skala);
		float u;
		const float mitt = strackor(p0[0] - g0, p1[0] - g1, ax * -.8f, ax, u);
		if (mitt < q.nara) {
			q.nara = mitt;
			q.nara_id = g.id;
			const V3 fel = bland(p0[0] - g0, p1[0] - g1, u), fr = norm(g.v);
			const float fram = dot(fel, fr);
			q.nara_d = { fram, fel.y - fr.y * fram, langd(bland(p0[0], p1[0], u) - q.o) };
		}
		if (mitt > 2.4f) {
			continue;
		}
		int n = 0;
		const float rad = ar.radie * .66f * traffyta;
		for (int i = 0; i < HAGEL; i++) {
			if (q.lever[i] && strackor(p0[i] - g0, p1[i] - g1, ax * -.8f, ax, u) < rad) {
				q.lever[i] = 0;
				n++;
			}
		}
		if (n) {
			g.hagel += n;
			if (g.hagel >= hagelkrav) {
				q.traffar++;
				falla(g, q.d, klamp(.55f + g.hagel * .05f, .6f, 1.4f), g.hagel, langd(g.p - q.o), q.skott);
			} else {
				fjadrar(g.p, g.v * .4f, g.art, 2, .4f);
				Varldshandelse h;
				h.typ = W_NARA;
				h.id = g.id;
				h.p = g.p;
				h.skott = q.skott;
				lagg(h);
			}
		}
	}
	int plaskat = 0;
	for (int i = 0; i < HAGEL; i++) { // hagel som slår i vattnet
		if (q.lever[i] && p1[i].y < VATTEN_Y && p0[i].y >= VATTEN_Y) {
			q.lever[i] = 0;
			const float u = (p0[i].y - VATTEN_Y) / (p0[i].y - p1[i].y);
			const V3 k = bland(p0[i], p1[i], u);
			if (markhojd(k.x, k.z) < VATTEN_Y && plaskat < 5 && (i % 4) == 0) {
				plask(k, .13f);
				plaskat++;
			}
		}
	}
	if (q.s > 78.f) {
		q.pa = false;
		if (!q.traffar) {
			Varldshandelse h;
			h.typ = W_BOM;
			h.skott = q.skott;
			h.id = q.nara_id;
			h.a = q.nara_d.x;
			h.b = q.nara_d.y;
			h.c = q.nara_id && q.nara < 1e8f ? q.nara / std::max(1.f, q.nara_d.z) : -1.f;
			h.p = q.o + q.d * std::max(5.f, q.nara_d.z);
			lagg(h);
		}
	}
}

// ---------------------------------------------------------------- partiklar

static const float FJADERFARG[ART_ANTAL][2][3] = {
	{ { .62f, .60f, .57f }, { .33f, .22f, .15f } },
	{ { .60f, .47f, .33f }, { .38f, .28f, .19f } },
	{ { .56f, .54f, .52f }, { .42f, .24f, .13f } },
	{ { .92f, .92f, .90f }, { .10f, .11f, .12f } },
	{ { 1.0f, .80f, .30f }, { .95f, .62f, .15f } },
};

void Varld::fjadrar(V3 p, V3 v, int art, int antal, float kraft) {
	for (int i = 0; i < antal && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		const bool dun = s.f() < .42f;
		q.typ = dun ? P_DUN : P_FJADER;
		q.p = p + V3{ s.pm(), s.pm(), s.pm() } * .09f;
		q.v = v + V3{ s.pm(), s.pm() * .8f + .3f, s.pm() } * ((dun ? 1.7f : 2.6f) * kraft);
		q.storlek = dun ? .045f + .05f * s.f() : .055f + .055f * s.f();
		q.vrid = s.f() * 6.28f;
		q.vfart = s.pm() * 6.f;
		q.liv = 2.2f + 2.6f * s.f();
		q.drag = dun ? 4.8f : 3.4f;
		q.tyngd = dun ? .13f : .20f;
		const float *c = FJADERFARG[art][s.f() < .55f ? 0 : 1];
		const float l = .85f + .3f * s.f();
		q.r = c[0] * l;
		q.g = c[1] * l;
		q.b = c[2] * l;
		q.ruta = dun ? 2.f : (s.f() < .5f ? 0.f : 1.f);
		part.push_back(q);
	}
}

void Varld::ringa(V3 p, float kraft) {
	ring[ringnr].p = p;
	ring[ringnr].t = 0;
	ring[ringnr].kraft = kraft;
	ringnr = (ringnr + 1) % 12;
}

void Varld::plask(V3 p, float k) {
	p.y = VATTEN_Y;
	if (k > .3f) {
		ringa(p, k);
	}
	const int krona = k > .3f ? 3 : 1;
	for (int i = 0; i < krona && (int)part.size() < MAX_PART; i++) { // pelare av vatten
		Partikel q;
		q.typ = P_STANK;
		q.p = p + V3{ s.pm() * .10f * k, .10f * k, s.pm() * .10f * k };
		q.v = { s.pm() * .3f, (1.9f + 1.2f * s.f()) * std::sqrt(k), s.pm() * .3f };
		q.storlek = (.30f + .18f * i) * k + .05f;
		q.vaxer = 1.1f * k;
		q.liv = .50f + .32f * k * s.f() + .1f * i;
		q.drag = 1.2f;
		q.tyngd = .75f;
		q.alfa = .85f;
		q.ruta = s.f() < .5f ? 6.f : 7.f;
		q.r = q.g = q.b = .95f;
		part.push_back(q);
	}
	const int n = (int)(26 * k);
	for (int i = 0; i < n && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		q.typ = P_DROPPE;
		const float v = s.f() * 6.28f, r = (.35f + 1.5f * s.f()) * std::sqrt(k);
		q.p = p + V3{ std::cos(v), .3f, std::sin(v) } * (.07f * k);
		q.v = { std::cos(v) * r, (1.6f + 2.9f * s.f()) * std::sqrt(k), std::sin(v) * r };
		q.storlek = (.014f + .026f * s.f() * s.f()) * (.7f + .5f * k);
		q.liv = 1.4f;
		q.drag = .35f;
		q.ruta = 5.f;
		q.r = q.g = q.b = 1.f;
		q.alfa = .9f;
		part.push_back(q);
	}
}

void Varld::damm(V3 p, int antal) {
	for (int i = 0; i < antal && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		const bool stra = i & 1;
		q.typ = stra ? P_STRA : P_DAMM;
		q.p = p + V3{ s.pm(), .4f, s.pm() } * .08f;
		q.v = { s.pm() * 1.1f, 1.1f + 1.9f * s.f(), s.pm() * 1.1f };
		q.storlek = stra ? .05f + .05f * s.f() : .10f + .10f * s.f();
		q.vaxer = stra ? 0.f : .35f;
		q.vrid = s.f() * 6.28f;
		q.vfart = s.pm() * 9.f;
		q.liv = stra ? 1.4f : .8f;
		q.drag = stra ? 1.6f : 3.f;
		q.tyngd = stra ? .8f : .1f;
		q.alfa = stra ? 1.f : .35f;
		q.ruta = stra ? 11.f : 12.f;
		q.r = .55f, q.g = .47f, q.b = .28f;
		part.push_back(q);
	}
}

void Varld::skarvor(V3 p, V3 v) {
	for (int i = 0; i < 20 && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		q.typ = P_SKARVA;
		q.p = p + V3{ s.pm(), s.pm() * .3f, s.pm() } * .05f;
		q.v = v + V3{ s.pm(), s.pm() + .2f, s.pm() } * 4.2f;
		q.storlek = .016f + .030f * s.f();
		q.axel = norm({ s.pm(), s.pm(), s.pm() });
		q.vfart = 8.f + 22.f * s.f();
		q.liv = 2.6f;
		q.drag = .7f;
		q.r = 1.f, q.g = .42f, q.b = .10f;
		part.push_back(q);
	}
	for (int i = 0; i < 5 && (int)part.size() < MAX_PART; i++) { // dammpuff
		Partikel q;
		q.typ = P_DAMM;
		q.p = p;
		q.v = v * .35f + V3{ s.pm(), s.pm(), s.pm() } * .8f;
		q.storlek = .16f + .12f * s.f();
		q.vaxer = .75f;
		q.vrid = s.f() * 6.28f;
		q.vfart = s.pm();
		q.liv = .9f + .5f * s.f();
		q.drag = 3.f;
		q.tyngd = .02f;
		q.alfa = .62f;
		q.ruta = 3.f + (i & 1);
		q.r = 1.f, q.g = .62f, q.b = .34f;
		part.push_back(q);
	}
}

void Varld::mynning(const Skott &k) {
	const bool stor = k.typ != V_PISTOL;
	const V3 hoger = k.po.ut_rikt({ 1, 0, 0 }), upp = k.po.ut_rikt({ 0, 1, 0 });
	{ // själva flamman: en kort eldtunga från sidan och en stjärna framifrån
		Partikel q;
		q.typ = P_FLAMMA;
		q.p = k.mynning + k.rikt * (stor ? .11f : .065f);
		q.v = k.rikt * 1.5f;
		q.storlek = stor ? .30f : .17f;
		q.vrid = s.f() * 6.28f;
		q.liv = .045f;
		q.tyngd = 0;
		q.ruta = 9.f;
		q.r = 1.f, q.g = .80f, q.b = .48f;
		part.push_back(q);
		q.storlek *= 1.9f;
		q.ruta = 10.f;
		q.alfa = .55f;
		q.liv = .060f;
		part.push_back(q);
	}
	const int gn = stor ? 9 : 5;
	for (int i = 0; i < gn && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		q.typ = P_GNISTA;
		q.p = k.mynning;
		q.v = k.rikt * (9.f + 13.f * s.f()) + hoger * (s.pm() * 3.f) + upp * (s.pm() * 3.f);
		q.storlek = .010f + .012f * s.f();
		q.liv = .07f + .10f * s.f();
		q.drag = 6.f;
		q.ruta = 10.f;
		q.r = 1.f, q.g = .7f, q.b = .32f;
		part.push_back(q);
	}
	const int rn = stor ? 10 : 6;
	for (int i = 0; i < rn && (int)part.size() < MAX_PART; i++) {
		Partikel q;
		q.typ = P_ROK;
		q.p = k.mynning + k.rikt * (.05f * i * (stor ? 1.3f : .8f));
		q.v = k.rikt * ((stor ? 5.5f : 3.4f) * (1.f - .07f * i)) + hoger * (s.pm() * .35f) + upp * (s.pm() * .25f + .12f);
		q.storlek = (stor ? .075f : .045f) + .03f * s.f();
		q.vaxer = stor ? .46f : .30f;
		q.vrid = s.f() * 6.28f;
		q.vfart = s.pm() * .8f;
		q.liv = 1.1f + 1.3f * s.f();
		q.drag = 5.0f;
		q.tyngd = -.012f;
		q.alfa = stor ? .30f : .24f;
		q.ruta = 3.f + (i & 1);
		q.r = q.g = .88f, q.b = .90f;
		part.push_back(q);
	}
	if (!stor) { // kulspåret: en tunn strimma som slocknar direkt
		Partikel q;
		q.typ = P_SPAR;
		q.p = k.mynning;
		q.axel = k.fran + k.rikt * 60.f;
		q.liv = .075f;
		q.tyngd = 0;
		q.storlek = .012f;
		q.r = 1.f, q.g = .93f, q.b = .74f;
		q.alfa = .55f;
		part.push_back(q);
	}
}

void Varld::hylsa(V3 p, V3 v, bool stor) {
	Partikel q;
	q.typ = P_HYLSA;
	q.p = p;
	q.v = v + V3{ s.pm(), s.f(), s.pm() } * .25f;
	q.storlek = stor ? 1.f : .62f;
	q.axel = norm({ s.pm(), s.pm() * .3f, s.pm() });
	q.vrid = s.f() * 6.28f;
	q.vfart = 9.f + 8.f * s.f();
	q.liv = 9.f;
	q.drag = .15f;
	part.push_back(q);
}

int Varld::ringar(float *ut, int max) const {
	int n = 0;
	for (const Ring &r : ring) {
		if (r.t >= 0 && r.t < 5.5f && n < max) {
			ut[n * 4] = r.p.x;
			ut[n * 4 + 1] = r.p.z;
			ut[n * 4 + 2] = r.t;
			ut[n * 4 + 3] = r.kraft;
			n++;
		}
	}
	return n;
}

int Varld::spar(float *ut, int max) const {
	int n = 0;
	for (const Partikel &q : part) {
		if (q.typ == P_SPAR && n < max) {
			const float a = q.alfa * (1.f - q.t / q.liv);
			for (float v : { q.p.x, q.p.y, q.p.z, a, q.axel.x, q.axel.y, q.axel.z, q.storlek }) {
				*ut++ = v;
			}
			n++;
		}
	}
	return n;
}

int Varld::bild(float *ut, int max, V3 oga, int sort) const {
	const bool fasta = sort == 1;
	constexpr float KANT = 15.f; // bortom främre vasskanten
	struct O {
		float d;
		int i;
	};
	static thread_local std::vector<O> ord;
	ord.clear();
	for (int i = 0; i < (int)part.size(); i++) {
		const uint8_t t = part[i].typ;
		if ((t == P_SKARVA || t == P_HYLSA) == fasta && t != P_SPAR) {
			const V3 e = part[i].p - oga;
			const float a = dot(e, e);
			if (fasta || (a > KANT * KANT) == (sort == 2)) {
				ord.push_back({ a, i });
			}
		}
	}
	std::sort(ord.begin(), ord.end(), [](const O &a, const O &b) { return a.d > b.d; });
	int n = 0;
	for (const O &o : ord) {
		if (n >= max) {
			break;
		}
		const Partikel &q = part[o.i];
		float *w = ut + n++ * 20;
		if (fasta) {
			const Kv k = axelvinkel(q.axel, q.vrid);
			const float st = q.storlek * std::min(1.f, (q.liv - q.t) * 3.f);
			const V3 x = rot(k, { st, 0, 0 }), y = rot(k, { 0, st, 0 }), z = rot(k, { 0, 0, st });
			const float m[12] = { x.x, y.x, z.x, q.p.x, x.y, y.y, z.y, q.p.y, x.z, y.z, z.z, q.p.z };
			std::memcpy(w, m, sizeof m);
			w[12] = q.r, w[13] = q.g, w[14] = q.b, w[15] = 1;
			w[16] = q.typ == P_HYLSA ? 1.f : 0.f, w[17] = w[18] = w[19] = 0;
			continue;
		}
		const float u = q.t / q.liv;
		float a = q.alfa;
		switch (q.typ) {
			case P_ROK: a *= (1.f - u) * (1.f - u) * mjuk(0.f, .06f, u); break;
			case P_FJADER:
			case P_DUN: a *= 1.f - mjuk(.78f, 1.f, u); break;
			case P_FLAMMA: a *= 1.f - u * u; break;
			case P_STANK: a *= mjuk(0.f, .12f, u) * (1.f - mjuk(.35f, 1.f, u)); break;
			default: a *= 1.f - mjuk(.55f, 1.f, u);
		}
		const float m[12] = { 1, 0, 0, q.p.x, 0, 1, 0, q.p.y, 0, 0, 1, q.p.z };
		std::memcpy(w, m, sizeof m);
		w[12] = q.r, w[13] = q.g, w[14] = q.b, w[15] = a;
		w[16] = q.storlek + q.vaxer * q.t * (q.typ == P_ROK ? 1.f / (1.f + q.t * .8f) : 1.f);
		w[17] = q.vrid;
		w[18] = q.ruta;
		w[19] = q.typ == P_FLAMMA || q.typ == P_GNISTA ? 1.f : 0.f; // lyser av sig självt
	}
	return n;
}

// ---------------------------------------------------------------- tidens gång

bool Varld::ta(Varldshandelse &h) {
	if (ko.empty()) {
		return false;
	}
	h = ko.front();
	ko.erase(ko.begin());
	return true;
}

void Varld::flytta(int64_t ns) {
	for (Fagel &g : f) {
		for (int64_t &x : g.minne.t) {
			x += ns;
		}
	}
	for (Duva &g : d) {
		for (int64_t &x : g.minne.t) {
			x += ns;
		}
	}
	for (Tavla &g : tavlor) {
		for (int64_t &x : g.minne.t) {
			x += ns;
		}
	}
	for (Svarm &q : svarmar) { // den som redan är på väg fortsätter där den är
		if (q.till > q.t0) {
			q.till += ns;
			q.t0 += ns;
		}
	}
}

void Varld::steg(float dt, int64_t tid) {
	// Klockan kan stå stilla eller rättas bakåt, till exempel när headsetet vaknar. Då flyttas minnet med. Annars skulle
	// världen ligga före bilden för alltid, och varje skott jämföras med var anden var för länge sedan.
	if (klocka && tid <= klocka) {
		flytta(tid - (int64_t)(dt * 1e9f) - klocka);
	}
	klocka = tid;
	dt = klamp(dt, 0.f, .05f);
	for (Fagel &g : f) {
		if (!g.pa) {
			continue;
		}
		g.t += dt;
		g.tl += dt;
		switch (g.lage) {
			case F_GOMD:
				if (g.t >= 0) {
					g.lage = F_LYFTER;
					g.t = g.tl = 0;
					Varldshandelse h;
					h.typ = W_LYFTER;
					h.id = g.id;
					h.art = g.art;
					h.p = g.p;
					lagg(h);
					const bool vatt = markhojd(g.p.x, g.p.z) < VATTEN_Y;
					if (vatt) {
						plask(g.p, .55f);
					}
					damm(g.p + V3{ 0, .7f, 0 }, 8);
				}
				break;
			case F_LYFTER:
			case F_FLYGER:
				flyg(g, dt);
				if (g.t > g.tid && g.runda < 2) {
					g.runda = 0;
					fly(g.id);
				}
				break;
			case F_FLYR:
				flyg(g, dt);
				if (langd(g.p) > 105.f || g.tl > 9.f) {
					Varldshandelse h;
					h.typ = W_IVAG;
					h.id = g.id;
					h.art = g.art;
					h.p = g.p;
					lagg(h);
					g.pa = false;
				}
				break;
			case F_TRAFFAD: fall(g, dt); break;
			case F_NERE: {
				const bool vatt = markhojd(g.p.x, g.p.z) < VATTEN_Y && !(rum && g.p.z > vagg_z);
				if (vatt) {
					g.p.y = VATTEN_Y + .015f + .012f * std::sin(g.tl * 2.1f + g.id);
					g.p.x += vind.x * .03f * dt;
				}
			} break;
			default: break;
		}
		animera(g, dt);
		g.minne.lagg(tid, g.p, g.q);
	}
	for (Duva &q : d) {
		if (!q.pa) {
			continue;
		}
		q.t += dt;
		const float fart = langd(q.v);
		// Den flata skivan bärs av luften: lite lyft tvärs farten, lite motstånd.
		const V3 lyft = norm(V3{ 0, 1, 0 } - norm(q.v) * norm(q.v).y) * std::min(7.2f, .0165f * fart * fart);
		q.v += (V3{ 0, -9.81f, 0 } + lyft - q.v * (.0105f * fart) + vind * .06f) * dt;
		q.p += q.v * dt;
		q.snurr += dt * 38.f;
		const V3 upp = norm(V3{ 0, 1, 0 } - norm(q.v) * (norm(q.v).y * .6f));
		q.q = mul(fran_till({ 0, 1, 0 }, upp), axelvinkel({ 0, 1, 0 }, q.snurr));
		q.minne.lagg(tid, q.p, q.q);
		const float mark = std::max(VATTEN_Y, markhojd(q.p.x, q.p.z));
		if (q.p.y < mark || langd(q.p) > 140.f) {
			q.pa = false;
			const int u = underlag(q.p.x, q.p.z);
			if (u == U_VATTEN) {
				plask(q.p, .4f);
			} else {
				skarvor({ q.p.x, mark + .04f, q.p.z }, q.v * .12f);
			}
			Varldshandelse h;
			h.typ = W_DUVA_MISS;
			h.id = q.id;
			h.a = (float)u;
			h.p = q.p;
			lagg(h);
		}
	}
	for (Svarm &q : svarmar) {
		if (q.pa) {
			folj(q, tid, dt);
		}
	}
	for (size_t i = 0; i < part.size();) {
		Partikel &q = part[i];
		q.t += dt;
		if (q.t >= q.liv) {
			part[i] = part.back();
			part.pop_back();
			continue;
		}
		const V3 luft = q.typ == P_ROK || q.typ == P_FJADER || q.typ == P_DUN || q.typ == P_DAMM ? vind : V3{};
		q.v += (V3{ 0, -9.81f * q.tyngd, 0 } + (luft - q.v) * q.drag) * dt;
		if (q.typ == P_FJADER) { // fjädrar singlar
			q.v.x += std::sin(q.t * 5.f + q.liv * 9.f) * 1.4f * dt;
			q.v.z += std::cos(q.t * 4.3f + q.liv * 7.f) * 1.4f * dt;
		}
		q.p += q.v * dt;
		q.vrid += q.vfart * dt;
		if (q.typ == P_HYLSA || q.typ == P_SKARVA) {
			const int u = rum && q.p.z > vagg_z ? U_BRYGGA : underlag(q.p.x, q.p.z);
			const float mark = (u == U_BRYGGA ? (rum ? GOLV_RUM : 0.f) : std::max(VATTEN_Y, markhojd(q.p.x, q.p.z))) + .009f;
			if (q.p.y < mark && q.v.y < 0) {
				q.p.y = mark;
				if (q.typ == P_HYLSA && q.v.y < -.5f) {
					hylsor_studs++;
					studs_p = q.p;
				}
				q.v = { q.v.x * .55f, -q.v.y * .38f, q.v.z * .55f };
				q.vfart *= .5f;
				if (std::fabs(q.v.y) < .25f) {
					q.v = {};
					q.vfart = 0;
				}
			}
		} else if (q.typ == P_DROPPE && q.p.y < VATTEN_Y && q.v.y < 0) {
			q.t = q.liv;
		} else if ((q.typ == P_FJADER || q.typ == P_DUN) && q.p.y < VATTEN_Y + .01f) { // flyter på vattnet
			q.p.y = VATTEN_Y + .01f;
			q.v = q.v * .8f;
			q.vfart = 0;
		}
		i++;
	}
	for (Ring &r : ring) {
		if (r.t >= 0) {
			r.t += dt;
			if (r.t > 6.f) {
				r.t = -1;
			}
		}
	}
}

} // namespace jakt
