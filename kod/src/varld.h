// Vingslag – det som rör sig: änder, lerduvor, hagelsvärmar, måltavlor och partiklar.
#pragma once
#include "mark.h"
#include "vapen.h"

namespace jakt {

enum Art : int32_t { A_GRASAND, A_GRASAND_HONA, A_KRICKA, A_KNIPA, A_GULDAND, ART_ANTAL };
struct ArtPar {
	float skala; // mot gräsandens storlek
	float fart; // m/s i vanlig flykt
	float sving; // största sidokraft, m/s²
	float slag; // vingslag per sekund
	float amp; // vingarnas utslag, rad
	float radie, halva; // träffytan: en kapsel längs kroppen
	float lyft; // hur brant den lyfter
	float ryck; // hur gärna den kastar sig åt sidan
	int poang;
};
const ArtPar &artpar(int art);

enum FLage : int32_t { F_GOMD, F_LYFTER, F_FLYGER, F_FLYR, F_TRAFFAD, F_NERE, F_HAMTAD, F_BUREN };
constexpr int FAGELBEN = 12; // kropp, hals, huvud, stjärt, 3 per vinge, 2 fötter
constexpr int MAX_FAGLAR = 12, MAX_DUVOR = 8, MAX_TAVLOR = 48, MAX_SVARMAR = 6, HAGEL = 160, MAX_PART = 420;

struct Minne { // lägen bakåt i tiden, så att träffen räknas där anden syntes när skottet gick
	static constexpr int N = 32;
	int64_t t[N] = {};
	V3 p[N];
	Kv q[N];
	int i = 0, n = 0;
	void lagg(int64_t tid, V3 pp, Kv qq) {
		i = (i + 1) & (N - 1);
		t[i] = tid;
		p[i] = pp;
		q[i] = qq;
		n = std::min(n + 1, N);
	}
	void vid(int64_t tid, V3 &pp, Kv &qq) const;
	void nolla() { n = 0; }
};

struct Fagel {
	int32_t id = 0, art = 0, lage = F_GOMD;
	bool pa = false;
	float t = 0, tl = 0; // sedan start, sedan läget byttes
	V3 p, v, a;
	Kv q;
	float fas = 0, frekvens = 9, amp = 1, glid = 0; // vingslagen
	float bank = 0, nick = 0;
	float fart = 10; // önskad
	float tid = 8; // sekunder innan den flyr
	float svarighet = 1; // gör fart och svängar större
	V3 mal;
	int runda = 0, rundor = 0; // genomsikt: 1 = på väg mot öppningen, 2 = följer kurvan genom rummet
	float rundsida = 1, vag = 0, vid = 1, infart = 4; // håll, var på kurvan, varvets storlek, fart inne
	int vag0 = 1; // där den kommer in på kurvan
	V3 vagp, vagd; // läge och riktning när den lämnade den fria flykten
	float t_mal = 0, t_ryck = 0;
	V3 ryck;
	V3 w; // virvlar när den faller
	int hagel = 0;
	float vatten = 0; // guppar
	float gapar = 0;
	Slump s;
	Minne minne;
	V3 blick; // vart huvudet tittar, i kroppens koordinater
	float ben[FAGELBEN * 12]; // tre rader per ben
	uint32_t slagnr = 0;
};

struct Duva { // lerduva
	int32_t id = 0;
	bool pa = false, hel = true;
	float t = 0;
	V3 p, v;
	Kv q;
	float snurr = 0;
	int hagel = 0;
	Minne minne;
};

struct Tavla { // något man kan skjuta på: menyn och övningarna
	int32_t id = -1;
	bool pa = false, rund = true;
	Pose po; // z ut ur tavlan
	float bx = .2f, by = .2f; // halva måtten, eller radien
	Minne minne;
};

enum WHandelse : int32_t {
	W_TRAFF, // and träffad: id, art, avstånd, hagel
	W_NERE, // den landade: id, art, underlag
	W_IVAG, // den kom undan
	W_LYFTER, // syns över vassen
	W_DUVA, // lerduva träffad
	W_DUVA_MISS, // lerduva i marken
	W_TAVLA, // måltavla: id, lokalt x, lokalt y, avstånd
	W_NEDSLAG, // skottet slog i något: underlag
	W_BOM, // skottet träffade inget: närmaste fågel, hur långt framför (+) eller bakom, över eller under
	W_VINGSLAG, // id, art, kraft
	W_NARA, // enstaka hagel: fjädrar men ingen träff
	W_LATE, // läte: id, art
	W_FJADER
};
struct Varldshandelse {
	int32_t typ = 0, id = 0, art = 0, skott = 0;
	float a = 0, b = 0, c = 0;
	V3 p, v;
};

enum PTyp : uint8_t { P_FJADER, P_ROK, P_DROPPE, P_STANK, P_FLAMMA, P_GNISTA, P_DUN, P_STRA, P_RING, P_DAMM, P_SKARVA, P_HYLSA, P_SPAR };
struct Partikel {
	V3 p, v;
	float storlek = .1f, vaxer = 0, vrid = 0, vfart = 0, liv = 1, t = 0, drag = 1, tyngd = 1, alfa = 1;
	float r = 1, g = 1, b = 1;
	float ruta = 0; // bild i atlasen
	uint8_t typ = 0;
	V3 axel;
};

struct Svarm { // hagel i luften
	bool pa = false;
	int64_t t0 = 0; // när skottet gick
	int64_t till = 0; // så långt har haglen följts
	int32_t skott = 0;
	V3 o, d;
	V3 rikt[HAGEL];
	float v0[HAGEL];
	uint8_t lever[HAGEL];
	float s = 0; // hur långt svärmens mitt har nått
	int traffar = 0;
	float nara = 1e9f; // närmaste passage, för övningarna
	V3 nara_d;
	int nara_id = 0;
	bool slog = false;
};

class Varld {
public:
	Slump s;
	Fagel f[MAX_FAGLAR];
	Duva d[MAX_DUVOR];
	Tavla tavlor[MAX_TAVLOR];
	Svarm svarmar[MAX_SVARMAR];
	std::vector<Partikel> part;
	float traffyta = 1.f; // svårighetsgraden: större eller mindre träffyta
	int hagelkrav = 2;
	float sektor = 50 * PI / 180; // hur långt åt sidorna änderna flyger
	V3 vind{ .7f, 0, .25f };
	bool rum = false; // genomsikt: bryggan och ängen närmast finns inte
	float vagg_z = -2.4f;

