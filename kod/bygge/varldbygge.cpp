// Vingslag – bygger våtmarken: himlens kupol, mark, vatten, brygga, genomsiktens öppning och var varje strå och träd står.
//
//   varldbygge <rutor.txt> <utfil.dat>
//
// rutor.txt: växtbildernas namn och mått i meter, i samma ordning som shadern får dem.
// Nät skrivs som i form.h. Plantering skrivs som: namn (32 byte), antal, 0xFFFFFFFF, sedan 20 flyttal per planta (Godots MultiMesh).
#include "../src/mark.h"
#include "form.h"
#include <map>
#include <sstream>

using namespace form;

struct Ruta {
	std::string namn;
	float b, h, xo, yo; // bredd, höjd, mitt i sidled, överkantens höjd
};
struct Planta {
	float r; // avstånd, för ordningen
	float v[20];
};

static void skriv_inst(std::ofstream &f, const std::string &namn, const std::vector<Planta> &p) {
	char n[32] = {};
	std::strncpy(n, namn.c_str(), 31);
	const uint32_t a[2] = { (uint32_t)p.size(), 0xFFFFFFFFu };
	f.write(n, 32);
	f.write((const char *)a, 8);
	for (const Planta &q : p) {
		f.write((const char *)q.v, 80);
	}
	std::printf("  %-10s %zu plantor\n", namn.c_str(), p.size());
}
static Planta planta(V3 p, float vrid, float b, float h, float spegel, int ruta, float fas, float ton, float styv) {
	Planta q;
	q.r = std::sqrt(p.x * p.x + p.z * p.z);
	const float c = std::cos(vrid), s = std::sin(vrid);
	const float m[12] = { c * b * spegel, 0, s * b, p.x, 0, h, 0, p.y, -s * b * spegel, 0, c * b, p.z };
	std::memcpy(q.v, m, sizeof m);
	q.v[12] = ton, q.v[13] = ton, q.v[14] = ton, q.v[15] = 1;
	q.v[16] = (float)ruta, q.v[17] = fas, q.v[18] = styv, q.v[19] = h;
	return q;
}
static void farg(Horn &h, float r, float g, float b, float a, float ao) {
	h.c1[0] = (uint8_t)(klamp(r, 0.f, 1.f) * 255.f + .5f), h.c1[1] = (uint8_t)(klamp(g, 0.f, 1.f) * 255.f + .5f), h.c1[2] = (uint8_t)(klamp(b, 0.f, 1.f) * 255.f + .5f), h.c1[3] = (uint8_t)(klamp(a, 0.f, 1.f) * 255.f + .5f);
	h.c0[3] = (uint8_t)(klamp(ao, 0.f, 1.f) * 255.f + .5f);
}

static void himmel(std::ofstream &ut) { // kupolens radie är avståndet till skogsbrynet, så att den rör sig rätt när man lutar sig
	Nat m;
	constexpr int NA = 128, NE = 26;
	for (int j = 0; j <= NE; j++) {
		const float t = j / (float)NE, el = (-3.8672f + 93.8672f * std::pow(t, 1.6f)) * PI / 180;
		for (int i = 0; i <= NA; i++) {
			const float az = (i / (float)NA - .5f) * 2 * PI;
			Horn h;
			h.n = { std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el) };
			h.p = V3{ 0, 1.58f, 0 } + h.n * 88.f;
			h.u = i / (float)NA;
			h.v = (2048.f - el * 180 / PI * (8192.f / 360.f)) / 2136.f;
			m.h.push_back(h);
		}
	}
	for (int j = 0; j < NE; j++) {
		for (int i = 0; i < NA; i++) {
			const uint32_t q = (uint32_t)(j * (NA + 1) + i), r = q + NA + 1;
			m.hi.insert(m.hi.end(), { q, r, q + 1, q + 1, r, r + 1 });
		}
	}
	skriv(ut, "himmel", m);
}

static float bryggskugga(V3 p) { // mörkt under och intill bryggan
	const float dx = std::max(std::fabs(p.x) - BRYGGA_X, 0.f), dz = std::max(std::max(BRYGGA_FRAM - p.z, p.z - BRYGGA_BAK), 0.f);
	return bland(.16f, 1.f, mjuk(-.02f, .55f, std::sqrt(dx * dx + dz * dz)));
}

