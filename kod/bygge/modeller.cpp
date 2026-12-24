// Vingslag – bygger vapnen, handskarna, lerduvan och tavlorna. Hunden och änderna har egna program: skvatt.cpp och anderna.cpp.
//
//   modeller <utfil.dat> [vapen|jakt|hand|annat …]
//
// Filen: för varje nät ett namn (32 byte), antal hörn och index, sedan läge, riktning, karta, ben/skugga, färg och index.
#include "../src/vapen.h"
#include "form.h"
#include <map>

using namespace form;

static float brus3(V3 p) { // mjukt brus -1..1
	auto h = [](int x, int y, int z) {
		uint32_t a = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;
		a = (a ^ (a >> 13)) * 1274126177u;
		return ((a ^ (a >> 16)) & 0xffff) / 32767.5f - 1.f;
	};
	const int x = (int)std::floor(p.x), y = (int)std::floor(p.y), z = (int)std::floor(p.z);
	float fx = p.x - x, fy = p.y - y, fz = p.z - z;
	fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy), fz = fz * fz * (3 - 2 * fz);
	float s = 0;
	for (int k = 0; k < 8; k++) {
		s += h(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2)) * ((k & 1) ? fx : 1 - fx) * ((k >> 1 & 1) ? fy : 1 - fy) * ((k >> 2) ? fz : 1 - fz);
	}
	return s;
}
struct Farg {
	float r, g, b;
};
static void satt(Horn &h, Farg f, float a) {
	h.c1[0] = (uint8_t)(klamp(f.r, 0.f, 1.f) * 255.f + .5f);
	h.c1[1] = (uint8_t)(klamp(f.g, 0.f, 1.f) * 255.f + .5f);
	h.c1[2] = (uint8_t)(klamp(f.b, 0.f, 1.f) * 255.f + .5f);
	h.c1[3] = (uint8_t)(klamp(a, 0.f, 1.f) * 255.f + .5f);
}
static void ben(Horn &h, const Form &f, float mjukt) {
	int a, b;
	float w;
	f.vikter(h.p, mjukt, a, b, w);
	h.c0[0] = (uint8_t)a, h.c0[1] = (uint8_t)b, h.c0[2] = (uint8_t)(w * 255.f + .5f);
}
static void fast(Nat &m, int b) {
	for (Horn &h : m.h) {
		h.c0[0] = h.c0[1] = (uint8_t)b, h.c0[2] = 255;
	}
}
static Kv vr(V3 a, float v) { return axelvinkel(a, v); }
static const V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };

// ================================================================ vapnen

enum { M_STAL, M_MASSING, M_TRA, M_EMALJ, M_GUMMI, M_PARLA, M_SVART, M_HYLSA, M_LADER, M_TYG, M_VIT, M_GRAVYR, M_LOPP, M_BLANK,
	M_SILVER, M_RUTIG, M_HARDAD, M_PLAST, M_KAMO }; // nysilver med gravyr, nätskuren valnöt, färghärdat stål, svart plast, vasskamouflage

static Nat del(const Form &f, const Form &allt, float cell, int tri, float fel, int mat, Farg ton = { 1, 1, 1 }, float kant = .0008f, float sk = .03f) {
	return gor(f, allt, cell, (size_t)tri, fel, kant, sk, [=](Horn &h) { satt(h, ton, mat / 255.f); });
}
static Nat ror(V3 c, const std::vector<std::pair<float, float>> &pr, int seg, int mat, Farg ton = { 1, 1, 1 }) {
	Nat m = svarv(pr, seg);
	for (Horn &h : m.h) {
		h.p = h.p + c;
		satt(h, ton, mat / 255.f);
	}
	return m;
}
static void vand(Nat &m) { // insidan ut
	for (size_t i = 0; i < m.hi.size(); i += 3) {
		std::swap(m.hi[i + 1], m.hi[i + 2]);
	}
	for (Horn &h : m.h) {
		h.n = -h.n;
	}
}
static Nat pipa(V3 c, float z0, float z1, float R0, float R1, float r, int mat, Farg ton) { // z0 = mynningen, z1 = bak
	Nat m = ror(c, { { r, z0 + .0010f }, { r + .0008f, z0 }, { R1 - .0009f, z0 }, { R1, z0 + .0009f }, { R1, z0 + .010f }, { bland(R1, R0, .4f), bland(z0, z1, .55f) }, { R0, z1 - .020f }, { R0, z1 } }, 28, mat, ton);
	Nat in = ror(c, { { r, z1 }, { r, z0 + .0010f } }, 24, M_LOPP);
	m.lagg(in);
	Nat bak = ror(c, { { R0, z1 }, { r + .0009f, z1 }, { r, z1 - .0008f } }, 28, mat, ton);
	m.lagg(bak);
	return m;
}

