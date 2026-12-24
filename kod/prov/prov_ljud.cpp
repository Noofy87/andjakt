// Prov av ljudmotorn utan ljudkort: väntan, riktning, avstånd, eko, klick, överstyrning och räknetid.
//   prov_ljud <spel/data>  [mapp för wav-filer att lyssna på]
#include "../src/klipp.h"
#include "../src/ljud.h"
#include "prov.h"
#include <chrono>
#include <memory>

using namespace jakt;

static std::vector<uint8_t> s_oron;

struct Prov {
	std::unique_ptr<Ljud> l = std::make_unique<Ljud>();
	std::vector<float> ut;
	Prov() {
		l->satt_oron((const int16_t *)s_oron.data(), (int)(s_oron.size() / 2));
		l->lyssnare(Pose());
	}
	void kor(int ramar, int bit = 96, const std::function<void(int)> &varje = nullptr) { // bit = så mycket som telefonens ljudkrets hämtar åt gången
		for (int i = 0; i < ramar; i += bit) {
			if (varje) {
				varje((int)(ut.size() / 2));
			}
			const size_t o = ut.size();
			ut.resize(o + (size_t)bit * 2);
			l->rendera(ut.data() + o, bit);
		}
	}
	void lagg(int i, std::vector<float> v, int kanaler = 1) {
		auto k = std::make_unique<Klipp>();
		k->v = std::move(v), k->kanaler = kanaler, k->ramar = (int)k->v.size() / kanaler;
		l->satt_klipp(i, std::move(k));
	}
	float sida(int kanal, size_t a, size_t b) const {
		double s = 0;
		for (size_t i = a; i < b && i * 2 + 1 < ut.size(); i++) {
			s += (double)ut[i * 2 + (size_t)kanal] * ut[i * 2 + (size_t)kanal];
		}
		return (float)std::sqrt(s / std::max<size_t>(1, b - a));
	}
	int borjan(int kanal, float g) const { // första ramen starkare än g
		for (size_t i = 0; i * 2 + 1 < ut.size(); i++) {
			if (std::fabs(ut[i * 2 + (size_t)kanal]) > g) {
				return (int)i;
			}
		}
		return -1;
	}
};

static std::vector<float> brus(int n, uint32_t s = 7) {
	std::vector<float> v((size_t)n);
	for (float &x : v) {
		s = s * 1664525u + 1013904223u;
		x = ((float)(s >> 8) / 8388608.f - 1.f) * .3f;
	}
	return v;
}
static std::vector<float> knapp_() { // en kort smäll på en ram
	std::vector<float> v(64, 0.f);
	v[0] = 1.f;
	return v;
}
static Kommando hor(V3 p, int flaggor = KF_RUM, float gain = 1.f) {
	Kommando k;
	k.klipp = 0, k.flaggor = (uint8_t)flaggor, k.pos = p, k.gain = gain, k.buss = B_DJUR;
	return k;
}