static void mark(std::ofstream &ut) {
	Nat m;
	constexpr int NA = 176, NR = 58;
	std::vector<int> nr((size_t)(NA + 1) * (NR + 1), -1);
	for (int j = 0; j <= NR; j++) {
		const float r = .5f * std::pow(56.f / .5f, j / (float)NR);
		for (int i = 0; i <= NA; i++) {
			const float az = (i / (float)NA - .5f) * 2 * PI, x = std::sin(az) * r, z = -std::cos(az) * r;
			Horn h;
			h.p = { x, markhojd(x, z), z };
			const float e = std::max(.05f, r * .02f);
			h.n = norm(V3{ markhojd(x - e, z) - markhojd(x + e, z), 2 * e, markhojd(x, z - e) - markhojd(x, z + e) });
			h.u = x, h.v = z;
			const float bl = 1.f - mjuk(VATTEN_Y + .02f, VATTEN_Y + .20f, h.p.y); // blött nära vattnet
			const float stig = 1.f - mjuk(.25f, .62f, std::fabs(x - brus1(z * .5f) * .25f)) * 1.f; // upptrampad stig från bryggan ner till vattnet
			const float lera = std::max(bl, z < -.9f && z > strand_z(x) ? stig * .85f : 0.f);
			farg(h, lera, .5f + .5f * brus1(x * .7f + z * .9f), bl, 1, bryggskugga(h.p));
			nr[(size_t)(j * (NA + 1) + i)] = (int)m.h.size();
			m.h.push_back(h);
		}
	}
	for (int j = 0; j < NR; j++) {
		for (int i = 0; i < NA; i++) {
			const int q[4] = { nr[(size_t)(j * (NA + 1) + i)], nr[(size_t)(j * (NA + 1) + i + 1)], nr[(size_t)((j + 1) * (NA + 1) + i)], nr[(size_t)((j + 1) * (NA + 1) + i + 1)] };
			float hog = -9;
			for (int k : q) {
				hog = std::max(hog, m.h[(size_t)k].p.y);
			}
			if (hog < VATTEN_Y - .02f) { // helt under vattnet
				continue;
			}
			m.hi.insert(m.hi.end(), { (uint32_t)q[0], (uint32_t)q[2], (uint32_t)q[1], (uint32_t)q[1], (uint32_t)q[2], (uint32_t)q[3] });
		}
	}
	std::printf("  marken %zu trianglar\n", m.hi.size() / 3);
	skriv(ut, "mark", m);
}

static void vatten(std::ofstream &ut) {
	Nat m;
	constexpr int NA = 120, NR = 40;
	for (int j = 0; j <= NR; j++) {
		const float r = 6.f * std::pow(97.f / 6.f, j / (float)NR);
		for (int i = 0; i <= NA; i++) {
			const float az = (i / (float)NA - .5f) * 2 * 1.75f, x = std::sin(az) * r, z = -std::cos(az) * r;
			Horn h;
			h.p = { x, VATTEN_Y, z };
			h.n = { 0, 1, 0 };
			h.u = x, h.v = z;
			const float dj = VATTEN_Y - markhojd(x, z);
			farg(h, klamp(dj / 1.2f, 0.f, 1.f), vasstathet(x, z), klamp(dj * 6.f, 0.f, 1.f), 1, 1);
			m.h.push_back(h);
		}
	}
	for (int j = 0; j < NR; j++) {
		for (int i = 0; i < NA; i++) {
			const uint32_t q = (uint32_t)(j * (NA + 1) + i), r = q + NA + 1;
			bool blott = false;
			for (uint32_t k : { q, q + 1, r, r + 1 }) {
				blott |= markhojd(m.h[k].p.x, m.h[k].p.z) < VATTEN_Y + .02f;
			}
			if (blott) {
				m.hi.insert(m.hi.end(), { q, r, q + 1, q + 1, r, r + 1 });
			}
		}
	}
	std::printf("  vattnet %zu trianglar\n", m.hi.size() / 3);
	skriv(ut, "vatten", m);
}

