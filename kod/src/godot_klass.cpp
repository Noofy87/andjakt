#include "godot_klass.h"
#include "klipp.h"
#include "tex.h"
#include "xr.h"
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace jakt {

static V3 v3(const Vector3 &v) { return { (float)v.x, (float)v.y, (float)v.z }; }
static Pose pose(const Transform3D &t) {
	Quaternion q = t.basis.get_rotation_quaternion();
	return { v3(t.origin), kvnorm({ (float)q.x, (float)q.y, (float)q.z, (float)q.w }) };
}

Jaktkarna::Jaktkarna() : k(std::make_unique<Karna>()) {
	k->varld.s.s = (uint32_t)(nu_ns() >> 10) | 1u;
	if (JaktXR *x = JaktXR::jag()) {
		x->koppla(k.get());
	}
}
Jaktkarna::~Jaktkarna() {
	if (JaktXR *x = JaktXR::jag()) {
		x->koppla(nullptr);
	}
}

// ---------------------------------------------------------------- ljud

float Jaktkarna::ladda_klipp(int i, const PackedByteArray &data) {
	std::unique_ptr<Klipp> c = las_klipp(data.ptr(), (size_t)data.size());
	if (!c) {
		return -1;
	}
	const float s = (float)c->ramar / HZ;
	k->ljud.satt_klipp(i, std::move(c));
	return s;
}
bool Jaktkarna::satt_oron(const PackedByteArray &data) { return k->ljud.satt_oron((const int16_t *)data.ptr(), (int)data.size() / 2); }
void Jaktkarna::spela(int klipp, const Vector3 &pos, float gain, float takt, int buss, int flaggor, int nyckel, float ton, float nara) {
	Kommando q;
	q.klipp = (int16_t)klipp;
	q.pos = v3(pos);
	q.gain = gain;
	q.takt = takt;
	q.buss = (uint8_t)buss;
	q.flaggor = (uint8_t)flaggor;
	q.nyckel = (uint32_t)nyckel;
	q.ton = ton;
	q.nara = nara;
	k->ljud.fran_spel(q);
}
void Jaktkarna::flytta_ljud(int nyckel, const Vector3 &pos, const Vector3 &fart, float gain, float takt) {
	Kommando q;
	q.typ = K_FLYTTA;
	q.nyckel = (uint32_t)nyckel;
	q.pos = v3(pos);
	q.fart = v3(fart);
	q.gain = gain;
	q.takt = takt;
	k->ljud.fran_spel(q);
}
void Jaktkarna::sluta_ljud(int nyckel, float ton) {
	Kommando q;
	q.typ = K_SLUTA;
	q.nyckel = (uint32_t)nyckel;
	q.ton = ton;
	k->ljud.fran_spel(q);
}
void Jaktkarna::volym(int buss, float v) {
	if (buss >= 0 && buss < B_ANTAL) {
		k->ljud.volym(buss, v);
	}
}
void Jaktkarna::lyssnare(const Transform3D &t) { k->ljud.lyssnare(pose(t)); }
Dictionary Jaktkarna::ljud_status() const {
	const LjudStatus s = k->ut.status();
	Dictionary d;
	d["igang"] = s.igang;
	d["exklusiv"] = s.exklusiv;
	d["mmap"] = s.mmap;
	d["hz"] = s.hz;
	d["burst"] = s.burst;
	d["buffert"] = s.buffert;
	d["avbrott"] = s.avbrott;
	d["omstarter"] = s.omstarter;
	d["ms"] = s.fordrojning_ms;
	d["last"] = s.last;
	d["last_max"] = s.last_max;
	d["roster"] = k->ljud.roster.load();
	Matning m;
	int n = 0;
	const bool har = k->matning(m, n);
	d["skott"] = n;
	d["skott_ms"] = har ? m.ljud_ms : -1.f;
	d["upptackt_ms"] = har ? m.upptackt_ms : -1.f;
	return d;
}
PackedVector2Array Jaktkarna::hamta_ljud(int ramar) {
	PackedVector2Array ut;
	ut.resize(ramar);
	static thread_local std::vector<float> b;
	b.assign((size_t)ramar * 2, 0.f);
	k->ljud.rendera(b.data(), ramar);
	Vector2 *w = ut.ptrw();
	for (int i = 0; i < ramar; i++) {
		w[i] = Vector2(b[i * 2], b[i * 2 + 1]);
	}
	return ut;
}

// ---------------------------------------------------------------- vapen

void Jaktkarna::vapen(int typ, int hand, float vinkel, float sida, const Vector3 &flytt, bool tvahand, int omladdning, bool fritt, bool sakrad, float rekyl) {
	VapenPar p = k->vapen.installning();
	if (p.typ != typ || p.hand != hand) {
		k->vapen.avt.nolla();
	}
	p.typ = typ;
	p.hand = hand;
	p.vinkel = vinkel;
	p.sida = sida;
	p.flytt = v3(flytt);
	p.tvahand = tvahand;
	p.omladdning = omladdning;
	p.fritt = fritt;
	p.sakrad = sakrad;
	p.rekyl = rekyl;
	k->vapen.satt(p);
}
void Jaktkarna::vapenljud(int typ, const PackedInt32Array &klipp, int eko, float niva, float ekoniva) {
	if (typ < 0 || typ >= V_ANTAL) {
		return;
	}
	const int n = std::min(4, (int)klipp.size());
	for (int i = 0; i < n; i++) {
		k->skottljud[typ][i] = (int16_t)klipp[i];
	}
	k->ekoljud[typ] = (int16_t)eko;
	k->skottljud_antal[typ] = n;
	k->skottniva = niva;
	k->ekoniva = ekoniva;
}
void Jaktkarna::vapen_vaska(const Vector3 &p, float r) { k->vapen.satt_vaska(v3(p), r); }
void Jaktkarna::vapen_rum(const Transform3D &t) {
	VapenPar p = k->vapen.installning();
	p.rum = pose(t);
	k->vapen.satt(p);
}

static void skriv_pose(float *w, const Pose &p) {
	const V3 x = rot(p.q, { 1, 0, 0 }), y = rot(p.q, { 0, 1, 0 }), z = rot(p.q, { 0, 0, 1 });
	const float m[12] = { x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z, p.p.x, p.p.y, p.p.z };
	std::memcpy(w, m, sizeof m);
}

// Vapnet där det är när bilden visas. 0: syns, 1-12: läge, 13: öppet, 14-16: patroner, 17-19: hur långt in, 20: kvar,
// 21: främre handen, 22: patroner i handen, 23: avtryckaren, 24: fria handen syns, 25-36: dess läge, 37: patroner i fickan (-1 = hur många som helst).
PackedFloat32Array Jaktkarna::vapen_bild() {
	PackedFloat32Array ut;
	ut.resize(38);
	float *w = ut.ptrw();
	std::memset(w, 0, 38 * sizeof(float));
	w[37] = (float)k->vapen.forradet();
	HandIn in[2];
	int64_t t = nu();
	JaktXR *x = JaktXR::jag();
	if (provar) {
		in[0] = prov[0];
		in[1] = prov[1];
	} else if (x) {
		const int64_t vt = x->visningstid();
		if (!x->hander(vt, in)) {
			return ut;
		}
		t = x->lokal(vt);
	}
	const VapenPar p = k->vapen.installning();
	const VapenLage l = k->vapen.lage();
	const int h = p.hand & 1;
	if (in[h].ok) {
		w[0] = 1;
		skriv_pose(w + 1, k->vapen.pose(in, t, p));
	}
	w[13] = l.oppen;
	for (int i = 0; i < PIPOR; i++) {
		w[14 + i] = (float)l.patron[i];
		w[17 + i] = l.isatt[i];
	}
	w[20] = (float)l.kvar;
	w[21] = (float)l.framgrepp;
	w[22] = (float)l.i_hand;
	w[23] = l.avtryck;
	if (in[1 - h].ok) {
		w[24] = 1;
		skriv_pose(w + 25, { p.rum.ut(in[1 - h].p), kvnorm(mul(p.rum.q, in[1 - h].q)) });
	}
	return ut;
}

// typ, pipa, x y z, vx vy vz
PackedFloat64Array Jaktkarna::vapen_handelser() {
	PackedFloat64Array ut;
	VapenHandelse h;
	const VapenPar p = k->vapen.installning();
	while (k->vapen.ta_handelse(h)) {
		for (double v : { (double)h.typ, (double)h.pipa, (double)h.p.x, (double)h.p.y, (double)h.p.z, (double)h.v.x, (double)h.v.y, (double)h.v.z }) {
			ut.push_back(v);
		}
		switch (h.typ) {
			case VH_KLICK: k->vibrera(p.hand, H_KLICK, 1); break;
			case VH_OPPEN: k->vibrera(p.hand, H_OPPEN, 1); break;
			case VH_HYLSA: k->varld.hylsa(h.p, h.v, p.typ != V_PISTOL); break;
			case VH_PATRON: k->vibrera(p.hand, H_PATRON, 1); break;
			case VH_STANGD: k->vibrera(p.hand, H_STANGD, 1); break;
			case VH_FRAMGREPP:
			case VH_TOG: k->vibrera(1 - p.hand, H_KNACK, 1); break;
			default: break;
		}
	}
	return ut;
}

// Allt som ritas av vapnet måste stämma med det som räknas: samma siffror används av modellen.
PackedFloat32Array Jaktkarna::vapenmatten(int typ) const {
	const VapenMatt &m = vapenmatt(typ);
	PackedFloat32Array ut;
	for (float v : { m.sikt_y, m.skara_z, m.korn_z, m.mynning_z, m.bak_z, m.gang.x, m.gang.y, m.gang.z, m.pipa[0].x, m.pipa[0].y, m.pipa[1].x, m.pipa[1].y,
				 m.pipa[2].x, m.pipa[2].y, m.framgrepp.x, m.framgrepp.y, m.framgrepp.z, m.brytvinkel, (float)m.antal, m.tva ? 1.f : 0.f, m.automat ? 1.f : 0.f }) {
		ut.push_back(v);
	}
	return ut;
}

// nr, typ, pipa, från x y z, riktning x y z, mynning x y z, förutsagt
PackedFloat64Array Jaktkarna::skott() {
	PackedFloat64Array ut;
	Skott s;
	while (k->vapen.ta_skott(s)) {
		k->varld.skott(s);
		for (double v : { (double)s.nr, (double)s.typ, (double)s.pipa, (double)s.fran.x, (double)s.fran.y, (double)s.fran.z, (double)s.rikt.x, (double)s.rikt.y,
					 (double)s.rikt.z, (double)s.mynning.x, (double)s.mynning.y, (double)s.mynning.z, (double)s.forutsagt, (double)s.t, (double)s.upptackt }) {
			ut.push_back(v);
		}
	}
	return ut;
}

void Jaktkarna::prov_hand(int h, const Vector3 &p, const Quaternion &q, const Vector3 &w, float avtryck, float kram, bool ok) {
	h &= 1;
	if (!provar) {
		provar = true;
		prov_tid = std::max(tid, nu_ns());
	}
	prov[h].p = v3(p);
	prov[h].q = kvnorm({ (float)q.x, (float)q.y, (float)q.z, (float)q.w });
	prov[h].w = v3(w);
	prov[h].kram = kram;
	prov[h].ok = ok;
	if (h == (k->vapen.installning().hand & 1)) {
		prov_avt = avtryck;
	}
}
void Jaktkarna::prov_steg(float dt) {
	prov_tid += (int64_t)(dt * 1e9f);
	const int64_t nu = prov_tid;
	int64_t t;
	if (k->vapen.avt.prov(nu, prov_avt, t)) {
		HandIn in[2] = { prov[0], prov[1] }; // händerna där de var när skottet gick, som headsetet svarar
		for (HandIn &h : in) {
			const float w = langd(h.w);
			if (w > 1e-4f) {
				h.q = kvnorm(mul(axelvinkel(h.w * (1.f / w), -w * (nu - t) * 1e-9f), h.q));
			}
		}
		k->avfyra(in, t, nu, false);
	}
	const int n = std::max(1, (int)(dt / .002f));
	for (int i = 0; i < n; i++) {
		k->vapen.steg(prov, nu, dt / n);
	}
}

// ---------------------------------------------------------------- världen

void Jaktkarna::varld_val(float traffyta, int hagelkrav, float sektor, bool rum, float vagg_z) {
	k->varld.traffyta = traffyta;
	k->varld.hagelkrav = hagelkrav;
	k->varld.sektor = sektor;
	k->varld.rum = rum;
	k->varld.vagg_z = vagg_z;
}
int Jaktkarna::and_ny(int art, const Vector3 &fran, float vantar, float tid_, float svarighet) { return k->varld.ny_and(art, v3(fran), vantar, tid_, svarighet); }
void Jaktkarna::tavla(int id, const Transform3D &t, bool rund, float bx, float by, bool pa) { k->varld.satt_tavla(id, pose(t), rund, bx, by, pa, tid); }

void Jaktkarna::steg(float dt) {
	JaktXR *x = JaktXR::jag();
	int64_t t = nu() + (provar ? prov_fram : 0);
	if (!provar && x && x->igang()) {
		const int64_t vt = x->visningstid();
		if (vt > 0) {
			t = x->lokal(vt);
		}
	}
	// Världen går i takt med när bilderna verkligen visas, inte med när de råkar räknas fram.
	const int64_t skillnad = t - tid;
	if (tid && skillnad > 0 && skillnad < 100 * MS && !provar) {
		dt = skillnad * 1e-9f;
	}
	tid = t;
	k->varld.steg(dt, t);
}

// 13 tal per händelse: typ, id, art, skott, a, b, c, p, v
PackedFloat64Array Jaktkarna::handelser() {
	PackedFloat64Array ut;
	Varldshandelse h;
	while (k->varld.ta(h)) {
		for (double v : { (double)h.typ, (double)h.id, (double)h.art, (double)h.skott, (double)h.a, (double)h.b, (double)h.c, (double)h.p.x, (double)h.p.y,
					 (double)h.p.z, (double)h.v.x, (double)h.v.y, (double)h.v.z }) {
			ut.push_back(v);
		}
	}
	return ut;
}

// 18 tal per plats: id (0 = tom), art, läge, tid i läget, läge och vridning (12), skala, fart
PackedFloat32Array Jaktkarna::faglar() {
	PackedFloat32Array ut;
	ut.resize(MAX_FAGLAR * 18);
	float *w = ut.ptrw();
	std::memset(w, 0, MAX_FAGLAR * 18 * sizeof(float));
	for (int i = 0; i < MAX_FAGLAR; i++, w += 18) {
		const Fagel &g = k->varld.f[i];
		if (!g.pa) {
			continue;
		}
		w[0] = (float)g.id;
		w[1] = (float)g.art;
		w[2] = (float)g.lage;
		w[3] = g.tl;
		skriv_pose(w + 4, { g.p, g.q });
		w[16] = artpar(g.art).skala;
		w[17] = langd(g.v);
	}
	return ut;
}
PackedVector4Array Jaktkarna::fagelben(int i) const {
	PackedVector4Array ut;
	ut.resize(FAGELBEN * 3);
	if (i >= 0 && i < MAX_FAGLAR) {
		const float *b = k->varld.f[i].ben;
		Vector4 *w = ut.ptrw();
		for (int j = 0; j < FAGELBEN * 3; j++) {
			w[j] = Vector4(b[j * 4], b[j * 4 + 1], b[j * 4 + 2], b[j * 4 + 3]);
		}
	}
	return ut;
}
PackedVector4Array Jaktkarna::buren() const {
	PackedVector4Array ut;
	ut.resize(FAGELBEN * 3);
	k->varld.buren((float *)ut.ptrw());
	return ut;
}
// 14 tal per plats: id, hel, läge (12)
int64_t Jaktkarna::varld_ns() const { return tid; }
PackedFloat32Array Jaktkarna::duvor() {
	PackedFloat32Array ut;
	ut.resize(MAX_DUVOR * 14);
	float *w = ut.ptrw();
	std::memset(w, 0, MAX_DUVOR * 14 * sizeof(float));
	for (int i = 0; i < MAX_DUVOR; i++, w += 14) {
		const Duva &g = k->varld.d[i];
		if (g.pa) {
			w[0] = (float)g.id;
			w[1] = g.hel;
			skriv_pose(w + 2, { g.p, g.q });
		}
	}
	return ut;
}
PackedFloat32Array Jaktkarna::partiklar(int sort, const Vector3 &oga) {
	const int max = sort == 1 ? 96 : 320;
	PackedFloat32Array ut;
	ut.resize(max * 20);
	float *w = ut.ptrw();
	part_antal = k->varld.bild(w, max, v3(oga), sort);
	std::memset(w + part_antal * 20, 0, (size_t)(max - part_antal) * 20 * sizeof(float));
	return ut;
}
PackedVector4Array Jaktkarna::spar() const {
	float b[8 * 6];
	const int n = k->varld.spar(b, 6);
	PackedVector4Array ut;
	ut.resize(n * 2);
	Vector4 *w = ut.ptrw();
	for (int i = 0; i < n * 2; i++) {
		w[i] = Vector4(b[i * 4], b[i * 4 + 1], b[i * 4 + 2], b[i * 4 + 3]);
	}
	return ut;
}
int Jaktkarna::studsar() {
	const int n = k->varld.hylsor_studs;
	k->varld.hylsor_studs = 0;
	return n;
}
PackedVector4Array Jaktkarna::ringar() {
	PackedVector4Array ut;
	ut.resize(12);
	float b[48] = {};
	k->varld.ringar(b, 12);
	Vector4 *w = ut.ptrw();
	for (int i = 0; i < 12; i++) {
		w[i] = Vector4(b[i * 4], b[i * 4 + 1], b[i * 4 + 2], b[i * 4 + 3]);
	}
	return ut;
}

// ---------------------------------------------------------------- hunden

void Jaktkarna::hund_mal(const Vector3 &mal, float fart, int gor, const Vector3 &blick, float glad, float gap) {
	hund.mal = v3(mal);
	hund.mal_fart = fart;
	hund.satt_gor(gor);
	hund.blick = v3(blick);
	hund.mal_glad = glad;
	hund.mal_gap = gap;
}
void Jaktkarna::hund_satt(const Vector3 &p, float riktning) { hund.satt(v3(p), riktning); }
PackedFloat32Array Jaktkarna::hund_steg(float dt) {
	hund.rum = k->varld.rum;
	hund.vagg_z = k->varld.vagg_z;
	hund.steg(dt);
	PackedFloat32Array ut;
	ut.resize(HUND_UT);
	hund.ut(ut.ptrw());
	return ut;
}
PackedVector4Array Jaktkarna::hund_ben() const {
	PackedVector4Array ut;
	ut.resize(HUNDBEN * 3);
	const float *b = hund.ben;
	Vector4 *w = ut.ptrw();
	for (int j = 0; j < HUNDBEN * 3; j++) {
		w[j] = Vector4(b[j * 4], b[j * 4 + 1], b[j * 4 + 2], b[j * 4 + 3]);
	}
	return ut;
}

// ---------------------------------------------------------------- headsetet

void Jaktkarna::xr_haptik(float niva) {
	if (JaktXR *x = JaktXR::jag()) {
		x->satt_haptik(niva);
	}
}
float Jaktkarna::xr_avtryckare(int h) const {
	JaktXR *x = JaktXR::jag();
	return provar || !x ? (h == (k->vapen.installning().hand & 1) ? prov_avt : 0.f) : x->avtryckare(h);
}
bool Jaktkarna::xr_igang() const {
	JaktXR *x = JaktXR::jag();
	return x && x->igang();
}
Dictionary Jaktkarna::xr_matt() const {
	Dictionary d;
	XrMatt m;
	if (JaktXR *x = JaktXR::jag()) {
		m = x->matt();
	}
	d["hz"] = m.hz;
	d["varst_ms"] = m.varst_ms;
	d["steg_us"] = m.steg_us;
	d["haptik"] = m.haptik;
	d["haptik_hz"] = m.haptik_hz;
	d["vanster"] = m.lage[0];
	d["hoger"] = m.lage[1];
	d["session"] = m.session;
	return d;
}

PackedByteArray Jaktkarna::packa_astc(const PackedByteArray &rgba, int b, int h, int tradar) const {
	PackedByteArray ut;
	if ((int64_t)rgba.size() < (int64_t)b * h * 4 || b < 1 || h < 1) {
		return ut;
	}
	ut.resize(((b + 3) / 4) * ((h + 3) / 4) * 16);
	astc_packa(rgba.ptr(), b, h, ut.ptrw(), std::max(1, std::min(6, tradar)));
	return ut;
}
PackedByteArray Jaktkarna::nat(const PackedByteArray &data) { return data; }

void Jaktkarna::_bind_methods() {
#define M(namn, ...) ClassDB::bind_method(D_METHOD(#namn, ##__VA_ARGS__), &Jaktkarna::namn)
	M(ladda_klipp, "i", "data");
	M(satt_oron, "data");
	M(spela, "klipp", "pos", "gain", "takt", "buss", "flaggor", "nyckel", "ton", "nara");
	M(flytta_ljud, "nyckel", "pos", "fart", "gain", "takt");
	M(sluta_ljud, "nyckel", "ton");
	M(volym, "buss", "v");
	M(allt, "v");
	M(dampning, "v");
	M(lyssnare, "t");
	M(ljud_starta);
	M(ljud_stoppa);
	M(ljud_vaka);
	M(ljud_status);
	M(hamta_ljud, "ramar");
	M(ram_nu);
	M(tid_ns);
	M(satt_klocka, "ram", "ns");
	M(vapen, "typ", "hand", "vinkel", "sida", "flytt", "tvahand", "omladdning", "fritt", "sakrad", "rekyl");
	M(vapenljud, "typ", "klipp", "eko", "niva", "ekoniva");
	M(vapen_fyll, "n");
	M(vapen_forrad, "n");
	M(vapen_knapp);
	M(vapen_vaska, "p", "r");
	M(vapen_rum, "t");
	M(vapen_bild);
	M(vapen_handelser);
	M(vapenmatten, "typ");
	M(skott);
	M(prov_hand, "h", "p", "q", "w", "avtryck", "kram", "ok");
	M(prov_steg, "dt");
	M(prov_framtid, "ms");
	M(varld_val, "traffyta", "hagelkrav", "sektor", "rum", "vagg_z");
	M(and_ny, "art", "fran", "vantar", "tid", "svarighet");
	M(duva_ny, "fran", "fart");
	M(and_fly, "id");
	M(and_hamta, "id");
	M(tavla, "id", "t", "rund", "bx", "by", "pa");
	M(rensa, "tavlor");
	M(steg, "dt");
	M(handelser);
	M(faglar);
	M(fagelben, "plats");
	M(buren);
	M(varld_ns);
	M(duvor);
	M(partiklar, "sort", "oga");
	M(spar);
	M(studsar);
	M(studs);
	M(partiklar_antal);
	M(ringar);
	M(plask, "p", "kraft");
	M(fjadrar, "p", "art", "antal", "kraft");
	M(damm, "p", "antal");
	M(siktar_pa, "o", "d");
	M(hund_mal, "mal", "fart", "gor", "blick", "glad", "gap");
	M(hund_satt, "p", "riktning");
	M(hund_steg, "dt");
	M(hund_ben);
	M(xr_haptik, "niva");
	M(xr_vibrera, "hand", "typ", "kraft");
	M(xr_avtryckare, "hand");
	M(xr_matt);
	M(xr_igang);
	M(packa_astc, "rgba", "b", "h", "tradar");
	ClassDB::bind_static_method("Jaktkarna", D_METHOD("markhojd", "x", "z"), &Jaktkarna::markhojd_);
	ClassDB::bind_static_method("Jaktkarna", D_METHOD("vass", "x", "z"), &Jaktkarna::vass);
	ClassDB::bind_static_method("Jaktkarna", D_METHOD("underlag", "x", "z"), &Jaktkarna::underlag_);
#undef M
}

} // namespace jakt