	int ny_and(int art, V3 fran, float vantar, float tid, float svarighet);
	int ny_duva(V3 fran, V3 fart);
	void satt_tavla(int id, const Pose &po, bool rund, float bx, float by, bool pa, int64_t tid);
	void rensa(bool tavlor_ocksa);
	void skott(const Skott &s); // direkt träff för pistolen, svärm för hagelgeväret
	void steg(float dt, int64_t tid); // tid = när bilden visas
	int64_t klocka = 0; // senaste bildens tid
	void flytta(int64_t ns); // klockan har rättats: det som redan hänt följer med
	bool ta(Varldshandelse &h);
	Fagel *hitta(int id);
	void fly(int id); // tiden är ute
	void hamta(int id); // hunden har tagit den

	// partiklar
	void mynning(const Skott &s);
	void hylsa(V3 p, V3 v, bool stor);
	void fjadrar(V3 p, V3 v, int art, int antal, float kraft);
	void plask(V3 p, float kraft);
	void damm(V3 p, int antal);
	void skarvor(V3 p, V3 v);
	// 20 tal per partikel. sort: 0 mjuka nära, 1 hårda (hylsor och skärvor), 2 mjuka bortom vasskanten
	int bild(float *ut, int max, V3 oga, int sort) const;
	int spar(float *ut, int max) const; // kulspår: från (3) + styrka, till (3) + bredd
	int ringar(float *ut, int max) const; // vattenringar: x, z, radie, styrka
	int hylsor_studs = 0; // antal studsar sedan sist (för ljudet)
	V3 studs_p;

	bool traffa_linje(V3 o, V3 rikt, int64_t t, float max_l, int skott_id, bool rapport);

private:
	std::vector<Varldshandelse> ko;
	int nasta_id = 1;
	struct Ring {
		V3 p;
		float t = -1, kraft = 0;
	} ring[12];
	int ringnr = 0;
	void ringa(V3 p, float kraft);
	void lagg(const Varldshandelse &h) { ko.push_back(h); }

public:
	void buren(float *ut); // lederna hos en fågel som hänger i hundens mun

private:
	void valj_mal(Fagel &g);
	void flyg(Fagel &g, float dt);
	void vrid(Fagel &g, float nick, float dt);
	void rumskurva(const Fagel &g, float u, V3 &p, V3 &d, V3 &dd) const;
	float rumsfart(const Fagel &g, V3 p) const;
	bool in_i_rummet(Fagel &g);
	void genom_rummet(Fagel &g, float dt);
	void fall(Fagel &g, float dt);
	void animera(Fagel &g, float dt);
	void falla(Fagel &g, V3 rikt, float kraft, int hagel, float avst, int skott);
	void svarmsteg(Svarm &q, int64_t ta, int64_t tb);
	void folj(Svarm &q, int64_t tid, float dt);
	V3 kapsel(const Fagel &g, V3 lokal) const { return lokal * artpar(g.art).skala; }
};

// Hur långt ett hagel har kommit efter t sekunder, och hur lång tid det tar till ett avstånd.
float hagelvag(float v0, float t);
float hageltid(float v0, float s);
constexpr float HAGELFART = 260.f; // långsammare än i verkligheten, så att framförhållningen känns: ungefär en andlängd på 17 meter

} // namespace jakt