// En bräda: låda med fasade kanter. Kartan i meter, längs med ådringen.
static void brada(Nat &m, V3 c, V3 halva, Kv q, float uo, float vo, float ton, std::function<float(V3)> skugga, int delar = 1) {
	const float f = std::min(.0045f, std::min(halva.y, halva.z) * .5f);
	// längs x: tvärsnittet i (y, z) som en åttahörning
	const float Y0 = halva.y, Z0 = halva.z;
	const float pr[9][2] = { { Y0, -Z0 + f }, { Y0, Z0 - f }, { Y0 - f, Z0 }, { -Y0 + f, Z0 }, { -Y0, Z0 - f }, { -Y0, -Z0 + f }, { -Y0 + f, -Z0 }, { Y0 - f, -Z0 }, { Y0, -Z0 + f } };
	float v = vo;
	for (int k = 0; k < 8; k++) {
		const V3 n = norm(V3{ 0, pr[k + 1][1] - pr[k][1], pr[k][0] - pr[k + 1][0] });
		const float l = std::hypot(pr[k + 1][0] - pr[k][0], pr[k + 1][1] - pr[k][1]);
		const uint32_t o = (uint32_t)m.h.size();
		for (int i = 0; i <= delar; i++) {
			const float x = bland(-halva.x, halva.x, i / (float)delar);
			for (int j = 0; j < 2; j++) {
				Horn h;
				h.p = c + rot(q, V3{ x, pr[k + j][0], pr[k + j][1] });
				h.n = rot(q, n);
				h.u = uo + x, h.v = v + l * j;
				farg(h, ton, ton, ton, 0, skugga ? skugga(h.p) * (n.y < -.5f ? .4f : (std::fabs(n.y) < .3f ? .55f : 1.f)) : 1.f);
				m.h.push_back(h);
			}
		}
		for (int i = 0; i < delar; i++) {
			const uint32_t a = o + (uint32_t)i * 2;
			m.hi.insert(m.hi.end(), { a, a + 2, a + 1, a + 1, a + 2, a + 3 });
		}
		v += l;
	}
	for (int s = -1; s < 2; s += 2) { // ändträ
		const uint32_t o = (uint32_t)m.h.size();
		for (int k = 0; k < 8; k++) {
			Horn h;
			h.p = c + rot(q, V3{ s * halva.x, pr[k][0], pr[k][1] });
			h.n = rot(q, V3{ (float)s, 0, 0 });
			h.u = uo + pr[k][1], h.v = vo + pr[k][0];
			farg(h, ton * .8f, ton * .8f, ton * .8f, 0, .7f);
			m.h.push_back(h);
		}
		for (uint32_t k = 1; k < 7; k++) {
			if (s > 0) {
				m.hi.insert(m.hi.end(), { o, o + k + 1, o + k });
			} else {
				m.hi.insert(m.hi.end(), { o, o + k, o + k + 1 });
			}
		}
	}
}

static void brygga(std::ofstream &ut) { // stommen, stolparna och en låda. Själva golvet kommer från Poly Haven (se bygg_varld.py)
	Nat m;
	auto sk = [](V3 p) { return bland(.35f, 1.f, mjuk(-.30f, -.02f, p.y)); };
	for (float z : { BRYGGA_FRAM + .03f, .2f, BRYGGA_BAK - .03f }) {
		brada(m, { 0, -.105f, z }, { BRYGGA_X - .02f, .062f, .030f }, {}, z * 3, z, .72f, sk, 6);
	}
	for (int s = -1; s < 2; s += 2) {
		brada(m, { s * (BRYGGA_X - .03f), -.105f, .2f }, { 1.33f, .062f, .026f }, axelvinkel({ 0, 1, 0 }, PI / 2), s * 2.f, 1.3f, .70f, sk, 6);
	}
	skriv(ut, "brygga", m);
	Nat l; // öppen patronlåda vid sidan om
	const V3 c{ 1.28f, .125f, .30f };
	const Kv q = axelvinkel({ 0, 1, 0 }, .22f);
	auto sk2 = [=](V3 p) { return bland(.45f, 1.f, mjuk(-.01f, .16f, p.y)); };
	for (int s = -1; s < 2; s += 2) {
		for (int k = 0; k < 2; k++) {
			brada(l, c + rot(q, V3{ 0, -.062f + k * .122f, s * .165f }), { .26f, .058f, .009f }, q, k * 1.7f + s, k * .31f, .92f - k * .06f, sk2);
			brada(l, c + rot(q, V3{ s * .251f, -.062f + k * .122f, 0 }), { .156f, .058f, .009f }, mul(q, axelvinkel({ 0, 1, 0 }, PI / 2)), k * 2.1f + s * 3, k * .17f, .88f, sk2);
		}
	}
	brada(l, c + V3{ 0, -.112f, 0 }, { .25f, .008f, .155f }, q, 0, 0, .55f, [](V3) { return .45f; });
	skriv(ut, "lada", l);
}

