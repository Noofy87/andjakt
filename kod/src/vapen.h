// Vingslag – vapnen: avtryckaren, siktlinjen, rekylen och omladdningen. Vet inget om Godot eller OpenXR.
//
// Vapnets egna koordinater: origo i handen som håller avtryckaren, -z framåt längs siktlinjen, +y uppåt. Bakre skåran och
// främre kornet ligger båda på siktlinjen, så det man ser över kornet är exakt det skottet går mot.
#pragma once
#include "bas.h"

namespace jakt {

enum VTyp : int32_t { V_PISTOL, V_HAGEL, V_BOCK, V_SIDA, V_AUTO, V_ANTAL }; // trippelpistol, drilling, bockbössa, sida vid sida, halvautomat
constexpr int PIPOR = 3; // så många patroner rymmer ett vapen som mest

struct VapenMatt { // meter, i vapnets koordinater
	float sikt_y; // siktlinjens höjd över handen
	float skara_z, korn_z; // bakre skåran och främre kornet
	float mynning_z, bak_z; // pipornas ändar
	V3 gang; // gångjärnet där vapnet bryts
	V3 pipa[PIPOR]; // pipornas mitt (x, y), i den ordning de skjuts
	V3 framgrepp; // var främre handen håller
	float brytvinkel; // hur långt vapnet öppnas, rad
	float rek_upp, rek_bak, rek_tid; // rekylen: rad, meter, sekunder till toppen
	int antal; // patroner i vapnet
	bool tva; // hålls med två händer
	bool automat; // slutstycket går av sig självt, och magasinet laddas underifrån
	float spridning[PIPOR]; // hagelsvärmens spridning från varje pipa, rad (0 = kula)
	V3 hal(int plats) const { return automat ? V3{ 0, -.0060f, -.1400f } : V3{ 0, pipa[plats].y, bak_z }; } // där patronerna stoppas in
};
const VapenMatt &vapenmatt(int typ);

struct VapenPar { // spelarens inställningar
	int32_t typ = V_PISTOL;
	int32_t hand = 1; // handen med avtryckaren: 0 vänster, 1 höger
	float vinkel = 0, sida = 0; // vapnets vinkel mot handkontrollens pekriktning, rad
	V3 flytt; // hur handen sitter mot greppet
	int32_t tvahand = 1; // främre handen får styra geväret
	int32_t omladdning = 0; // 0 vick (patronerna kommer själva), 1 för hand, 2 sköter sig själv
	int32_t fritt = 0; // menyn: skotten tar aldrig slut
	int32_t sakrad = 0; // inget skott alls (hunden framme, paus)
	float bryt = .55f; // avtryckarens brytpunkt
	float rekyl = 1.f;
	Pose rum; // från headsetets golvrum till spelets värld
};

struct HandIn { // en handkontroll vid en viss tidpunkt, i headsetets golvrum
	V3 p; // greppets mitt
	Kv q; // pekriktningen
	V3 v, w; // fart och vridfart
	bool ok = false;
	float kram = 0; // greppknappen
};

struct Skott {
	int64_t t = 0; // när avtryckaren gick av (vår klocka)
	int64_t upptackt = 0; // när vi såg det
	int32_t typ = 0, pipa = 0, nr = 0;
	Pose po; // vapnets läge just då, i spelets värld
	V3 fran, rikt; // siktlinjen: från kornet, i världen
	V3 mynning;
	int32_t forutsagt = 0;
};

enum VHandelse : uint8_t { VH_KLICK, VH_OPPEN, VH_HYLSA, VH_PATRON, VH_STANGD, VH_VAGG, VH_FRAMGREPP, VH_TOG, VH_TAPPADE };
struct VapenHandelse {
	uint8_t typ = 0, pipa = 0;
	int64_t t = 0;
	V3 p, v; // var och åt vilket håll
};

struct VapenLage { // det som syns
	float oppen = 0; // 0 stängt, 1 helt brutet
	int32_t patron[PIPOR] = { 1, 1, 1 }; // 0 tom, 1 laddad, 2 avfyrad hylsa
	int32_t kvar = PIPOR;
	int32_t framgrepp = 0, i_hand = 0; // främre handen håller geväret, antal patroner i den
	float avtryck = 0; // hur långt in avtryckaren är
	float isatt[PIPOR] = { 1, 1, 1 }; // hur långt in patronen är skjuten
	V3 fria; // den fria handen, i världen
	Kv fria_q;
	int32_t fri_ok = 0;
};

// Avtryckaren läses av en gång per bild. Mellan avläsningarna räknas det ut exakt när brytpunkten passerades.
class Avtryck {
public:
	float bryt = .55f, vagg = .33f, slapp = .30f;
	// Ny avläsning. true = skott, och tid = när brytpunkten passerades.
	bool prov(int64_t t, float v, int64_t &tid);
	// Mellan avläsningarna: är fingret på väg genom brytpunkten just nu?
	bool vanta(int64_t nu, int64_t &tid);
	bool ta_vagg() {
		bool b = kande_vagg;
		kande_vagg = false;
		return b;
	}
	void nolla() { spand = false; } // kräver att avtryckaren släpps först
	float varde() const { return v1; }

private:
	int64_t t1 = 0;
	float v1 = 0, fart = 0, fart0 = 0;
	bool spand = false, kande_vagg = false, var_vagg = false;
};

class Vapen {
public:
	Vapen();
	// Spelets tråd
	void satt(const VapenPar &p) { par.satt(p); }
	VapenPar installning() const { return par.hamta(); }
	void fyll(int patroner); // ladda direkt (ny runda)
	// Hur många patroner som får laddas till: -1 = hur många som helst. Under ett släpp finns tre skott, så den som har två pipor har
	// en patron i fickan.
	void satt_forrad(int n) { forrad.store(n); }
	int forradet() const { return forrad.load(); }
	void knapp_ladda() { ladda_nu.store(true); }
	VapenLage lage() const { return ut.hamta(); }
	bool ta_skott(Skott &s) { return ko_skott.ta(s); }
	bool ta_handelse(VapenHandelse &h) { return ko_h.ta(h); }
	void satt_vaska(V3 p, float r) { // var patronerna finns, i världen
		vaska.satt({ p, r });
	}