static void patron(std::ofstream &ut, const char *namn, float r, float L, bool plast, Farg f) { // origo i bakplanet, kulan åt -z
	Nat m;
	const float k = plast ? .30f : 1.f; // hagelpatron: mässing bara längst bak
	m.lagg(ror({}, { { .0002f, 0 }, { r * .30f, 0 }, { r * .32f, -.0004f }, { r * .36f, 0 }, { r * 1.13f, 0 }, { r * 1.16f, -.0004f }, { r * 1.16f, -.0014f }, { r, -.0022f }, { r, -L * k } }, 24, M_MASSING));
	if (plast) {
		m.lagg(ror({}, { { r * .985f, -L * k }, { r * .985f, -L * .955f }, { r * .93f, -L }, { r * .62f, -L }, { r * .55f, -L * .965f }, { .0002f, -L * .955f } }, 24, M_HYLSA, f));
	} else {
		m.lagg(ror({}, { { r * .96f, -L }, { r * .95f, -L * 1.12f }, { r * .75f, -L * 1.27f }, { r * .40f, -L * 1.34f }, { .0002f, -L * 1.36f } }, 20, M_STAL, f));
	}
	for (Horn &h : m.h) { // svarven går framåt: vänd rätt väg
		h.c0[0] = h.c0[1] = 0;
	}
	vand(m);
	for (Horn &h : m.h) {
		h.n = h.n;
	}
	skriv(ut, namn, m);
}

#include "jaktvapen.h"