static void oppning(std::ofstream &ut) { // genomsikten: väggen ligger i z = 0, rummet åt +z
	constexpr float B = 1.70f, Y0 = .35f, Y1 = 2.40f, L = 60.f;
	{ // masken: en stor låda runt spelaren med ett hål
		Nat m;
		auto q4 = [&](V3 a, V3 b, V3 c, V3 d) {
			const uint32_t o = (uint32_t)m.h.size();
			for (const V3 &p : { a, b, c, d }) {
				Horn h;
				h.p = p, h.n = { 0, 0, 1 };
				m.h.push_back(h);
			}
			m.hi.insert(m.hi.end(), { o, o + 1, o + 2, o, o + 2, o + 3 });
		};
		const float yb = -30, yt = 40;
		q4({ -L, yb, 0 }, { -B, yb, 0 }, { -B, yt, 0 }, { -L, yt, 0 });
		q4({ B, yb, 0 }, { L, yb, 0 }, { L, yt, 0 }, { B, yt, 0 });
		q4({ -B, yb, 0 }, { B, yb, 0 }, { B, Y0, 0 }, { -B, Y0, 0 });
		q4({ -B, Y1, 0 }, { B, Y1, 0 }, { B, yt, 0 }, { -B, yt, 0 });
		q4({ -L, yb, 0 }, { -L, yb, L }, { -L, yt, L }, { -L, yt, 0 });
		q4({ L, yb, 0 }, { L, yb, L }, { L, yt, L }, { L, yt, 0 });
		q4({ -L, yb, L }, { L, yb, L }, { L, yt, L }, { -L, yt, L });
		q4({ -L, yt, 0 }, { L, yt, 0 }, { L, yt, L }, { -L, yt, L });
		q4({ -L, yb, 0 }, { L, yb, 0 }, { L, yb, L }, { -L, yb, L });
		skriv(ut, "mask", m);
	}
	Nat m; // karmen: grova plank och en bänk att vila armen på
	auto sk = [](V3) { return 1.f; };
	const Kv up = axelvinkel({ 0, 0, 1 }, PI / 2);
	for (int s = -1; s < 2; s += 2) {
		brada(m, { s * (B + .055f), (Y0 + Y1) * .5f, .035f }, { (Y1 - Y0) * .5f + .12f, .060f, .040f }, up, s * 1.7f, .2f, .85f, sk);
		brada(m, { s * (B + .010f), (Y0 + Y1) * .5f, -.10f }, { (Y1 - Y0) * .5f, .012f, .11f }, up, s * 2.9f, .7f, .55f, sk); // smygen utåt
	}
	brada(m, { 0, Y1 + .055f, .040f }, { B + .16f, .060f, .046f }, {}, .4f, .35f, .90f, sk);
	brada(m, { 0, Y1 + .008f, -.10f }, { B, .010f, .11f }, {}, 1.4f, .85f, .40f, sk);
	brada(m, { 0, Y0 - .022f, .035f }, { B + .16f, .022f, .110f }, {}, 2.4f, .55f, 1.f, sk);
	brada(m, { 0, Y0 - .090f, .030f }, { B + .10f, .045f, .022f }, {}, 3.4f, .15f, .75f, sk);
	brada(m, { 0, Y0 - .012f, -.13f }, { B, .010f, .09f }, {}, 4.4f, .95f, .80f, sk);
	skriv(ut, "karm", m);
}