static void klippen(const std::vector<uint8_t> &d) {
	std::printf("Klippen i spelet\n");
	uint32_t n = 0;
	std::memcpy(&n, d.data(), 4);
	std::string j((const char *)d.data() + 4, n);
	size_t o = 4 + n, i = 1;
	int antal = 0, trasiga = 0, sena = 0, heta = 0;
	float sen_vapen = 0;
	int antal_vapen = 0;
	while ((i = j.find("[\"", i)) != std::string::npos) {
		const size_t e = j.find('"', i + 2);
		const std::string namn = j.substr(i + 2, e - i - 2);
		const size_t storlek = (size_t)std::strtoul(j.c_str() + e + 2, nullptr, 10);
		i = e;
		auto k = las_klipp(d.data() + o, storlek);
		o += storlek;
		antal++;
		if (!k || k->ramar < 2) {
			trasiga++;
			std::printf("       trasigt: %s\n", namn.c_str());
			continue;
		}
		float t = 0;
		for (float x : k->v) {
			t = std::max(t, std::fabs(x));
		}
		heta += t > 1.0001f;
		// tiden till dess att anslaget börjar: 8 procent av det starkaste under den första halvsekunden
		float t2 = 0;
		const size_t halv = std::min(k->v.size(), (size_t)24000 * k->kanaler);
		for (size_t q = 0; q < halv; q++) {
			t2 = std::max(t2, std::fabs(k->v[q]));
		}
		size_t b = 0;
		while (b < halv && std::fabs(k->v[b]) < .08f * t2) {
			b++;
		}
		const float ms = (float)(b / k->kanaler) / 48.f;
		// ekot sväller upp mjukt och hörs först en kvarts sekund efter skottet: det mäts som de övriga ljuden
		bool skott = false;
		for (const char *v : { "pistol_", "hagel_", "bock_", "sida_", "auto_" }) {
			skott |= namn.rfind(v, 0) == 0 && namn.find("_eko") == std::string::npos;
		}
		antal_vapen += skott;
		if (skott) {
			sen_vapen = std::max(sen_vapen, ms);
			std::printf("       %-14s börjar efter %.2f ms, topp %.2f\n", namn.c_str(), ms, t);
		} else if (ms > 25.f && k->ramar < 48000 * 6) {
			sena++;
			std::printf("       sen start: %-14s %.0f ms\n", namn.c_str(), ms);
		}
	}
	krav(antal > 100 && !trasiga, "alla klipp går att läsa", "%.0f klipp", antal);
	krav(!heta, "inget klipp är överstyrt", "%.0f", heta);
	krav(antal_vapen == 15, "alla fem vapnen har tre egna skott", "%.0f skott", antal_vapen);
	krav(sen_vapen < 1.f, "skotten börjar genast", "som mest %.2f ms", sen_vapen);
	krav(sena == 0, "övriga ljud börjar genast", "%.0f sena", sena);
}

static void vantan() {
	std::printf("Väntan i mixern\n");
	Prov p;
	p.lagg(0, brus(4800));
	int varst = 0;
	for (int k = 0; k < 40; k++) { // skottet kommer när som helst mellan två hämtningar
		p.ut.clear();
		p.kor(96 * 3);
		p.ut.clear();
		Kommando c;
		c.klipp = 0;
		p.l->fran_skott(c);
		p.kor(960);
		varst = std::max(varst, p.borjan(0, 1e-4f));
		p.kor(9600);
	}
	krav(varst <= 2, "skottet börjar på första ramen i nästa hämtning", "ram %.0f", varst);
	p.ut.clear();
	Kommando c = hor({ 0, 0, -34.3f }, KF_RUM | KF_FORDROJ, 8.f);
	p.l->fran_spel(c);
	p.kor(9600);
	const float ms = p.borjan(0, 1e-3f) / 48.f;
	krav(std::fabs(ms - 100.f) < 2.f, "ljudet från 34,3 meter kommer efter en tiondel", "%.1f ms", ms);
	p.kor(9600);
	p.ut.clear();
	const int64_t nu = p.l->ram_nu();
	Kommando t;
	t.klipp = 0, t.ram = nu + 1234;
	p.l->fran_spel(t);
	p.kor(4800);
	krav(std::abs(p.borjan(0, 1e-4f) - 1234) <= 2, "ett ljud på bestämd tid", "ram %.0f av 1234", p.borjan(0, 1e-4f));
}