static void vapen(std::ofstream &ut, std::function<void(int)> klar) {
	std::printf("pistolen\n");
	const Farg PETROL{ .035f, .200f, .215f }, VAL{ .92f, .74f, .60f }, BLA{ .70f, .78f, .95f }, ETT{ 1, 1, 1 };
	{ // ---------------- trippelpistolen
		const VapenMatt &v = vapenmatt(V_PISTOL);
		Form allt, f; // stommen: emaljerad, rundad, med mässingskanter
		f.k = .012f;
		f.lada({ 0, .040f, -.0105f }, { .0215f, .0300f, .0185f }, .008f); // låsstycket bakom piporna
		f.lada({ 0, .0145f, -.0300f }, { .0145f, .0125f, .0480f }, .007f); // under piporna, fram till gångjärnet
		f.klot({ 0, .0160f, -.0660f }, { .0125f, .0125f, .0125f });
		f.k = .014f;
		f.lada({ 0, .010f, .0060f }, { .0150f, .0180f, .0170f }, .008f).vriden = false;
		f.vrid(vr(X, .28f));
		f.op = O_MINUS;
		f.k = .0015f;
		f.lada({ 0, .060f, -.0640f }, { .05f, .0335f, .0345f }, .001f); // plats för piporna
		Form bygel; // varbygeln
		bygel.k = 0;
		for (int i = 0; i < 9; i++) {
			auto pt = [](float a) { return V3{ 0, -.0060f + .0185f * -std::sin(a), -.0285f + .0225f * -std::cos(a) }; };
			const float a = -.25f + (PI + .25f) * i / 9, b = -.25f + (PI + .25f) * (i + 1) / 9;
			bygel.kon(pt(a), pt(b), .0026f, .0026f);
		}
		Form kolv; // valnötskolven, handfylld med tumrygg
		kolv.k = .016f;
		kolv.lada({ 0, -.012f, .0170f }, { .0140f, .0220f, .0185f }, .0125f);
		kolv.vrid(vr(X, .30f));
		kolv.lada({ 0, -.048f, .0265f }, { .0148f, .0300f, .0195f }, .0130f);
		kolv.vrid(vr(X, .22f));
		kolv.klot({ 0, -.0750f, .0320f }, { .0165f, .0130f, .0225f });
		kolv.klot({ 0, .0120f, .0270f }, { .0110f, .0130f, .0120f }); // bäverstjärten
		kolv.op = O_MINUS;
		kolv.k = .008f;
		for (int i = 0; i < 3; i++) {
			kolv.klot({ 0, -.022f - i * .0195f, .0010f + i * .0050f }, { .022f, .0080f, .0060f });
		}
		allt.d = f.d;
		allt.d.insert(allt.d.end(), kolv.d.begin(), kolv.d.end());
		allt.d.insert(allt.d.end(), bygel.d.begin(), bygel.d.end());
		Nat m;
		m.lagg(del(f, allt, .0016f, 3200, .00012f, M_EMALJ, PETROL));
		m.lagg(del(kolv, allt, .0020f, 2600, .00016f, M_TRA, VAL));
		m.lagg(del(bygel, allt, .0014f, 700, .00012f, M_MASSING));
		Form ma; // mässingslister, kolvkappa, skruvar
		ma.k = .002f;
		ma.lada({ 0, .0145f, -.0300f }, { .0152f, .0022f, .0440f }, .0010f);
		ma.klot({ 0, -.0835f, .0335f }, { .0172f, .0060f, .0232f });
		Form mb;
		for (int s = -1; s < 2; s += 2) {
			mb.cyl({ s * .0212f, .0400f, -.0105f }, .0072f, .0072f, .0014f, .0005f);
			mb.vrid(vr(Y, PI / 2));
			mb.cyl({ s * .0136f, -.0440f, .0265f }, .0042f, .0042f, .0022f, .0005f);
			mb.vrid(vr(Y, PI / 2));
			mb.cyl({ s * .0122f, .0160f, -.0660f }, .0085f, .0085f, .0022f, .0006f); // gångjärnstappen
			mb.vrid(vr(Y, PI / 2));
		}
		mb.op = O_MINUS;
		for (int s = -1; s < 2; s += 2) { // skruvspår
			mb.lada({ s * .0230f, .0400f, -.0105f }, { .0010f, .0060f, .0007f }, 0);
			mb.lada({ s * .0162f, -.0440f, .0265f }, { .0010f, .0036f, .0006f }, 0);
			mb.lada({ s * .0147f, .0160f, -.0660f }, { .0009f, .0007f, .0072f }, 0);
		}
		m.lagg(del(ma, allt, .0014f, 900, .0001f, M_MASSING));
		m.lagg(del(mb, allt, .0010f, 1500, .00007f, M_MASSING, ETT, .0004f));
		// bakre siktet: en U-skåra med två vita prickar, överkanten i linje med kornet. Större än på en riktig pistol: i
		// headsetet är kornet då 8 bildpunkter brett och skåran 16, så att ljusspalterna på sidorna syns.
		Form sk;
		const float sy = v.sikt_y;
		sk.k = .002f;
		sk.lada({ 0, sy - .0068f, .0060f }, { .0136f, .0068f, .0042f }, .0009f);
		sk.lada({ 0, sy - .0130f, .0000f }, { .0130f, .0038f, .0120f }, .0010f);
		sk.op = O_MINUS;
		sk.k = 0;
		sk.lada({ 0, sy + .0010f, .0060f }, { .0034f, .0072f, .02f }, .0009f);
		m.lagg(del(sk, sk, .0008f, 700, .00005f, M_SVART, ETT, .0003f, .012f));
		Form pr;
		for (int s = -1; s < 2; s += 2) {
			pr.cyl({ s * .0084f, sy - .0040f, .0102f }, .0019f, .0019f, .0003f, .0001f);
		}
		m.lagg(del(pr, pr, .0004f, 160, .00003f, M_VIT, { .95f, .93f, .86f }, .0002f, .002f));
		fast(m, 0);
		skriv(ut, "pistol_stomme", m);

		Nat p; // piporna: mässing med stålband, bryts runt gångjärnet
		for (int i = 0; i < 3; i++) {
			p.lagg(pipa(v.pipa[i], v.mynning_z, v.bak_z, .0098f, .0092f, .0058f, M_MASSING, ETT));
		}
		Form band;
		band.k = .004f;
		for (float z : { -.1780f, -.1120f, -.0400f }) {
			for (int i = 0; i < 3; i++) {
				band.cyl({ v.pipa[i].x, v.pipa[i].y, z }, .0118f, .0118f, z < -.17f ? .0060f : .0035f, .0009f);
			}
		}
		band.k = .006f;
		band.lada({ 0, .0460f, -.1050f }, { .0050f, .0050f, .0700f }, .001f); // skena mellan piporna
		band.lada({ 0, .0270f, -.0800f }, { .0065f, .0085f, .0420f }, .003f); // undre skenan ner till gångjärnet
		band.klot({ 0, .0180f, -.0660f }, { .0080f, .0100f, .0100f });
		Form ihal = band;
		ihal.op = O_MINUS;
		ihal.k = 0;
		for (int i = 0; i < 3; i++) {
			ihal.cyl({ v.pipa[i].x, v.pipa[i].y, -.11f }, .0088f, .0088f, .10f, 0);
		}
		p.lagg(del(ihal, ihal, .0015f, 2600, .0001f, M_STAL, BLA));
		Form ko; // siktskena och korn på översta pipan
		ko.k = .002f;
		ko.lada({ 0, .0712f, -.1060f }, { .0032f, .0024f, .0720f }, .0007f);
		ko.poly({ { 0, .0720f, -.1880f }, { 0, .0720f, -.1660f }, { 0, sy - .0002f, -.1745f }, { 0, sy, -.1752f }, { 0, sy, -.1768f }, { 0, sy - .0010f, -.1780f } }, .0022f, .0002f);
		p.lagg(del(ko, ko, .0008f, 700, .00005f, M_SVART, ETT, .0003f, .012f));
		Form pa;
		pa.cyl({ 0, sy - .0030f, -.1722f }, .0017f, .0017f, .0014f, .0002f);
		p.lagg(del(pa, pa, .0004f, 100, .00002f, M_PARLA, { 1, .20f, .08f }, .0002f, .002f));
		fast(p, 1);
		skriv(ut, "pistol_pipor", p);

		Form av; // avtryckaren
		av.k = .003f;
		av.kon({ 0, .0060f, -.0240f }, { 0, -.0060f, -.0275f }, .0030f, .0026f);
		av.kon({ 0, -.0060f, -.0275f }, { 0, -.0165f, -.0245f }, .0026f, .0021f);
		Nat a = del(av, av, .0009f, 420, .00006f, M_MASSING, ETT, .0004f, .01f);
		fast(a, 2);
		skriv(ut, "pistol_avtryckare", a);
	}
	klar(0);
	std::printf("hagelgeväret\n");
	{ // ---------------- trepipigt hagelgevär
		const VapenMatt &v = vapenmatt(V_HAGEL);
		Form f; // lådan: mässing med gravyr
		f.k = .010f;
		f.lada({ 0, .0190f, -.0650f }, { .0265f, .0330f, .0215f }, .0070f); // baskylen bakom piporna
		f.lada({ 0, -.0080f, -.1050f }, { .0225f, .0130f, .0560f }, .0065f);
		f.klot({ 0, -.0080f, -.1450f }, { .0200f, .0135f, .0150f });
		f.k = .016f;
		f.lada({ 0, .0020f, -.0330f }, { .0170f, .0200f, .0230f }, .0095f); // mot kolvhalsen
		f.op = O_MINUS;
		f.k = .0015f;
		f.lada({ 0, .0420f, -.1450f }, { .06f, .0390f, .0590f }, .001f);
		Form ko; // kolv och pistolgrepp av valnöt
		ko.k = .012f;
		ko.poly({ { 0, .0150f, -.0290f }, { 0, .0080f, .0150f }, { 0, -.0040f, .0600f }, { 0, -.0030f, .1100f }, { 0, -.0080f, .2000f }, { 0, -.0130f, .3120f }, { 0, -.1060f, .3040f }, { 0, -.0980f, .2300f }, { 0, -.0740f, .1300f },
						{ 0, -.0600f, .0760f }, { 0, -.0620f, .0560f }, { 0, -.0700f, .0420f }, { 0, -.0690f, .0220f }, { 0, -.0480f, .0040f }, { 0, -.0230f, -.0130f }, { 0, -.0170f, -.0290f } },
				.0172f, .0155f);
		ko.k = .030f;
		ko.lada({ 0, -.0580f, .2700f }, { .0205f, .0480f, .0420f }, .0190f); // bakstycket bredare
		ko.lada({ 0, -.0200f, .1900f }, { .0185f, .0140f, .0700f }, .0130f); // kinden
		ko.vrid(vr(X, -.06f));
		ko.op = O_SNITT;
		ko.k = .003f;
		ko.fn([](V3 p) { return p.z - .3080f; }, {}, 1e6f);
		Form kp; // bakkappa av gummi
		kp.k = .004f;
		kp.lada({ 0, -.0590f, .3140f }, { .0200f, .0485f, .0085f }, .0070f);
		kp.vrid(vr(X, .085f));
		Form by;
		by.k = 0;
		for (int i = 0; i < 10; i++) {
			auto pt = [](float a) { return V3{ 0, -.0240f + .0215f * -std::sin(a), -.0430f + .0310f * -std::cos(a) }; };
			const float a = -.2f + (PI + .2f) * i / 10, b = -.2f + (PI + .2f) * (i + 1) / 10;
			by.kon(pt(a), pt(b), .0030f, .0030f);
		}
		Form allt;
		allt.d = f.d;
		allt.d.insert(allt.d.end(), by.d.begin(), by.d.end());
		Nat m;
		m.lagg(del(f, allt, .0022f, 3000, .00016f, M_GRAVYR));
		Nat k = del(ko, ko, .0034f, 3200, .00025f, M_TRA, VAL, .0012f, .04f);
		m.lagg(k);
		m.lagg(del(kp, kp, .0024f, 500, .0002f, M_GUMMI, { .10f, .06f, .05f }));
		m.lagg(del(by, allt, .0018f, 700, .00014f, M_STAL, BLA));
		Form sp; // låsspaken ovanpå, med räfflad platta
		sp.k = .005f;
		sp.lada({ 0, .0525f, -.0560f }, { .0052f, .0024f, .0110f }, .0020f);
		sp.kon({ 0, .0500f, -.0480f }, { .0030f, .0450f, -.0180f }, .0052f, .0040f);
		sp.klot({ .0040f, .0445f, -.0140f }, { .0072f, .0032f, .0095f });
		m.lagg(del(sp, sp, .0014f, 700, .0001f, M_STAL, BLA));
		Form skr;
		for (int s = -1; s < 2; s += 2) {
			skr.cyl({ s * .0202f, -.0080f, -.1450f }, .0088f, .0088f, .0024f, .0006f);
			skr.vrid(vr(Y, PI / 2));
			skr.cyl({ s * .0262f, .0050f, -.0640f }, .0040f, .0040f, .0014f, .0004f);
			skr.vrid(vr(Y, PI / 2));
		}
		skr.op = O_MINUS;
		for (int s = -1; s < 2; s += 2) {
			skr.lada({ s * .0230f, -.0080f, -.1450f }, { .0010f, .0008f, .0074f }, 0);
			skr.lada({ s * .0280f, .0050f, -.0640f }, { .0010f, .0034f, .0006f }, 0);
		}
		m.lagg(del(skr, skr, .0010f, 800, .00007f, M_STAL, BLA, .0004f));
		Form sk; // bakre siktet: låg skåra i skenans början
		const float sy = v.sikt_y;
		sk.k = .002f;
		sk.lada({ 0, sy - .0055f, -.0590f }, { .0100f, .0053f, .0032f }, .0007f);
		sk.op = O_MINUS;
		sk.k = 0;
		sk.lada({ 0, sy + .0004f, -.0590f }, { .0029f, .0036f, .02f }, .0009f);
		m.lagg(del(sk, sk, .0008f, 420, .00005f, M_SVART, ETT, .0003f, .012f));
		fast(m, 0);
		skriv(ut, "hagel_stomme", m);

		Nat p;
		for (int i = 0; i < 3; i++) {
			p.lagg(pipa(v.pipa[i], v.mynning_z, v.bak_z, .0128f, .0112f, .0088f, M_STAL, BLA));
		}
		Form band;
		band.k = .006f;
		for (float z : { -.7480f, -.4300f, -.0980f }) {
			for (int i = 0; i < 3; i++) {
				band.cyl({ v.pipa[i].x, v.pipa[i].y, z }, .0136f, .0136f, z < -.7f ? .0050f : .0110f, .0010f);
			}
		}
		band.lada({ 0, .0235f, -.4200f }, { .0045f, .0050f, .3250f }, .001f);
		band.lada({ 0, .0010f, -.1550f }, { .0085f, .0100f, .0520f }, .004f);
		band.klot({ 0, -.0060f, -.1450f }, { .0100f, .0120f, .0120f });
		Form ihal = band;
		ihal.op = O_MINUS;
		ihal.k = 0;
		for (int i = 0; i < 3; i++) {
			ihal.cyl({ v.pipa[i].x, v.pipa[i].y, -.42f }, .0108f, .0108f, .36f, 0);
		}
		p.lagg(del(ihal, ihal, .0026f, 2600, .00018f, M_STAL, BLA));
		Form sk2; // ventilerad siktskena
		sk2.k = .0015f;
		sk2.lada({ 0, .0570f, -.4100f }, { .0036f, .0014f, .3360f }, .0005f);
		for (int i = 0; i < 12; i++) {
			sk2.lada({ 0, .0530f, -.0900f - i * .0585f }, { .0022f, .0036f, .0060f }, .0006f);
		}
		p.lagg(del(sk2, sk2, .0016f, 1500, .0001f, M_STAL, BLA, .0005f, .012f));
		Form pa; // den röda pärlan
		pa.klot({ 0, sy, -.7450f }, .0030f);
		p.lagg(del(pa, pa, .0005f, 220, .00004f, M_PARLA, { 1, .16f, .06f }, .0003f, .003f));
		Form fot;
		fot.k = .001f;
		fot.cyl({ 0, .0600f, -.7450f }, .0010f, .0010f, .0032f, .0002f);
		fot.vrid(vr(X, PI / 2));
		p.lagg(del(fot, fot, .0005f, 90, .00005f, M_MASSING, ETT, .0003f, .003f));
		Form fr; // framstocken av valnöt
		fr.k = .014f;
		fr.lada({ 0, .0010f, -.3150f }, { .0225f, .0165f, .1250f }, .0130f);
		fr.klot({ 0, .0020f, -.4350f }, { .0200f, .0150f, .0230f });
		fr.lada({ 0, -.0085f, -.2100f }, { .0195f, .0090f, .0330f }, .0080f);
		fr.op = O_MINUS;
		fr.k = .002f;
		fr.cyl({ v.pipa[0].x, v.pipa[0].y, -.32f }, .0120f, .0120f, .20f, 0);
		fr.cyl({ v.pipa[1].x, v.pipa[1].y, -.32f }, .0120f, .0120f, .20f, 0);
		p.lagg(del(fr, fr, .0030f, 2200, .0002f, M_TRA, VAL, .0010f, .03f));
		fast(p, 1);
		skriv(ut, "hagel_pipor", p);
		Form av;
		av.k = .003f;
		av.kon({ 0, -.0080f, -.0400f }, { 0, -.0240f, -.0445f }, .0032f, .0028f);
		av.kon({ 0, -.0240f, -.0445f }, { 0, -.0375f, -.0400f }, .0028f, .0021f);
		Nat a = del(av, av, .0010f, 420, .00007f, M_MASSING, ETT, .0004f, .01f);
		fast(a, 2);
		skriv(ut, "hagel_avtryckare", a);
	}
	klar(1);
	patron(ut, "patron_pistol", .0056f, .0230f, false, { .75f, .52f, .40f });
	patron(ut, "patron_hagel", .0086f, .0560f, true, { .62f, .045f, .035f });
	klar(2);
}