static void kort(std::ofstream &ut) {
	Nat m; // ett kort att rita växter på: bredd 1, höjd 1, fyra delar uppåt
	for (int j = 0; j <= 4; j++) {
		for (int i = 0; i < 2; i++) {
			Horn h;
			h.p = { i - .5f, j * .25f, 0 };
			h.n = { 0, 0, 1 };
			h.u = (float)i, h.v = 1 - j * .25f;
			m.h.push_back(h);
		}
	}
	for (uint32_t j = 0; j < 4; j++) {
		const uint32_t q = j * 2;
		m.hi.insert(m.hi.end(), { q, q + 1, q + 2, q + 1, q + 3, q + 2 });
	}
	skriv(ut, "kort", m);
	Slump s;
	s.s = 99;
	for (int k = 0; k < 3; k++) { // tuvor av riktiga strån, för det som är nära
		Nat t;
		const int n = k == 2 ? 11 : 15;
		for (int i = 0; i < n; i++) {
			const float v = s.f() * 2 * PI, r = .012f + .075f * std::sqrt(s.f()), H = (k == 2 ? .30f : .17f) * (.6f + .6f * s.f()), lut = .10f + .55f * s.f(), br = .0042f + .0030f * s.f(), ton = .75f + .4f * s.f();
			const float vv = v + (s.f() - .5f) * 1.6f, torr = s.f() < .16f ? 1.f : 0.f;
			const V3 bas{ std::cos(v) * r, -.01f, std::sin(v) * r }, ut_{ std::cos(vv), 0, std::sin(vv) }, sida{ -ut_.z, 0, ut_.x };
			const uint32_t o = (uint32_t)t.h.size();
			for (int j = 0; j <= 3; j++) {
				const float u = j / 3.f;
				const V3 p = bas + V3{ 0, H * u * (1 - .18f * lut * u), 0 } + ut_ * (H * lut * u * u);
				const V3 nn = norm(V3{ ut_.x * -.35f, 1.f, ut_.z * -.35f } * .8f + V3{ 0, .5f, 0 });
				for (int e = 0; e < (j == 3 ? 1 : 2); e++) {
					Horn h;
					h.p = p + sida * ((j == 3 ? 0.f : (e ? .5f : -.5f)) * br * (1 - u * .55f));
					h.n = norm(nn + sida * (e ? .4f : -.4f));
					h.u = (float)e, h.v = u;
					farg(h, ton * .8f, torr, 0, u, bland(.35f, 1.f, mjuk(0.f, .55f, u)));
					t.h.push_back(h);
				}
			}
			t.hi.insert(t.hi.end(), { o, o + 1, o + 2, o + 1, o + 3, o + 2, o + 2, o + 3, o + 4, o + 3, o + 5, o + 4, o + 4, o + 5, o + 6 });
		}
		skriv(ut, "tuva_" + std::to_string(k), t);
	}
}