static void riktning() {
	std::printf("Riktning\n");
	struct {
		const char *namn;
		V3 p;
	} H[] = { { "vänster", { -8, 0, 0 } }, { "höger", { 8, 0, 0 } }, { "rakt fram", { 0, 0, -8 } }, { "bakom", { 0, 0, 8 } }, { "snett ovan till höger", { 4, 5, -5 } } };
	float fram = 0, bak = 0;
	for (auto &h : H) {
		Prov p;
		p.lagg(0, brus(24000));
		p.l->fran_spel(hor(h.p, KF_RUM, 6.f));
		p.kor(24000);
		Prov q; // en smäll för tidsskillnaden
		q.lagg(0, knapp_());
		q.l->fran_spel(hor(h.p, KF_RUM, 8.f));
		q.kor(960);
		const float skillnad = dbv(p.sida(1, 4800, 20000)) - dbv(p.sida(0, 4800, 20000));
		int tv = 0, th = 0;
		float mv = 0, mh = 0;
		for (int i = 0; i < 960; i++) {
			if (std::fabs(q.ut[(size_t)i * 2]) > mv) {
				mv = std::fabs(q.ut[(size_t)i * 2]), tv = i;
			}
			if (std::fabs(q.ut[(size_t)i * 2 + 1]) > mh) {
				mh = std::fabs(q.ut[(size_t)i * 2 + 1]), th = i;
			}
		}
		const float us = (tv - th) / 48.f * 1000.f;
		std::printf("       %-22s höger mot vänster öra %+.1f dB, %+.0f mikrosekunder före\n", h.namn, skillnad, us);
		// ljust mot dovt skiljer framför från bakom
		double d = 0, a = 0;
		for (size_t i = 9601; i < 20000; i++) {
			const float x = p.ut[i * 2] - p.ut[(i - 1) * 2];
			d += (double)x * x, a += (double)p.ut[i * 2] * p.ut[i * 2];
		}
		const float ljus = (float)std::sqrt(d / a);
		if (h.p.z < 0 && h.p.x == 0) {
			fram = ljus;
			krav(std::fabs(skillnad) < 1.f && std::fabs(us) < 45.f, "mitt fram hörs lika i båda öronen", "%.1f dB", skillnad);
		} else if (h.p.z > 0 && h.p.x == 0) {
			bak = ljus;
		} else if (h.p.y == 0) {
			krav(skillnad * h.p.x > 0 && std::fabs(skillnad) > 6.f && us * h.p.x > 0 && std::fabs(us) > 350.f && std::fabs(us) < 900.f, "sidan hörs", "%.1f dB, %.0f mikrosekunder", skillnad, us);
		}
	}
	krav(fram > bak * 1.05f, "bakom låter dovare än framför", "%.2f mot %.2f", bak, fram);
}

static void avstand() {
	std::printf("Avstånd\n");
	float forra = 1e9f;
	bool faller = true;
	for (float m : { 2.f, 10.f, 25.f, 60.f }) {
		Prov p;
		p.lagg(0, brus(24000));
		p.l->fran_spel(hor({ 0, 1, -m }, KF_RUM, 1.f));
		p.kor(20000);
		const float s = dbv(p.sida(0, 4800, 18000));
		std::printf("       %2.0f m: %.1f dB\n", m, s);
		faller &= s < forra - 5.f;
		forra = s;
	}
	krav(faller, "längre bort är svagare", "");
}

static void eko(const std::string &ut) {
	std::printf("Ekot från skogsbrynet\n");
	Prov p;
	p.lagg(0, knapp_());
	p.l->fran_skott(hor({ 0, 0, -1 }, KF_RUM | KF_EKO, 6.f));
	p.kor(48000 * 2);
	const float direkt = topp(p.ut, 0, 2400);
	const float T[6] = { .262f, .385f, .498f, .655f, .820f, 1.080f };
	bool ratt = true, fallande = true;
	float forra = 1e9f;
	for (float t : T) {
		const size_t a = (size_t)(t * 48000);
		const float n = topp(p.ut, a - 200, a + 1100), tyst = topp(p.ut, a - 1700, a - 300);
		std::printf("       %4.0f ms: %.0f dB mot direktljudet\n", t * 1000, dbv(n / direkt));
		ratt &= n > tyst * 1.5f && n > direkt * .001f;
		fallande &= n < forra;
		forra = n;
	}
	krav(ratt, "sex studsar på rätt tid", "");
	krav(fallande, "varje studs är svagare än den förra", "");
	krav(p.sida(0, 12576, 13500) > p.sida(1, 12576, 13500) && p.sida(1, 18480, 19400) > p.sida(0, 18480, 19400), "första studsen från vänster, andra från höger", "");
	krav(topp(p.ut, (size_t)(1.5 * 48000), 48000 * 2) < 1e-4f, "det blir tyst efteråt", "%.6f", topp(p.ut, 72000, 96000));
	Prov q;
	q.lagg(0, knapp_());
	q.l->fran_skott(hor({ 0, 0, -1 }, KF_RUM | KF_EKO | KF_BARAEKO, 6.f));
	q.kor(48000);
	krav(topp(q.ut, 0, 9600) < 1e-5f && topp(q.ut, 12000, 48000) > 0, "skottets egen ekoröst hörs bara som eko", "");
	(void)ut;
}