// ================================================================ handskarna

// En hand som håller ett grepp. Höger hand, origo i greppets mitt, -z framåt. Ben 0 handen, 1 pekfingret (roteras runt knogen).
static Nat handske(int slag) { // 0 pistolgrepp, 1 framstock underifrån, 2 öppen vilande med patroner
	Form f;
	f.k = .010f;
	auto finger = [&](V3 a, V3 b, V3 c, V3 d, float r) {
		f.k = .0045f;
		f.kon(a, b, r, r * .95f);
		f.k = .002f;
		f.kon(b, c, r * .95f, r * .90f);
		f.kon(c, d, r * .90f, r * .80f);
	};
	if (slag == 0) {
		f.k = .016f;
		f.klot({ .0215f, -.018f, .0200f }, { .0125f, .036f, .031f }); // handflatans utsida
		f.klot({ .0070f, .0010f, .0400f }, { .0200f, .0200f, .0130f }); // tumgreppet
		f.klot({ .0110f, -.034f, .0430f }, { .0165f, .0300f, .0120f }); // handroten
		f.kon({ .0140f, -.026f, .0440f }, { .0190f, -.040f, .1080f }, .0270f, .0300f); // handleden
		// tummen på vänster sida
		f.k = .012f;
		f.kon({ -.0030f, .0080f, .0350f }, { -.0205f, .0085f, .0120f }, .0125f, .0100f);
		f.k = .003f;
		f.kon({ -.0205f, .0085f, .0120f }, { -.0225f, .0060f, -.0160f }, .0098f, .0082f);
		for (int i = 0; i < 3; i++) { // tre fingrar runt kolven
			const float y = -.0170f - i * .0195f, z = i * .0052f;
			finger({ .0230f, y, .0060f + z }, { .0190f, y - .001f, -.0170f + z }, { -.0060f, y - .0015f, -.0205f + z }, { -.0215f, y - .001f, -.0030f + z }, .0094f - i * .0004f);
		}
		f.ben = 1; // pekfingret till avtryckaren
		finger({ .0225f, .0045f, .0010f }, { .0205f, .0010f, -.0270f }, { .0080f, -.0060f, -.0375f }, { -.0070f, -.0085f, -.0345f }, .0090f);
	} else if (slag == 1) { // vänster hand under framstocken: origo i framgreppet
		f.k = .016f;
		f.klot({ 0, -.0195f, .0060f }, { .0310f, .0115f, .0400f });
		f.klot({ -.0060f, -.0200f, .0400f }, { .0260f, .0135f, .0220f });
		f.kon({ -.0080f, -.0240f, .0480f }, { -.0260f, -.0560f, .1050f }, .0250f, .0300f);
		f.k = .012f; // tummen upp på vänster sida
		f.kon({ -.0230f, -.0150f, .0260f }, { -.0330f, .0030f, .0050f }, .0115f, .0098f);
		f.k = .003f;
		f.kon({ -.0330f, .0030f, .0050f }, { -.0310f, .0170f, -.0150f }, .0096f, .0080f);
		for (int i = 0; i < 4; i++) {
			const float z = -.0330f + i * .0195f;
			finger({ .0200f, -.0190f, z }, { .0340f, -.0075f, z - .002f }, { .0350f, .0120f, z - .003f }, { .0250f, .0225f, z - .003f }, .0093f - std::abs(i - 1) * .0004f);
		}
	} else { // öppen hand som håller tre patroner mellan fingrarna: höger hand, handflatan inåt
		f.k = .016f;
		f.klot({ .0100f, 0, .0150f }, { .0120f, .0400f, .0420f });
		f.kon({ .0100f, -.0050f, .0450f }, { .0140f, -.0100f, .1150f }, .0265f, .0300f);
		f.k = .012f;
		f.kon({ .0020f, .0290f, .0250f }, { -.0150f, .0330f, -.0050f }, .0120f, .0098f);
		f.k = .003f;
		f.kon({ -.0150f, .0330f, -.0050f }, { -.0170f, .0240f, -.0300f }, .0096f, .0080f);
		for (int i = 0; i < 4; i++) {
			const float y = .0270f - i * .0185f, l = i == 3 ? .84f : 1.f;
			finger({ .0100f, y, -.0180f }, { .0060f, y * 1.02f, -.0180f - .034f * l }, { -.0080f, y, -.0180f - .055f * l }, { -.0200f, y, -.0180f - .058f * l }, .0092f - i * .0003f);
		}
	}
	const Form hud = f;
	const V3 led = slag == 0 ? V3{ .0190f, -.040f, .1080f } : (slag == 1 ? V3{ -.0260f, -.0560f, .1050f } : V3{ .0140f, -.0100f, .1150f });
	const V3 fran = slag == 0 ? V3{ .0140f, -.026f, .0440f } : (slag == 1 ? V3{ -.0080f, -.0240f, .0480f } : V3{ .0100f, -.0050f, .0450f });
	const V3 ax = norm(led - fran);
	Nat m = gor(f, f, .0030f, 3600, .0005f, .0014f, .03f, [&](Horn &h) {
		ben(h, hud, .003f);
		const float s = brus3(h.p * 160.f) * .06f;
		satt(h, { .46f + s, .27f + s * .7f, .145f + s * .5f }, M_LADER / 255.f);
	});
	Form mu; // muddens krage och ärmen
	mu.k = .004f;
	const Kv q = fran_till({ 0, 0, 1 }, ax);
	mu.torus(led + ax * -.006f, .0300f, .0052f);
	mu.vrid(q);
	mu.torus(led + ax * .006f, .0315f, .0060f);
	mu.vrid(q);
	Nat b = gor(mu, mu, .0028f, 600, .0007f, .0014f, .02f, [&](Horn &h) { satt(h, { .30f, .16f, .085f }, M_LADER / 255.f); });
	fast(b, 0);
	m.lagg(b);
	// En kort stickad mudd. Ingen arm: den skulle ändå peka åt fel håll, och i det egna rummet syns ens riktiga arm.
	auto bredd = [](float u) { return .0325f + u * .055f; };
	Form ar;
	ar.fn([=](V3 p) {
		const V3 r = p - led;
		const float u = dot(r, ax);
		const V3 s = r - ax * u;
		const float v = std::atan2(s.x, s.y), l = langd(s), R = bredd(u) + .0009f * std::sin(v * 22.f) + .0011f * std::sin(u * 260.f);
		auto snitt = [](float a, float b, float k) { // båda villkoren, med rundad kant
			const float h = std::max(k - std::fabs(a - b), 0.f) / k;
			return std::max(a, b) + h * h * k * .25f;
		};
		const float d = snitt(l - R, std::fabs(u - .029f) - .027f, .009f);
		return snitt(d, -std::max(l - bredd(u) + .0065f, .022f - u), .006f) * .8f; // öppningen bakåt
	}, led + ax * .029f, .060f);
	Nat c = gor(ar, ar, .0034f, 1100, .0006f, .0016f, .03f, [&](Horn &h) {
		const V3 r = h.p - led;
		const float u = dot(r, ax), inne = langd(r - ax * u) < bredd(u) - .0045f && u > .015f ? .30f : 1.f;
		satt(h, { .29f * inne, .31f * inne, .19f * inne }, M_TYG / 255.f);
	});
	fast(c, 0);
	m.lagg(c);
	return m;
}
static void hander(std::ofstream &ut) {
	std::printf("handskarna\n");
	skriv(ut, "hand_grepp", handske(0));
	skriv(ut, "hand_fram", handske(1));
	skriv(ut, "hand_fri", handske(2));
}