	// Vapnets läge vid en tidpunkt. Rekylen är med, så att det man ser och det man träffar alltid är samma sak.
	Pose pose(const HandIn in[2], int64_t t, const VapenPar &p, bool rekyl = true) const;
	static Pose enhand(const HandIn &in, const VapenPar &p); // som handen med avtryckaren ensam håller det, i headsetets golvrum
	void rekyl_vid(int64_t t, float &upp, float &bak, float &sida) const;

	// Vapentråden, 500 gånger i sekunden. Ger true när ett skott gick.
	bool steg(const HandIn in[2], int64_t t, float dt);
	bool avfyra(const HandIn in[2], int64_t t, int64_t nu, bool forutsagt, Skott &s);
	Avtryck avt;

	void handelse(uint8_t typ, int pipa, int64_t t, V3 p = {}, V3 v = {}) {
		VapenHandelse h;
		h.typ = typ;
		h.pipa = (uint8_t)pipa;
		h.t = t;
		h.p = p;
		h.v = v;
		ko_h.lagg(h);
	}

private:
	struct Vaska {
		V3 p;
		float r;
	};
	Delad<VapenPar> par;
	Delad<VapenLage> ut;
	Delad<Vaska> vaska;
	Ko<Skott, 32> ko_skott;
	Ko<VapenHandelse, 128> ko_h;
	std::atomic<bool> ladda_nu{ false };
	std::atomic<int> fyll_nu{ -1 };
	std::atomic<int> forrad{ -1 };
	std::atomic<int64_t> rek_t[4];
	std::atomic<float> rek_s[4];
	std::atomic<int> rek_typ{ 0 };
	int rek_n = 0, skottnr = 0;

	VapenLage l;
	float mal_oppen = 0, v_oppen = 0;
	int64_t t_oppen = 0, t_stangd = 0, t_patron = 0, t_overens = 0;
	bool auto_ladda = false;
	float vick = 0; // hur långt vicket har kommit, rad
	bool kram_forut = false;
	std::atomic<float> fram_vikt{ 0 }; // 0 = en hand, 1 = två händer styr
	void oppna(int64_t t, const Pose &po);
	void stang(int64_t t);
	void satt_i(int i, int64_t t, const Pose &po);
};

} // namespace jakt
