// Vingslag – hunden Skvätt: skelett, gångarter och miner. Allt räknas fram, inget är inspelat.
//
// Egna koordinater: origo på marken mitt under kroppen, nosen åt -z.
#pragma once
#include "mark.h"

namespace jakt {

enum HBen : int32_t {
	HB_BACKEN, HB_RYGG, HB_BROST, HB_HALS, HB_HUVUD, HB_KAKE, HB_ORA_V, HB_ORA_V2, HB_ORA_H, HB_ORA_H2, HB_SVANS1, HB_SVANS2, HB_SVANS3, HB_BRYN_V, HB_BRYN_H,
	HB_FV1, HB_FV2, HB_FV3, HB_FH1, HB_FH2, HB_FH3, HB_BV1, HB_BV2, HB_BV3, HB_BH1, HB_BH2, HB_BH3, HB_TUNGA, HB_OGA_V, HB_OGA_H, HB_LOCK_V, HB_LOCK_H, HUNDBEN
};
enum HGor : int32_t {
	HG_STA, // står, andas, tittar
	HG_SITT,
	HG_NOSA, // nosen i gräset
	HG_STAND, // stelnar till: här är de
	HG_HOPP, // kastar sig in i vassen
	HG_UNDRAR, // sitter med huvudet på sned
	HG_SPANAR, // står och ser efter fåglarna
	HG_BAR, // stolt med fågel i munnen
	HG_SKAKA, // skakar av sig vattnet
	HG_KLAPPAS, // blundar och njuter
	HG_SKALL,
	HG_LIGG,
	HG_BUGA, // lekbugning
	HG_VINKA, // en tass i luften
	HG_ANTAL
};
constexpr int HUND_UT = 35;

struct Lek { // hela kroppens hållning som några få tal, som alltid glider mjukt mellan varandra
	float back_h, back_v, brost_h, brost_v; // höjd och lutning, avvikelse från stående
	float hals, huvud, luta; // nick och huvudet på sned
	float ora, svans, vift; // öronens lyft, svansens höjd, viftets storlek
	float gap, tunga, bryn, blund; // mun, tunga, ögonbryn, blundar
	float tass_v, tass_h; // framtass lyft
	float platt; // baktassarna platt mot marken (sitter)
	float fram_ut; // framtassarna framåt (ligger, bugar)
};

class Hund {
public:
	// Spelets önskemål
	V3 mal; // dit den ska
	float mal_fart = 0; // m/s
	V3 blick{ 0, 1.4f, 0 }; // vad den tittar på
	float mal_glad = .5f, mal_gap = 0;
	bool rum = false;
	float vagg_z = -2.4f;

	float ben[HUNDBEN * 12];
	Hund();
	void satt(V3 p, float riktning);
	void satt_gor(int g) {
		if (g != gor) {
			gor = g;
			t_gor = 0;
		}
	}
	void steg(float dt);
	void ut(float *w) const; // läge (12), munnen (12), fart, steg, fram, gör, tid, höjd …

	V3 p;
	float rikt = 0; // vridning kring y, 0 = mot -z
	float fart = 0;

private:
	int gor = HG_STA;
	float t = 0, t_gor = 0, fas = 0, glad = .5f, gap = 0;
	Lek l{};
	float gang = 0, trav = 0, galopp = 0;
	float hy = 0, hn = 0, oy = 0, on = 0; // halsens och ögonens vridning mot blicken
	float ora_v[2] = {}, ora_f[2] = {}, ora_dv[2] = {}, ora_df[2] = {}; // öronen gungar
	V3 huvud_p, huvud_v;
	float blink = 2, blinkar = 0, tunga_ut = 0;
	float sving = 0, y = 0, vy = 0; // höjd, hopp
	float nig = 0;
	int stegnr = 0;
	bool tassar[4] = {};
	Pose mun;
	Slump s;
	Lek onskad() const;
	float mark(float x, float z) const;
};

} // namespace jakt