// ================================================================ lerduva, tavlor, kastare

static void annat(std::ofstream &ut) {
	std::printf("lerduva, tavlor och kastare\n");
	{
		Nat m;
		const std::vector<std::pair<float, float>> pr = { { .0002f, .0050f }, { .024f, .0050f }, { .028f, .0075f }, { .036f, .0080f }, { .040f, .0050f }, { .047f, .0030f }, { .0530f, -.0040f }, { .0545f, -.0130f }, { .0550f, -.0145f }, { .0535f, -.0150f }, { .0500f, -.0125f }, { .040f, -.0010f }, { .0002f, .0010f } };
		m = svarv(pr, 40, .86f);
		for (Horn &h : m.h) {
			const float r = std::sqrt(h.p.x * h.p.x + h.p.y * h.p.y);
			std::swap(h.p.y, h.p.z), std::swap(h.n.y, h.n.z);
			h.p.x = -h.p.x, h.n.x = -h.n.x;
			satt(h, r < .038f && h.n.y > 0 ? Farg{ .06f, .055f, .055f } : Farg{ .92f, .27f, .03f }, M_HYLSA / 255.f);
			h.c0[3] = (uint8_t)(h.n.y > 0 ? 255 : 130);
		}
		vand(m);
		for (size_t i = 0; i < m.hi.size(); i += 3) {
			std::swap(m.hi[i + 1], m.hi[i + 2]);
		}
		for (Horn &h : m.h) {
			h.n = -h.n;
		}
		skriv(ut, "lerduva", m);
	}
	{ // skärva
		Form f;
		f.op = O_PLUS;
		f.poly({ { 0, -.004f, -.020f }, { 0, .003f, -.022f }, { 0, .004f, .006f }, { 0, -.002f, .017f }, { 0, -.007f, .010f } }, .011f, .001f);
		skriv(ut, "skarva", del(f, f, .003f, 60, .0008f, M_HYLSA, { .92f, .27f, .03f }));
	}
	{ // måltavla: en rund skiva av plank med järnring. Radie 1, tjocklek i riktning z, framsidan mot +z
		Nat m = svarv({ { .0002f, .045f }, { .30f, .045f }, { .62f, .045f }, { .905f, .045f }, { .905f, .052f }, { .93f, .062f }, { .985f, .062f }, { 1.f, .045f }, { 1.f, -.045f }, { .97f, -.055f }, { .0002f, -.055f } }, 56, .9f);
		for (Horn &h : m.h) {
			const float r = std::sqrt(h.p.x * h.p.x + h.p.y * h.p.y);
			h.u = h.p.x * .5f + .5f, h.v = .5f - h.p.y * .5f;
			satt(h, { 1, 1, 1 }, (r > .901f ? M_STAL : M_TRA) / 255.f);
		}
		vand(m);
		skriv(ut, "tavla_rund", m);
	}
	{ // skylt: bräda med fasade kanter, 1 x 1 i xy (skalas), framsidan mot +z
		Nat m;
		const float t = .5f;
		auto yta = [&](V3 a, V3 b, V3 c, V3 d, V3 n, bool fram) {
			const uint32_t o = (uint32_t)m.h.size();
			for (const V3 &p : { a, b, c, d }) {
				Horn h;
				h.p = p, h.n = n, h.u = p.x + .5f, h.v = .5f - p.y;
				h.c0[2] = 255, h.c0[3] = (uint8_t)(fram ? 255 : 150);
				satt(h, { 1, 1, 1 }, M_TRA / 255.f);
				m.h.push_back(h);
			}
			m.hi.insert(m.hi.end(), { o, o + 2, o + 1, o, o + 3, o + 2 });
		};
		yta({ -t, -t, .5f }, { t, -t, .5f }, { t, t, .5f }, { -t, t, .5f }, Z, true);
		yta({ t, -t, -.5f }, { -t, -t, -.5f }, { -t, t, -.5f }, { t, t, -.5f }, -Z, false);
		yta({ -t, t, .5f }, { t, t, .5f }, { t, t, -.5f }, { -t, t, -.5f }, Y, true);
		yta({ -t, -t, -.5f }, { t, -t, -.5f }, { t, -t, .5f }, { -t, -t, .5f }, -Y, false);
		yta({ t, -t, .5f }, { t, -t, -.5f }, { t, t, -.5f }, { t, t, .5f }, X, false);
		yta({ -t, -t, -.5f }, { -t, -t, .5f }, { -t, t, .5f }, { -t, t, -.5f }, -X, false);
		skriv(ut, "skylt", m);
	}
	{ // stolpe: rund, lite skev, 1 m hög
		Nat m = svarv({ { .055f, 0 }, { .053f, .3f }, { .050f, .7f }, { .048f, .975f }, { .040f, 1.f }, { .0002f, 1.004f } }, 14, .7f);
		for (Horn &h : m.h) {
			const float z = h.p.z;
			h.p = { h.p.x + .006f * std::sin(z * 4.f), z, h.p.y };
			h.n = { h.n.x, h.n.z, h.n.y };
			satt(h, { .75f, .72f, .68f }, M_TRA / 255.f);
			h.c0[3] = (uint8_t)(120 + 135 * mjuk(0.f, .25f, z));
		}
		skriv(ut, "stolpe", m);
	}
	{ // duvkastaren: ett litet skjul av plåt med arm
		Form f;
		f.k = .01f;
		f.lada({ 0, .16f, 0 }, { .22f, .16f, .20f }, .02f);
		f.op = O_MINUS;
		f.k = .004f;
		f.lada({ 0, .24f, -.20f }, { .16f, .055f, .12f }, .01f);
		Nat m = del(f, f, .014f, 700, .001f, M_EMALJ, { .10f, .16f, .09f }, .004f, .2f);
		Form a;
		a.k = .01f;
		a.cyl({ 0, .20f, -.06f }, .035f, .035f, .02f, .004f);
		a.vrid(vr(X, PI / 2));
		a.kon({ 0, .225f, -.06f }, { .10f, .225f, -.20f }, .012f, .008f);
		m.lagg(del(a, a, .006f, 400, .0006f, M_STAL, { .8f, .8f, .8f }));
		skriv(ut, "kastare", m);
	}
}

