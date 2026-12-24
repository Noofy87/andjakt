// Vingslag – ljudmotorn. Rumsligt ljud med egna öronfilter, skogseko och lägsta möjliga väntan för skotten.
#pragma once
#include "bas.h"
#include <memory>

namespace jakt {

constexpr int MAX_ROSTER = 56; // samtidiga ljud
constexpr int MAX_KLIPP = 256;
constexpr int ORON = 72; // öronfiltrets längd i ramar
constexpr int ORON_AZ = 72, ORON_EL = 25; // var femte grad i sidled, var 7,5:e i höjdled
constexpr int BLOCK = 192; // längsta bit som räknas åt gången

enum Buss : uint8_t { B_VAPEN, B_DJUR, B_MILJO, B_MUSIK, B_MENY, B_ANTAL };

struct Klipp { // ett inläst ljud
	std::vector<float> v; // mono, eller vänster och höger om vartannat
	int kanaler = 1;
	int ramar = 0;
};

enum KTyp : uint8_t { K_SPELA, K_FLYTTA, K_SLUTA, K_TYST };
enum KFlagga : uint8_t { KF_RUM = 1, KF_SLINGA = 2, KF_FORDROJ = 4, KF_EKO = 8, KF_BARAEKO = 16 };

struct Kommando {
	uint8_t typ = K_SPELA, buss = B_VAPEN, flaggor = 0;
	int16_t klipp = -1;
	uint32_t nyckel = 0; // eget namn på ljudet, för att kunna flytta eller sluta det
	float gain = 1, takt = 1, pan = 0;
	float nara = 1.f; // avståndet där ljudet är som starkast, meter
	float ton = 0; // intoning i sekunder, eller borttoning när typ är K_SLUTA
	V3 pos, fart;
	int64_t ram = 0; // 0 = genast
	int32_t fran = 0; // hoppa in en bit i klippet
	uint32_t marke = 0; // >0: rapportera när första ramen hörs (för mätningen)
};

struct Klocka { // sambandet mellan ljudets ramar och tiden
	int64_t ram = 0, ns = 0;
	int matt = 0;
};

struct Marke { // när ett märkt ljud verkligen hördes
	uint32_t marke;
	int64_t ns;
};

class Ljud {
public:
	Ljud();
	bool satt_oron(const int16_t *d, int antal); // öronfiltren: EL × AZ × (vänster, höger) × ORON
	bool har_oron() const { return oron_klara.load(std::memory_order_acquire); }
	void satt_klipp(int i, std::unique_ptr<Klipp> k); // spelets tråd
	const Klipp *klipp(int i) const { return i >= 0 && i < MAX_KLIPP ? kl[i].load(std::memory_order_acquire) : nullptr; }

	bool fran_skott(const Kommando &k) { return ko_skott.lagg(k); } // vapentråden
	bool fran_spel(const Kommando &k) { return ko_spel.lagg(k); } // spelets tråd
	void lyssnare(const Pose &p) { huvud.satt(p); }
	void volym(int buss, float v) { vol[buss].store(v, std::memory_order_relaxed); }
	void allt(float v) { master.store(v, std::memory_order_relaxed); }
	void dampning(float v) { duck.store(v, std::memory_order_relaxed); } // 0..1: musiken och miljön sänks en stund efter ett skott

	void rendera(float *ut, int ramar); // ljudtråden
	int64_t ram_nu() const { return ram.load(std::memory_order_relaxed); }
	void klocka(const Klocka &k) { klock.satt(k); }
	int64_t ns_vid(int64_t r) const;
	int64_t ram_vid(int64_t ns) const;
	bool ta_marke(Marke &m) { return ko_marke.ta(m); }

	std::atomic<float> last{ 0 }, last_max{ 0 };
	std::atomic<int> roster{ 0 };

private:
	struct Rost {
		bool pa = false;
		const Klipp *k = nullptr;
		uint8_t buss = 0, flaggor = 0;
		uint32_t nyckel = 0, marke = 0;
		double lage = 0;
		int64_t start = 0;
		float gain = 0, mal = 0, steg = 0; // tonas mot mal
		bool slutar = false;
		float takt = 1, pan = 0, nara = 1;
		V3 pos, fart;
		float lp = 0, lpk = 1; // luftens dämpning av diskanten
		float avst = 1, avst_forra = -1; // avståndets styrka, nu och förra blocket
		float hist[ORON - 1] = {}; // tidigare ramar till öronfiltret
		float fv[ORON] = {}, fh[ORON] = {}; // filtren som gällde sist
		bool ny = true;
	};
	Rost r[MAX_ROSTER];
	std::array<std::atomic<const Klipp *>, MAX_KLIPP> kl;
	std::vector<std::unique_ptr<Klipp>> agda;
	std::vector<float> oron;
	std::atomic<bool> oron_klara{ false };
	Ko<Kommando, 256> ko_skott, ko_spel;
	Ko<Marke, 64> ko_marke;
	Delad<Pose> huvud;
	Delad<Klocka> klock;
	std::atomic<int64_t> ram{ 0 };
	std::atomic<float> vol[B_ANTAL], master{ 1 }, duck{ 0 };
	float volnu[B_ANTAL], masternu = 1, ducknu = 0;
	float grans = 1; // begränsaren

	// Ekot från skogsbrynet för djur och träffar: några studsar från olika håll, dovare ju längre bort.
	static constexpr int EKO_N = 1 << 16, EKO_T = 6;
	std::vector<float> ekobuf;
	uint32_t ekopos = 0;
	float ekolp[EKO_T] = {}, ekohist[EKO_T][ORON - 1] = {};
	float ekofv[EKO_T][ORON] = {}, ekofh[EKO_T][ORON] = {}; // filtren som gällde sist, så att de glider när huvudet vrids
	bool ekony = true;
	int ekotyst = 1 << 30;

	void utfor(const Kommando &k);
	void block(float *ut, int n);
	void rost(Rost &q, float *v, float *h, int n, const Pose &hu);
	void filter_for(V3 rikt, float *v, float *h) const;
	static void falta(const float *x, const float *a0, const float *a1, float *ut, int n, float g0, float g1);
};

void tysta_denormaler();

} // namespace jakt