// En ren ton ska förbli ren när källan och huvudet rör sig. Klick syns som ljud högt över tonen.
static float klick(const std::vector<float> &x, size_t a, size_t b) {
	double h = 0, s = 0;
	float z[4] = {};
	for (size_t i = a; i < b; i++) {
		const float v = x[i * 2];
		float d = v; // fjärde skillnaden: en ton på 300 Hz dämpas 112 dB, ett hopp går rakt igenom
		for (float &q : z) {
			const float n = d - q;
			q = d;
			d = n;
		}
		if (i > a + 8) {
			h = std::max(h, (double)std::fabs(d));
		}
		s = std::max(s, (double)std::fabs(v));
	}
	return dbv((float)(h / std::max(s, 1e-9)));
}
static void rorelse() {
	std::printf("Klick vid rörelse\n");
	std::vector<float> ton(48000);
	for (size_t i = 0; i < ton.size(); i++) {
		ton[i] = (float)(.5 * std::sin((double)i * 2 * 3.14159265358979 * 300 / 48000));
	}
	Prov stilla;
	stilla.lagg(0, ton);
	stilla.l->fran_spel(hor({ 2, 0, -6 }, KF_RUM | KF_SLINGA, 4.f));
	stilla.kor(48000);
	const float bas = klick(stilla.ut, 4800, 48000);
	auto mat = [&](const char *namn, int flaggor, const std::function<void(Prov &, float)> &ror) {
		Prov p;
		p.lagg(0, ton);
		Kommando k = hor({ 2, 0, -6 }, flaggor | KF_SLINGA, 4.f);
		k.nyckel = 5;
		p.l->fran_spel(k);
		p.kor(48000 * 3, 96, [&](int ram) { ror(p, ram / 48000.f); });
		const float d = klick(p.ut, 72000, 48000 * 3);
		krav(d < -62.f, namn, "%.0f dB, stilla %.0f dB", d, bas);
	};
	mat("huvudet vrids 400 grader i sekunden", KF_RUM, [](Prov &p, float t) {
		Pose h;
		h.q = axelvinkel({ 0, 1, 0 }, t * 7.f);
		p.l->lyssnare(h);
	});
	mat("ljudet flyger förbi", KF_RUM, [](Prov &p, float t) {
		Kommando k = hor({ std::sin(t * 2.f) * 12.f, 3, -5 }, KF_RUM, 4.f);
		k.typ = K_FLYTTA, k.nyckel = 5, k.fart = { std::cos(t * 2.f) * 24.f, 0, 0 };
		p.l->fran_spel(k);
	});
	mat("ekot när huvudet vrids", KF_RUM | KF_EKO | KF_BARAEKO, [](Prov &p, float t) {
		Pose h;
		h.q = axelvinkel({ 0, 1, 0 }, t * 7.f);
		p.l->lyssnare(h);
	});
}

static void trangsel() {
	std::printf("Många ljud på en gång\n");
	Prov p;
	p.lagg(0, brus(96000));
	std::vector<float> small = brus(24000, 99);
	for (size_t i = 0; i < small.size(); i++) {
		small[i] *= 3.2f * std::exp(-(float)i / 4000.f);
	}
	p.lagg(1, small);
	for (int i = 0; i < 50; i++) {
		Kommando k = hor({ std::sin(i * 1.3f) * 9, 1, std::cos(i * 1.3f) * 9 }, KF_RUM | KF_SLINGA | KF_EKO, 1.f);
		p.l->fran_spel(k);
	}
	p.kor(9600);
	for (int i = 0; i < 6; i++) {
		Kommando k;
		k.klipp = 1;
		p.l->fran_skott(k);
	}
	const auto t0 = std::chrono::steady_clock::now();
	p.kor(48000);
	const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	krav(friskt(p.ut) && topp(p.ut) <= 1.f, "ingen överstyrning", "topp %.3f", topp(p.ut));
	std::printf("       %d röster samtidigt\n", p.l->roster.load());
	krav(s < .85, "hinner räknas i tid även på den här datorn", "%.0f procent av tiden", s * 100);
}

int main(int n, char **a) {
	const std::string data = n > 1 ? a[1] : "spel/data";
	s_oron = las_fil(data + "/oron.dat");
	krav(s_oron.size() == (size_t)ORON_EL * ORON_AZ * 2 * ORON * 2, "öronfiltren finns", "%.0f byte", (double)s_oron.size());
	tysta_denormaler();
	klippen(las_fil(data + "/ljud.dat"));
	vantan();
	riktning();
	avstand();
	eko(n > 2 ? a[2] : "");
	rorelse();
	trangsel();
	std::printf("\n%s\n", s_fel ? "FEL" : "allt ok");
	return s_fel ? 1 : 0;
}