static V3 grundfarg(const Horn &h) { // ungefärlig färg för förhandsbilden
	const V3 c{ h.c1[0] / 255.f, h.c1[1] / 255.f, h.c1[2] / 255.f };
	static const V3 M[19] = { { .30f, .32f, .36f }, { .72f, .50f, .20f }, { .34f, .17f, .08f }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { .04f, .04f, .045f }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { .66f, .46f, .20f }, { .01f, .01f, .01f }, { .6f, .6f, .6f },
		{ .62f, .61f, .58f }, { .34f, .17f, .08f }, { .40f, .36f, .34f }, { .05f, .05f, .05f }, { .42f, .35f, .24f } };
	const int mat = std::min<int>(h.c1[3], 18);
	if (mat == M_RUTIG) { // färgen bär avstånden till rutans kanter
		const bool inne = std::min(c.x, std::min(c.y, c.z)) > .5f;
		return M[mat] * (inne ? .55f : 1.f);
	}
	const V3 m = M[mat];
	return { c.x * m.x, c.y * m.y, c.z * m.z };
}

int main(int n, char **a) {
	if (n < 2) {
		std::printf("se filens början\n");
		return 1;
	}
	std::ofstream ut(a[1], std::ios::binary);
	std::map<std::string, bool> v;
	for (int i = 2; i < n; i++) {
		v[a[i]] = true;
	}
	auto vill = [&](const char *s) { return v.empty() || v.count(s); };
	const std::string bas = a[1];
	auto bild = [&](const char *namn, V3 mitt, float bredd, const std::vector<std::pair<float, float>> &h, int S, std::function<V3(const Horn &)> f) { visa((bas + "_" + namn + ".ppm").c_str(), mitt, bredd, h, S, f); };
	auto tom = [] { visning() = Nat(); };
	if (vill("vapen")) {
		vapen(ut, [&](int k) {
			if (k == 0) {
				bild("pistol", { 0, .0f, -.075f }, .30f, { { PI / 2, .12f }, { -.35f, .25f }, { PI - .6f, .2f } }, 640, grundfarg);
			} else if (k == 1) {
				bild("gevar", { 0, .0f, -.22f }, 1.15f, { { PI / 2, .08f }, { -.7f, .3f }, { 0, .06f } }, 640, grundfarg);
				bild("lada", { 0, .0f, -.02f }, .44f, { { PI / 2, .08f }, { -.5f, .4f }, { PI - .6f, .2f } }, 640, grundfarg);
			} else {
				bild("patron", { 0, 0, -.03f }, .09f, { { PI / 2, .1f }, { .5f, .3f }, { PI - .6f, .2f } }, 400, grundfarg);
			}
			tom();
		});
	}
	tom();
	if (vill("jakt")) {
		jaktvapnen(ut, [&](int k) {
			const std::string namn = k == 0 ? "bock" : (k == 1 ? "sida" : "auto");
			bild(namn.c_str(), { 0, .0f, -.25f }, 1.25f, { { PI / 2, .06f }, { -PI / 2, .10f }, { -.7f, .3f } }, 720, grundfarg);
			bild((namn + "_nara").c_str(), { 0, .0f, -.04f }, .42f, { { PI / 2, .08f }, { -.5f, .4f }, { PI - .6f, .2f } }, 720, grundfarg);
			tom();
		});
	}
	tom();
	if (vill("hand")) {
		hander(ut);
		bild("hand", { 0, -.02f, .05f }, .34f, { { PI / 2, .1f }, { -.6f, .3f }, { -PI / 2, .1f } }, 560, grundfarg);
	}
	tom();
	if (vill("annat")) {
		annat(ut);
	}
	return 0;
}