static void plantera(std::ofstream &ut, const std::vector<Ruta> &R) {
	auto nr = [&](const std::string &n) {
		for (size_t i = 0; i < R.size(); i++) {
			if (R[i].namn == n) {
				return (int)i;
			}
		}
		std::fprintf(stderr, "saknar växten %s\n", n.c_str());
		std::exit(2);
	};
	Slump s;
	s.s = 2024;
	std::vector<Planta> alla, spegel;
	const int V[4] = { nr("vass_0"), nr("vass_1"), nr("vass_2"), nr("vass_3") }, G[3] = { nr("gras_0"), nr("gras_1"), nr("gras_2") };
	// vassen
	for (int k = 0; k < 60000; k++) {
		const float x = (s.f() * 2 - 1) * 46.f, z = -5.f - s.f() * 58.f, r = std::sqrt(x * x + z * z);
		const float t = vasstathet(x, z);
		if (r > 66 || s.f() > t * t * bland(.155f, .040f, mjuk(10.f, 55.f, r))) {
			continue;
		}
		const bool kant = t < .8f;
		const int v = kant && s.f() < .5f ? 2 + (int)(s.f() * 2) : (int)(s.f() * 3.99f);
		const float hj = vasshojd(x, z), sk = bland(1.f, 1.25f, mjuk(20.f, 60.f, r)) * (.78f + .34f * s.f()) * (kant ? .86f : 1.f) * hj;
		if (hj < .62f && s.f() < .22f) { // glipor mitt fram
			continue;
		}
		const float y = std::max(markhojd(x, z), VATTEN_Y - .30f);
		const Planta p = planta({ x, y, z }, std::atan2(-x, -z) + (s.f() - .5f) * .7f, sk * (1 + .15f * s.f()), sk, s.f() < .5f ? -1.f : 1.f, V[v], s.f(), .78f + .34f * s.f(), 1.f);
		alla.push_back(p);
		if (markhojd(x, z) < VATTEN_Y + .05f) { // syns i vattnet
			Planta q = p;
			q.v[7] = 2 * VATTEN_Y - q.v[7];
			q.v[5] = -q.v[5];
			spegel.push_back(q);
		}
	}
	// gräs på ängen: tätast nära, glesare och större längre bort
	constexpr float GRAS_R = 46.f, GRAS_T = 3.2f; // högst så många kort per kvadratmeter
	for (int k = 0; k < (int)(PI * GRAS_R * GRAS_R * GRAS_T); k++) {
		const float r = std::sqrt(s.f()) * GRAS_R, az = (s.f() * 2 - 1) * PI, x = std::sin(az) * r, z = -std::cos(az) * r;
		const float ut_ = strand_z(x) - z, tat = r < 7 ? bland(1.2f, 2.5f, mjuk(2.4f, 4.6f, r)) : bland(2.5f, .95f, mjuk(7.f, 15.f, r)) * bland(1.f, .32f, mjuk(15.f, 40.f, r));
		if (ut_ > .35f || vasstathet(x, z) > .55f || s.f() > tat / GRAS_T || std::max(std::fabs(x) - BRYGGA_X, std::max(BRYGGA_FRAM - z, z - BRYGGA_BAK)) < .75f) {
			continue;
		}
		const float stig = std::fabs(x - brus1(z * .5f) * .25f);
		if (z < 0 && stig < .55f) {
			continue;
		}
		const float klump = brus1(x * .35f + 1.f) + brus1(z * .41f - x * .1f);
		const int g = (klump > .35f && r > 4.5f) || ut_ > -1.6f ? 1 : (s.f() < (r < 5 ? .25f : .6f) ? 0 : 2);
		const float sk = (.75f + .5f * s.f()) * bland(.62f, 1.f, mjuk(2.5f, 7.f, r)) * bland(1.f, 1.8f, mjuk(10.f, 45.f, r)) * (ut_ > -1.8f ? 1.2f : 1.f);
		alla.push_back(planta({ x, markhojd(x, z) - .03f, z }, std::atan2(-x, -z) + (s.f() - .5f) * .8f, sk * 1.15f, sk, s.f() < .5f ? -1.f : 1.f, G[g], s.f(), .74f + .4f * s.f(), .45f));
	}
	// buskar och ormbunkar i kanterna
	const int B = nr("buske_1"), O = nr("ormbunke");
	for (int k = 0; k < 90; k++) {
		const float r = 9.f + s.f() * 26.f, az = (s.f() < .5f ? -1.f : 1.f) * (1.25f + 1.8f * s.f()), x = std::sin(az) * r, z = -std::cos(az) * r;
		if (strand_z(x) - z > -.8f) {
			continue;
		}
		const bool o = s.f() < .4f;
		const float sk = o ? .8f + .5f * s.f() : .8f + .8f * s.f();
		alla.push_back(planta({ x, markhojd(x, z) - .04f, z }, std::atan2(-x, -z) + (s.f() - .5f) * .5f, sk, sk, s.f() < .5f ? -1.f : 1.f, o ? O : B, s.f(), .85f + .25f * s.f(), .35f));
	}
	// träd mellan ängen och skogsbrynet. Varje bild är ljussatt för sitt håll, så de spegelvänds aldrig
	struct T {
		const char *namn;
		float az, sprid, skala;
		int antal;
	};
	for (const T &t : { T{ "bjork_0", -72, 26, 1.f, 5 }, T{ "bjork_1", 80, 26, 1.f, 5 }, T{ "unggran_0", -100, 28, 1.1f, 5 }, T{ "unggran_1", 95, 28, 1.2f, 5 }, T{ "gran_2", 150, 30, 1.f, 5 }, T{ "tall_1", -150, 30, 1.1f, 4 },
				 T{ "bjork_2", 180, 34, 1.f, 5 }, T{ "unggran_2", 180, 50, 1.f, 6 }, T{ "lovtrad_1", 120, 26, 1.2f, 3 } }) {
		for (int i = 0; i < t.antal; i++) {
			const float az = (t.az + (s.f() * 2 - 1) * t.sprid) * PI / 180, r = 29.f + 15.f * s.f(), x = std::sin(az) * r, z = -std::cos(az) * r;
			if (strand_z(x) - z > -3.f) {
				continue;
			}
			const float sk = t.skala * (.75f + .40f * s.f());
			alla.push_back(planta({ x, markhojd(x, z) - .08f, z }, std::atan2(-x, -z), sk, sk, 1.f, nr(t.namn), s.f(), .9f + .2f * s.f(), .08f));
		}
	}
	auto bort = [](const Planta &a, const Planta &b) { return a.r > b.r; }; // längst bort först: spelaren står stilla, så ordningen stämmer alltid
	std::sort(alla.begin(), alla.end(), bort);
	std::sort(spegel.begin(), spegel.end(), bort);
	skriv_inst(ut, "vaxter", alla);
	skriv_inst(ut, "vaxtspegel", spegel);
	// tuvorna närmast, riktiga strån
	std::vector<Planta> tu[3];
	for (int k = 0; k < 11500; k++) {
		const float r = std::sqrt(s.f()) * 6.4f, az = s.f() * 2 * PI, x = std::sin(az) * r, z = -std::cos(az) * r;
		const float ux = std::fabs(x) - BRYGGA_X, uz = std::max(BRYGGA_FRAM - z, z - BRYGGA_BAK);
		if (std::max(ux, uz) < .06f || strand_z(x) - z > -.25f || s.f() > bland(.27f, .045f, mjuk(2.2f, 6.4f, r))) {
			continue;
		}
		const float stig = std::fabs(x - brus1(z * .5f) * .25f);
		if (z < 0 && s.f() > mjuk(.15f, .75f, stig)) {
			continue;
		}
		const float klump = brus1(x * .9f + 2.f) + brus1(z * 1.1f + x * .3f);
		const int sort = klump > .45f ? 2 : (s.f() < .5f ? 0 : 1);
		const float sk = bland(1.f, 1.5f, mjuk(2.f, 6.f, r)) * (.75f + .55f * s.f());
		Planta p = planta({ x, markhojd(x, z), z }, s.f() * 2 * PI, sk, sk * (.85f + .4f * s.f()), 1.f, 0, s.f(), .75f + .4f * s.f(), 1.f);
		p.v[19] = bryggskugga({ x, 0, z });
		tu[sort].push_back(p);
	}
	for (int k = 0; k < 3; k++) {
		skriv_inst(ut, "tuvor_" + std::to_string(k), tu[k]);
	}
}

int main(int n, char **a) {
	if (n < 3) {
		std::printf("se filens början\n");
		return 1;
	}
	std::vector<Ruta> R;
	std::ifstream f(a[1]);
	std::string rad;
	while (std::getline(f, rad)) {
		std::istringstream r(rad);
		Ruta q;
		r >> q.namn >> q.b >> q.h >> q.xo >> q.yo;
		R.push_back(q);
	}
	std::ofstream ut(a[2], std::ios::binary);
	himmel(ut);
	mark(ut);
	vatten(ut);
	brygga(ut);
	oppning(ut);
	kort(ut);
	plantera(ut, R);
	return 0;
}
