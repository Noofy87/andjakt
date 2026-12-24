// Vingslag – bygger hunden Skvätt: kroppen, pälsen strå för strå, hårkorten, ögonen, munnen och halsduken.
//
//   skvatt <utmapp> [form]     form = bara kroppen, utan päls, som snabb förhandsbild
#include "hundform.h"
#include <map>

using namespace hundform;

enum { K_BAL, K_FV, K_FH, K_BV, K_BH, K_SVANS, K_STUSS, K_HUVUD, K_OVU, K_OVI, K_OHU, K_OHI, K_HAKA, K_GAP, K_ANTAL };
constexpr int AB = 2048, AH = 2720; // hela kartan

static const V3 SN = norm(V3{ 0, .447f, -.894f }), SC{ 0, .615f, -.305f };
static float snitt(V3 p) { return dot(p - SC, SN); } // över noll = huvudet

static Form g_hel, g_allt; // kropp och huvud ihop, och med öron och haka
static Form g_ora[2], g_haka;

// ---------------------------------------------------------------- kartorna

static Axel A_bal, A_ben[4], A_svans, A_huvud, A_haka;
static std::vector<V3> g_profil; // huvudet: (längs, avstånd, bågländ)

static float profil(float s, float r) { // var på huvudets profil punkten ligger, räknat från nostippen
	float b = 1e9f, ut = 0;
	for (size_t i = 1; i < g_profil.size(); i++) {
		const V3 &a = g_profil[i - 1], &c = g_profil[i];
		const float dx = c.x - a.x, dy = c.y - a.y, l2 = dx * dx + dy * dy, l = std::sqrt(l2);
		float t = ((s - a.x) * dx + (r - a.y) * dy) / l2;
		t = i + 1 == g_profil.size() ? std::max(t, 0.f) : klamp(t, 0.f, 1.f);
		const float ex = s - a.x - dx * t, ey = r - a.y - dy * t, d = ex * ex + ey * ey;
		if (d < b) {
			b = d, ut = a.z + l * t;
		}
	}
	return ut;
}

static std::vector<Karta> kartor() {
	std::vector<Karta> k(K_ANTAL);
	auto ror = [](Karta &q, const Axel &a, float mm, int varv, int x, int y, int b, float s0) { // en utrullad del, längs x eller y
		q.x = x, q.y = y;
		q.b = b, q.h = varv + 64, q.varvy = (float)varv;
		const float px = 1.f / mm;
		q.f = [&a, px, varv, s0](V3 p, float &u, float &v) {
			float s, w, r;
			a.hitta(p, s, w, r);
			u = 16 + (s - s0) * px, v = 32 + (w / (2 * PI) + .5f) * varv;
		};
	};
	A_bal = Axel({ { 0, .395f, .310f }, { 0, .392f, .230f }, { 0, .385f, .150f }, { 0, .372f, .050f }, { 0, .365f, -.050f }, { 0, .372f, -.120f }, { 0, .398f, -.180f }, { 0, .450f, -.228f }, { 0, .530f, -.285f }, { 0, .600f, -.330f } });
	ror(k[K_BAL], A_bal, .0006f, 1060, 0, 0, 1240, -.004f);
	auto benkarta = [](Karta &q, const Axel &a, int x, int y, int h, float L) { // längs y, varvet längs x
		q.x = x, q.y = y, q.b = 314 + 64, q.h = h, q.varvx = 314;
		const float px = (h - 24) / L;
		q.f = [&a, px](V3 p, float &u, float &v) {
			float s, w, r;
			a.hitta(p, s, w, r);
			v = 8 + s * px, u = 32 + (w / (2 * PI) + .5f) * 314;
		};
	};
	for (int i = 0; i < 2; i++) {
		const float s = i ? 1.f : -1.f;
		A_ben[i] = Axel({ { s * .058f, .370f, -.160f }, { s * .072f, .300f, -.150f }, { s * .080f, .232f, -.130f }, { s * .080f, .150f, -.141f }, { s * .080f, .092f, -.150f }, { s * .080f, .040f, -.163f }, { s * .080f, .022f, -.178f }, { s * .080f, .015f, -.222f } });
		A_ben[2 + i] = Axel({ { s * .058f, .385f, .215f }, { s * .070f, .320f, .185f }, { s * .083f, .254f, .158f }, { s * .081f, .180f, .211f }, { s * .080f, .122f, .260f }, { s * .079f, .076f, .252f }, { s * .079f, .036f, .243f }, { s * .079f, .021f, .226f }, { s * .079f, .015f, .184f } });
		benkarta(k[(size_t)(K_FV + i)], A_ben[i], 1240 + 378 * i, 0, 640, A_ben[i].L);
		benkarta(k[(size_t)(K_BV + i)], A_ben[2 + i], 1240 + 378 * i, 640, 720, A_ben[2 + i].L);
	}
	A_svans = Axel({ { 0, .415f, .250f }, { 0, .440f, .285f }, vila::svans2, vila::svans3, { 0, .655f, .4375f } });
	ror(k[K_SVANS], A_svans, .00062f, 230, 0, 1130, 560, 0);
	k[K_STUSS].x = 566, k[K_STUSS].y = 1130, k[K_STUSS].b = 360, k[K_STUSS].h = 360;
	k[K_STUSS].f = [](V3 p, float &u, float &v) { u = 180 + p.x / .00062f, v = 180 - (p.y - .385f) / .00062f; };
	// huvudet: nostippen till vänster, varvet på höjden, hjässan i mitten
	A_huvud = Axel({ { 0, .600f, -.516f }, { 0, .600f, -.480f }, { 0, .603f, -.450f }, { 0, .612f, -.415f }, { 0, .625f, -.375f }, { 0, .631f, -.335f }, { 0, .626f, -.295f }, { 0, .610f, -.250f } }, { -1, 0, 0 });
	{
		static const float Z[][2] = { { .000f, 0 }, { .002f, .012f }, { .010f, .024f }, { .036f, .0325f }, { .096f, .036f }, { .131f, .052f }, { .176f, .058f }, { .216f, .056f }, { .252f, .052f } };
		float l = 0;
		for (size_t i = 0; i < sizeof(Z) / sizeof(Z[0]); i++) {
			if (i) {
				l += std::hypot(Z[i][0] - Z[i - 1][0], Z[i][1] - Z[i - 1][1]);
			}
			g_profil.push_back({ Z[i][0], Z[i][1], l });
		}
	}
	k[K_HUVUD].x = 0, k[K_HUVUD].y = 1536, k[K_HUVUD].b = 920, k[K_HUVUD].h = 1100 + 64, k[K_HUVUD].varvy = 1100;
	k[K_HUVUD].f = [](V3 p, float &u, float &v) {
		float s, w, r;
		A_huvud.hitta(p, s, w, r);
		u = 8 + profil(s, r) / .0003f, v = 32 + (w / (2 * PI) + .5f) * 1100;
	};
	for (int i = 0; i < 4; i++) { // öronen: utsida och insida, platt från sidan
		Karta &q = k[(size_t)(K_OVU + i)];
		q.x = 928 + 330 * (i & 1), q.y = 1536 + 580 * (i >> 1), q.b = 326, q.h = 576;
		q.f = [](V3 p, float &u, float &v) { u = 163 + (p.z + .305f) / .0003f, v = 24 + (.698f - p.y) / .0003f; };
	}
	// hakan: underifrån och runt sidorna
	A_haka = Axel({ { 0, .574f, -.482f }, { 0, .574f, -.350f } }, { 1, 0, 0 });
	Karta &q = k[K_HAKA];
	q.x = 1592, q.y = 1536, q.b = 440, q.h = 420, q.varvy = 356;
	q.f = [](V3 p, float &u, float &v) {
		float s, w, r;
		A_haka.hitta(p, s, w, r);
		u = 16 + s / .00032f, v = 32 + (w / (2 * PI) + .5f) * 356;
	};
	// tungans bädd i hakan, rakt uppifrån
	k[K_GAP].x = 1592, k[K_GAP].y = 1960, k[K_GAP].b = 168, k[K_GAP].h = 440;
	k[K_GAP].f = [](V3 p, float &u, float &v) { u = 84 + p.x / .0003f, v = 12 + (p.z + .482f) / .0003f; };
	return k;
}

// ---------------------------------------------------------------- kammen: åt vilket håll pälsen ligger

struct Kam {
	V3 p, d;
};
static const std::vector<Kam> &kammen() {
	static std::vector<Kam> k;
	if (k.empty()) {
		static const Kam M[] = { // speglas i mitten
			{ { 0, .625f, -.490f }, { 0, .3f, 1 } }, { { .020f, .612f, -.485f }, { .3f, 0, 1 } }, { { .030f, .590f, -.465f }, { .1f, -.30f, 1 } }, { { .026f, .570f, -.452f }, { .05f, -.7f, .7f } }, { { .010f, .585f, -.500f }, { .5f, -.8f, .1f } },
			{ { 0, .640f, -.455f }, { 0, .45f, .9f } }, { { 0, .660f, -.432f }, { 0, .9f, .45f } }, { { 0, .690f, -.410f }, { 0, .4f, .9f } }, { { .030f, .695f, -.390f }, { .5f, .05f, .85f } }, { { .032f, .675f, -.419f }, { .5f, .65f, .55f } },
			{ { .037f, .634f, -.418f }, { .4f, -.55f, .75f } }, { { .028f, .640f, -.435f }, { .4f, -.35f, .85f } }, { { .050f, .650f, -.385f }, { .35f, 0, .95f } }, { { .050f, .605f, -.380f }, { .1f, -.40f, .95f } }, { { .044f, .570f, -.360f }, { 0, -.55f, .85f } },
			{ { 0, .702f, -.350f }, { 0, -.1f, 1 } }, { { 0, .670f, -.285f }, { 0, -.65f, .75f } }, { { .045f, .650f, -.300f }, { .1f, -.75f, .65f } }, { { 0, .553f, -.385f }, { 0, -.35f, .95f } }, { { 0, .565f, -.340f }, { 0, -.8f, .6f } },
			{ { .055f, .545f, -.280f }, { 0, -.85f, .5f } }, { { 0, .500f, -.315f }, { 0, -1, .1f } }, { { 0, .560f, -.215f }, { 0, -.60f, .8f } }, { { .055f, .470f, -.230f }, { .05f, -.80f, .6f } },
			{ { 0, .400f, -.290f }, { 0, -1, 0 } }, { { .050f, .370f, -.265f }, { .25f, -.95f, .2f } }, { { 0, .290f, -.265f }, { 0, -.9f, .45f } }, { { 0, .245f, -.180f }, { 0, -.45f, .9f } }, { { 0, .250f, .000f }, { 0, -.30f, .95f } }, { { 0, .300f, .140f }, { 0, -.3f, .95f } },
			{ { 0, .475f, -.120f }, { 0, -.1f, 1 } }, { { 0, .465f, .080f }, { 0, 0, 1 } }, { { 0, .455f, .220f }, { 0, -.25f, .97f } }, { { .055f, .455f, .000f }, { .1f, -.25f, .97f } }, { { .055f, .450f, .160f }, { .1f, -.35f, .93f } },
			{ { .092f, .370f, -.040f }, { 0, -.52f, .85f } }, { { .082f, .370f, .090f }, { 0, -.48f, .87f } }, { { .060f, .290f, .030f }, { -.1f, -.65f, .75f } }, { { .070f, .335f, .130f }, { 0, -.72f, .70f } },
			{ { .092f, .400f, -.155f }, { 0, -.75f, .66f } }, { { .100f, .320f, -.160f }, { 0, -.92f, .38f } }, { { .108f, .255f, -.130f }, { 0, -.97f, .25f } }, { { .080f, .160f, -.165f }, { 0, -1, .02f } }, { { .080f, .170f, -.112f }, { 0, -.85f, .52f } }, { { .102f, .160f, -.141f }, { 0, -.97f, .25f } }, { { .058f, .160f, -.141f }, { 0, -.97f, .25f } },
			{ { .080f, .060f, -.180f }, { 0, -1, -.1f } }, { { .080f, .035f, -.195f }, { 0, -.45f, -.9f } }, { { .080f, .050f, -.140f }, { 0, -1, .1f } },
			{ { .105f, .350f, .200f }, { 0, -.82f, .55f } }, { { .100f, .280f, .150f }, { 0, -.9f, .4f } }, { { .060f, .330f, .285f }, { 0, -1, .22f } }, { { .108f, .200f, .195f }, { 0, -.88f, .48f } }, { { .078f, .200f, .235f }, { 0, -.9f, .45f } }, { { .080f, .110f, .280f }, { 0, -1, .05f } }, { { .080f, .070f, .232f }, { 0, -1, -.05f } }, { { .079f, .035f, .208f }, { 0, -.45f, -.9f } },
			{ { 0, .390f, .310f }, { 0, -1, .05f } }, { { 0, .340f, .290f }, { 0, -1, 0 } },
		};
		for (const Kam &q : M) {
			k.push_back({ q.p, norm(q.d) });
			if (q.p.x > 0) {
				k.push_back({ { -q.p.x, q.p.y, q.p.z }, norm(V3{ -q.d.x, q.d.y, q.d.z }) });
			}
		}
	}
	return k;
}
static V3 kamma(V3 p, V3 n, int del) { // riktningen i ytan
	V3 s;
	if (del == K_SVANS) {
		float a, b, c;
		A_svans.hitta(p, a, b, c);
		s = A_svans.rikt(a) + V3{ 0, -.25f, .10f };
	} else if (del >= K_OVU && del <= K_OHI) {
		const float x = p.x > 0 ? 1.f : -1.f, t = (p.z - oramatt().zc(p.y)) / .04f;
		s = V3{ x * .7f * mjuk(.655f, .695f, p.y), -1, .10f + t * .35f * mjuk(.60f, .55f, p.y) + .35f * mjuk(.655f, .690f, p.y) };
	} else {
		for (const Kam &k : kammen()) {
			const V3 e = p - k.p;
			const float d = dot(e, e) + 2e-5f;
			s += k.d * (1.f / (d * d));
		}
	}
	s = norm(s);
	const V3 q = p * 26.f;
	s += V3{ brus3(q), brus3(q + V3{ 31, 7, 3 }), brus3(q + V3{ 5, 47, 11 }) } * .16f;
	V3 t = s - n * dot(s, n);
	if (langd(t) < .08f) {
		t = V3{ 0, -1, .3f } - n * dot(V3{ 0, -1, .3f }, n);
	}
	return norm(t, { 0, 0, 1 });
}

// ---------------------------------------------------------------- teckningen: kastanjebrunt och vitt, med stänk på nos och ben

static const V3 BRUN{ .118f, .043f, .020f }, BRUNMORK{ .050f, .018f, .010f }, BRUNLJUS{ .245f, .102f, .045f }, VITT{ .640f, .605f, .540f }, GRADD{ .570f, .480f, .355f };

static float klump(V3 p, V3 c, V3 r) { // över noll inne i fläcken
	const V3 e{ (p.x - c.x) / r.x, (p.y - c.y) / r.y, (p.z - c.z) / r.z };
	return 1 - langd(e);
}
static float brunt(V3 p, int del) { // 1 = brun, 0 = vit
	if (del >= K_OVU && del <= K_OHI) {
		return 1;
	}
	const V3 b{ brus3(p * 21.f), brus3(p * 21.f + V3{ 9, 3, 5 }), brus3(p * 21.f + V3{ 2, 13, 7 }) }, f{ brus3(p * 70.f), brus3(p * 70.f + V3{ 4, 1, 8 }), brus3(p * 70.f + V3{ 7, 5, 2 }) };
	const V3 q = p + b * .010f + f * .0025f;
	if (del == K_HAKA) {
		return 0;
	}
	float m;
	if (del == K_HUVUD || snitt(p) > -.02f) {
		const float ax = std::fabs(p.x + b.x * .0035f + f.x * .001f), z = p.z + b.z * .004f + f.z * .0012f, y = p.y + b.y * .004f;
		// vit nos och bläs, brunt kring ögonen, på kinderna och hjässan
		static const Rad bred{ { { -.500f, .060f }, { -.452f, .050f }, { -.440f, .0260f }, { -.428f, .0130f }, { -.415f, .0085f }, { -.395f, .0075f }, { -.372f, .0100f }, { -.356f, .0075f }, { -.345f, -.004f }, { -.300f, -.012f } } };
		const float nos = y < .612f ? -.4260f + .42f * (y - .600f) + .10f * std::max(0.f, .590f - y) : -.4210f - 1.3f * (y - .612f); // hit når den vita nosen
		m = std::min((ax - bred(z)) / .006f, (z - nos) / .005f);
		m = std::max(std::min(m, 1.5f), z > -.415f && ax > .02f ? 1.f : -3.f);
		const float strupe = (y - (.572f + .55f * std::max(0.f, z + .385f))) / .010f; // strupen och underkäken är vita
		m = std::min(m, strupe);
		m = std::min(m, (snitt(p) + .008f + b.y * .006f) / .008f); // halsen är vit
	} else {
		const V3 g = q + V3{ brus3(p * 8.f + V3{ 3, 1, 4 }), brus3(p * 8.f + V3{ 1, 5, 9 }), brus3(p * 8.f + V3{ 2, 6, 5 }) } * .030f;
		m = klump(g, { 0, .455f, .060f }, { .140f, .120f, .185f }) * 12; // sadeln, olika på sidorna
		m = std::max(m, klump(g, { -.085f, .400f, .105f }, { .075f, .100f, .115f }) * 9);
		m = std::max(m, klump(g, { .085f, .405f, -.030f }, { .075f, .100f, .110f }) * 9);
		m = std::max(m, klump(g, { -.050f, .425f, .255f }, { .090f, .100f, .090f }) * 9); // rumpan
		m = std::max(m, klump(g, { .035f, .415f, .300f }, { .070f, .085f, .050f }) * 9);
		if (del == K_SVANS) {
			float s, a, r;
			A_svans.hitta(p, s, a, r);
			m = std::max(m, (.135f + b.x * .015f - s) / .01f);
		}
	}
	return klamp(m * .5f + .5f, 0.f, 1.f);
}
static float stank(V3 p, int del) { // små bruna prickar i det vita
	float t = 0; // hur tätt
	if (del == K_HUVUD || del == K_HAKA) {
		t = .34f * mjuk(-.40f, -.46f, p.z);
	} else if (del >= K_FV && del <= K_BH) {
		t = .42f * mjuk(.30f, .16f, p.y);
	} else {
		t = .10f + .12f * mjuk(.42f, .30f, p.y);
	}
	const float ruta = del == K_HUVUD || del == K_HAKA ? .0085f : .0125f;
	const Cell c = cell3(p, ruta, 5);
	return c.r < t ? mjuk(ruta * .40f, ruta * .26f, c.d + ruta * .12f * brus3(p * 300.f) + ruta * .14f * c.r2) : 0.f;
}
static bool i_munnen(V3 p) { return p.y > .5480f && p.y < .5835f && std::fabs(p.x) < .0235f && p.z < -.405f && p.z > -.4930f && g_haka.d.size() && skalle().vid(p) < -.0012f; }
// Strupen bakom munnen: ligger inne i hakan när munnen är stängd och syns bakom tungan när den är öppen.
static bool i_svalget(V3 p) { return p.z > -.432f && p.z < -.360f && haka().vid(p) < -.0028f; }
static bool i_gapet(V3 p) { return haka().vid(p) < -.0006f; }
static float ogonkant(V3 p) { return std::min(ogonspringa(p, -1), ogonspringa(p, 1)); }

static float lappkant(V3 p, int del) { // under noll: den bara, mörka läppen
	const float g = .0010f * brus3(p * 260.f);
	if (del == K_HAKA || del == K_GAP) {
		return haka().topp(p.z) - .0058f + .0014f * mjuk(-.455f, -.472f, p.z) - p.y + g;
	}
	return p.z < -.4080f && p.z > -.4960f ? p.y - skalle().bott(klamp(p.z, -.4950f, -.40f)) - .0012f + .0008f * mjuk(-.462f, -.482f, p.z) + g : 1.f;
}

struct Pals {
	float L, w, tofs, skal; // längd, bredd, hur mycket stråna dras ihop, hur tjock pälsen är
};
static Pals pals(V3 p, V3 n, int del) {
	Pals q{ .020f, .00040f, .60f, .0060f };
	if (del == K_HUVUD) {
		const float t = mjuk(-.435f, -.285f, p.z), under = mjuk(.600f, .565f, p.y) * mjuk(-.42f, -.36f, p.z);
		q.L = bland(.0036f, .0120f, t * t) + .006f * under, q.w = bland(.00017f, .00030f, t), q.tofs = bland(.10f, .50f, t) + .15f * under, q.skal = bland(.0008f, .0045f, t * t) + .002f * under;
		const float k = klamp(ogonkant(p) / .006f, 0.f, 1.f);
		q.L *= .55f + .45f * k, q.skal *= k * k;
		if (skalle().vid(p) < -.0014f && p.y < .60f) {
			q.skal = 0;
		}
	} else if (del == K_HAKA) {
		q = { .0060f, .00020f, .25f, .0012f };
	} else if (del >= K_OVU && del <= K_OHI) {
		const float ner = mjuk(.665f, .580f, p.y);
		q = { bland(.0100f, .0260f, ner), .00030f, bland(.45f, .75f, ner), bland(.0020f, .0052f, ner) };
		if (del == K_OVI || del == K_OHI) {
			q.L *= .7f, q.skal *= .5f;
		}
	} else if (del >= K_FV && del <= K_BH) {
		const bool fram = del < K_BV;
		const float bak = klamp(n.z * .8f + .3f, 0.f, 1.f), upp = mjuk(fram ? .12f : .15f, fram ? .27f : .30f, p.y);
		q.L = bland(.0075f, .0105f, upp) + (.009f + .006f * upp) * bak, q.w = .00030f, q.tofs = .35f + .25f * bak, q.skal = bland(.0020f, .0045f, upp) + .002f * bak * upp;
		if (p.y < .05f) {
			q.L = .0080f, q.skal = .0018f, q.tofs = .35f;
		}
		if (p.y < .007f && n.y < -.3f) {
			q.skal = 0;
		}
	} else if (del == K_SVANS) {
		q = { .0200f, .00036f, .60f, .0050f };
	} else {
		const float rygg = mjuk(.42f, .465f, p.y), bringa = mjuk(-.19f, -.26f, p.z) * mjuk(.55f, .42f, p.y), buk = mjuk(.33f, .27f, p.y);
		q.L = .0205f - .0035f * rygg + .008f * bringa + .005f * buk;
		q.tofs = .58f + .18f * std::max(bringa, buk), q.skal = .0062f - .0018f * rygg + .002f * bringa;
	}
	return q;
}

// ---------------------------------------------------------------- pälsen

static V3 straets_farg(V3 p, int del, Tarning &t, bool &br, bool prickig = true) {
	const float b = brunt(p, del);
	br = t.f() < b;
	if (!br) {
		const float u = t.f();
		br = prickig && stank(p, del) > u;
	}
	const float r = t.klocka(), r2 = t.f();
	V3 f;
	if (br) {
		const bool ora = del >= K_OVU && del <= K_OHI;
		const float hjassa = del == K_HUVUD ? .25f : 0.f;
		f = r2 < .22f ? bland(BRUN, BRUNLJUS, .30f + .5f * t.f()) : (r2 > .74f - hjassa ? bland(BRUN, BRUNMORK, .35f + .45f * t.f()) : BRUN);
		if (ora) {
			f = bland(f, BRUNLJUS, .22f * mjuk(.60f, .55f, p.y));
		}
	} else {
		const float gul = klamp(.16f + .45f * mjuk(.33f, .24f, p.y) * (del == K_BAL ? 1.f : .35f) + .25f * brus3(p * 35.f), 0.f, .75f);
		f = bland(VITT, GRADD, gul);
	}
	return f * (1 + .22f * r);
}

static V3 hudfarg(V3 p, int del) { // under stråna
	if (del == K_HUVUD) {
		if (i_munnen(p)) {
			return { .150f, .035f, .032f };
		}
		if (i_svalget(p)) {
			return { .072f, .016f, .015f };
		}
		if (langd(V3{ p.x / .0225f, (p.y - .600f) / .0145f, (p.z + .500f) / .0110f }) < 1) { // bakom nosen
			return { .010f, .006f, .005f };
		}
		const float o = ogonkant(p);
		if (o < .0014f) {
			return { .020f, .011f, .009f };
		}
	}
	if ((del == K_HUVUD || del == K_HAKA || del == K_GAP) && lappkant(p, del) < .0004f) {
		return { .050f, .024f, .022f };
	}
	if (del == K_GAP || (del == K_HAKA && i_gapet(p))) {
		return { .170f, .042f, .038f };
	}
	const float b = brunt(p, del);
	return bland(VITT * .42f, BRUN * .40f, b);
}
static float tathet(V3 p, int del) { // 0 där det inte växer hår
	if (del == K_HUVUD) {
		if (i_munnen(p) || i_svalget(p)) {
			return 0;
		}
		const V3 no = p - V3{ 0, .600f, -.500f };
		return klamp((ogonkant(p) - .0010f) / .0012f, 0.f, 1.f) * mjuk(-.0004f, .0012f, lappkant(p, del)) * mjuk(.90f, 1.08f, langd(V3{ no.x / .0205f, no.y / .0130f, no.z / .0105f }));
	}
	if (del == K_GAP) {
		return 0;
	}
	if (del == K_HAKA) {
		return i_gapet(p) ? 0.f : mjuk(-.0004f, .0012f, lappkant(p, del));
	}
	return 1;
}

static size_t vaxa(const Skinn &s, std::vector<Karta> &k, float tackning, uint32_t fro) {
	Tarning t(fro);
	const auto gr = grannar(s, .034f);
	size_t antal = 0;
	for (size_t i = 0; i < s.del.size(); i++) {
		const int d = s.del[i];
		const V3 a = s.p[s.i[i * 3]], b = s.p[s.i[i * 3 + 1]], c = s.p[s.i[i * 3 + 2]], na = s.n[s.i[i * 3]], nb = s.n[s.i[i * 3 + 1]], nc = s.n[s.i[i * 3 + 2]];
		const float yta = langd(kryss(b - a, c - a)) * .5f;
		const V3 m = (a + b + c) * (1 / 3.f);
		const Pals pm = pals(m, norm(na + nb + nc), d);
		float n = tackning * yta / (pm.L * pm.w * .62f);
		uint32_t bitar = gr[i];
		if (std::fabs(snitt(m)) < .036f && (d == K_BAL || d == K_HUVUD)) {
			bitar |= 1u << K_BAL | 1u << K_HUVUD;
		}
		bitar &= ~(1u << K_GAP); // hakans päls ligger nära tungans bädd men växer på utsidan
		for (n += t.f(); n >= 1; n--) {
			float u = t.f(), v = t.f();
			if (u + v > 1) {
				u = 1 - u, v = 1 - v;
			}
			const V3 p = a + (b - a) * u + (c - a) * v, N = norm(na + (nb - na) * u + (nc - na) * v);
			if (t.f() > tathet(p, d)) {
				continue;
			}
			const Pals q = pals(p, N, d);
			const Cell ce = cell3(p, .0045f + q.L * .22f, 11), st = cell3(p, .028f, 3);
			V3 r = kamma(ce.p, N, d);
			const V3 tv = kryss(N, r);
			r = norm(r + tv * (.10f * t.klocka() + .30f * (ce.r - .5f) + .12f * (st.r - .5f)));
			const float L = q.L * (.72f + .56f * t.f());
			bool br;
			const V3 f = straets_farg(p, d, t, br);
			Stra h;
			h.p0 = p;
			const V3 mal = ce.p + r * L, fri = p + r * L;
			h.p2 = bland(fri, bland(fri, mal, .85f), q.tofs * (.55f + .45f * t.f()));
			h.p1 = bland(p, h.p2, .5f) + tv * (L * .07f * t.klocka());
			if (L > .013f) { // vågorna löper ihop från strå till strå
				const float vs = klamp((L - .013f) / .010f, 0.f, 1.f);
				h.vag = tv * (.0016f * vs * (.6f + .8f * ce.r)), h.per = 6.283f * L / .020f, h.fas = dot(p, r) * 6.283f / .020f + 5.f * brus3(p * 28.f);
			}
			h.tvar = norm(kryss(N, h.p2 - p));
			h.w0 = q.w * (.8f + .5f * t.f()), h.w1 = h.w0 * .30f;
			const float mitt = 1 - klamp(ce.d / (.0045f + q.L * .22f), 0.f, 1.f);
			h.h = klamp(.34f + .30f * mitt + .26f * t.f() + .14f * (ce.r2 - .5f), .05f, 1.f);
			const float tofs = .80f + .38f * ce.r2; // tofsarna är olika ljusa
			h.f0 = f * ((br ? .34f : .42f) * tofs), h.f1 = f * ((br ? 1.12f : 1.06f) * tofs);
			h.a = 0;
			const int delar = L > .020f ? 8 : (L > .014f ? 6 : 4);
			for (int j = 0; j < K_ANTAL; j++) {
				if (bitar >> j & 1) {
					rita(k[(size_t)j], h, delar);
				}
			}
			antal++;
		}
	}
	return antal;
}

// ---------------------------------------------------------------- lederna

static void tva(Horn &h, const float *w) { // de två tyngsta, utan hopp när de byter plats
	int a = 0, b = -1;
	for (int i = 1; i < 32; i++) {
		if (w[i] > w[a]) {
			b = a, a = i;
		} else if (b < 0 || w[i] > w[b]) {
			b = i;
		}
	}
	float c = 0;
	for (int i = 0; i < 32; i++) {
		if (i != a && i != b) {
			c = std::max(c, w[i]);
		}
	}
	const float wa = w[a] - c, wb = std::max(0.f, w[b] - c);
	h.c0[0] = (uint8_t)a, h.c0[1] = (uint8_t)b, h.c0[2] = (uint8_t)(wa / std::max(wa + wb, 1e-6f) * 255.f + .5f);
}
static void leda(V3 p, float *w) {
	std::fill(w, w + 32, 0.f);
	float d[32], dmin = 1e9f;
	std::fill(d, d + 32, 1e9f);
	for (const Del &q : g_hel.d) {
		if (q.op == O_PLUS) {
			const float e = q.d(p);
			d[q.ben] = std::min(d[q.ben], e);
		}
	}
	for (int i = 0; i < 32; i++) {
		dmin = std::min(dmin, d[i]);
	}
	for (int i = 0; i < 32; i++) {
		w[i] = d[i] > 1e8f ? 0.f : std::exp(-(d[i] - dmin) / (i == HUVUD || i == HALS ? .016f : (i >= FV2 && (i - FV1) % 3 ? .0085f : .015f)));
	}
	// bålens tre leder delas längs ryggen, halsen från bringan och upp
	const float bal = w[RYGG], z = p.z;
	const float bak = mjuk(.075f, .195f, z), fram = mjuk(.000f, -.120f, z);
	w[BACKEN] = bal * bak, w[BROST] = bal * fram, w[RYGG] = bal * (1 - bak) * (1 - fram);
	const float hs = klamp(dot(p - V3{ 0, .455f, -.225f }, norm(V3{ 0, .16f, -.087f })) / .06f + .55f, 0.f, 1.f); // halsens nedre del följer bringan
	w[BROST] += w[HALS] * (1 - hs), w[HALS] *= hs;
	const float hu = mjuk(-.022f, .020f, snitt(p));
	const float b = w[HALS] + w[HUVUD];
	w[HALS] = b * (1 - hu), w[HUVUD] = b * hu;
}
static void ledvikt(Horn &h, int del) {
	float w[32];
	std::fill(w, w + 32, 0.f);
	const V3 p = h.p;
	if (del >= K_OVU && del <= K_OHI) {
		const bool hoger = p.x > 0;
		const float t = mjuk(.575f, .650f, p.y), rot = mjuk(.672f, .694f, p.y) * mjuk(.064f, .050f, std::fabs(p.x));
		w[hoger ? ORA_H : ORA_V] = t * (1 - rot), w[hoger ? ORA_H2 : ORA_V2] = 1 - t, w[HUVUD] = rot;
	} else if (del == K_HAKA || del == K_GAP) {
		w[KAKE] = 1;
	} else {
		leda(p, w);
		if (w[HUVUD] > .5f) {
			const float b = mjuk(.027f, .003f, langd(V3{ (std::fabs(p.x) - vila::bryn.x) * .75f, p.y - vila::bryn.y, p.z - vila::bryn.z }));
			w[p.x > 0 ? BRYN_H : BRYN_V] = b * .9f, w[HUVUD] = 1 - b * .9f, w[HALS] *= 1 - b;
			// mungipan följer lite med käken
			const float g = mjuk(.020f, .004f, langd(V3{ std::fabs(p.x) - .029f, p.y - .562f, p.z + .412f })) * .45f;
			if (g > .02f && b < .01f) {
				w[KAKE] = g, w[HUVUD] -= g;
			}
		}
	}
	tva(h, w);
}
static void satt(Horn &h, V3 f, float a) {
	h.c1[0] = (uint8_t)(klamp(f.x, 0.f, 1.f) * 255.f + .5f), h.c1[1] = (uint8_t)(klamp(f.y, 0.f, 1.f) * 255.f + .5f), h.c1[2] = (uint8_t)(klamp(f.z, 0.f, 1.f) * 255.f + .5f);
	h.c1[3] = (uint8_t)(klamp(a, 0.f, 1.f) * 255.f + .5f);
}
static void fast(Nat &m, int b) {
	for (Horn &h : m.h) {
		h.c0[0] = h.c0[1] = (uint8_t)b, h.c0[2] = 255;
	}
}

// ---------------------------------------------------------------- hårkorten: det som sticker ut och hänger

static constexpr int TOFSAR = 8;
struct Kortval {
	float n = 0, L = 0, b = 0, ner = 0, lyft = 0; // antal per kvadratmeter, längd, bredd, hur mycket det hänger, hur mycket det står ut
};
static Kortval kortval(V3 p, V3 n, int del) {
	const float ax = std::fabs(p.x);
	if (del >= K_OVU && del <= K_OHI) {
		const Oramatt &m = oramatt();
		const float kant = std::fabs(p.z - m.zc(p.y)) / std::max(.004f, m.hw(p.y)), ner = mjuk(.655f, .560f, p.y);
		const bool ute = del == K_OVU || del == K_OHU;
		return { (ute ? 9000.f : 1500.f) * mjuk(.690f, .600f, p.y) + 15000.f * ner * mjuk(.55f, .95f, kant), bland(.034f, .066f, ner), .0150f, .45f, .26f };
	}
	if (del == K_BAL) {
		const float bringa = mjuk(-.215f, -.255f, p.z) * mjuk(.50f, .44f, p.y), buk = mjuk(.310f, .262f, p.y) * mjuk(-.27f, -.22f, p.z) * mjuk(.075f, .045f, ax), hals = mjuk(-.02f, -.05f, snitt(p)) * mjuk(.45f, .50f, p.y);
		if (buk > .2f && p.z < .20f) {
			return { 6200.f * buk, .050f * mjuk(.24f, .10f, p.z) + .018f, .0170f, .60f, .10f };
		}
		if (bringa > .2f) {
			return { 6000.f * bringa, .060f, .0170f, .60f, .20f };
		}
		if (hals > .3f) {
			return { 3000, .040f, .0140f, .36f, .20f };
		}
		return { 1700, .027f, .0110f, .16f, .22f };
	}
	if (del == K_FV || del == K_FH) {
		const float bak = mjuk(.25f, .75f, n.z), y = mjuk(.040f, .085f, p.y);
		return { 13500.f * bak * y, bland(.018f, .058f, mjuk(.06f, .19f, p.y)), .0140f, .60f, .32f };
	}
	if (del == K_BV || del == K_BH) {
		const float bak = mjuk(.30f, .75f, n.z), lar = mjuk(.125f, .22f, p.y);
		return { bak * (2200.f + 7500.f * lar), bland(.014f, .062f, lar), .0145f, .55f, .24f };
	}
	if (del == K_STUSS) {
		return { 5200, .055f, .0160f, .62f, .20f };
	}
	if (del == K_SVANS) {
		float s, a, r;
		A_svans.hitta(p, s, a, r);
		const float under = klamp(.45f + .55f * std::cos(a), 0.f, 1.f); // vinkel 0 = undersidan
		return { 4200.f + 9500.f * under, bland(.034f, .078f, mjuk(.05f, .16f, s)) * (1 - .35f * mjuk(.24f, .30f, s)), .0165f, .40f * under + .06f, .24f };
	}
	if (del == K_HUVUD) {
		const float bak = mjuk(-.345f, -.30f, p.z);
		return { 2600.f * bak, .020f, .0100f, .25f, .10f };
	}
	return {};
}

static void kort(Nat &ut, const Skinn &s, uint32_t fro, const std::function<bool(V3)> &under) {
	Tarning t(fro);
	for (size_t i = 0; i < s.del.size(); i++) {
		const int d = s.del[i];
		const V3 a = s.p[s.i[i * 3]], b = s.p[s.i[i * 3 + 1]], c = s.p[s.i[i * 3 + 2]], na = s.n[s.i[i * 3]], nb = s.n[s.i[i * 3 + 1]], nc = s.n[s.i[i * 3 + 2]];
		const V3 m = (a + b + c) * (1 / 3.f);
		const float yta = langd(kryss(b - a, c - a)) * .5f;
		for (float n = kortval(m, norm(na + nb + nc), d).n * yta + t.f(); n >= 1; n--) {
			float u = t.f(), v = t.f();
			if (u + v > 1) {
				u = 1 - u, v = 1 - v;
			}
			const V3 p = a + (b - a) * u + (c - a) * v, N = norm(na + (nb - na) * u + (nc - na) * v);
			if (under(p)) {
				continue;
			}
			const Kortval q = kortval(p, N, d);
			const float L = q.L * (.70f + .55f * t.f());
			if (L < .008f) {
				continue;
			}
			const int delar = L > .030f ? 4 : 3;
			V3 r = kamma(p, N, d);
			r = norm(r + kryss(N, r) * (.28f * t.klocka()));
			V3 rk = norm(r + N * (q.lyft * (.5f + t.f())));
			V3 x = p - N * .0015f;
			const float vrid = (d == K_BAL ? .35f : .75f) * t.klocka() * 1.4f;
			bool br;
			V3 f = straets_farg(p, d, t, br, false); // en hel tofs får aldrig färg av en enda prick: det ser ut som ett sår
			f = (br ? bland(BRUN * 1.15f, f, .45f) : f) * (.92f + .16f * t.f());
			const bool gles = d == K_BAL && L < .032f;
			const int tofs = (gles ? TOFSAR / 2 : 0) + (int)(t.f() * TOFSAR / 2) % (TOFSAR / 2);
			const bool spegel = t.f() < .5f;
			Horn mall;
			mall.p = p, mall.n = N;
			ledvikt(mall, d);
			const float ao = klamp(skugga(g_allt, p, N, .10f), d == K_HUVUD ? .75f : 0.f, 1.f);
			const uint32_t o = (uint32_t)ut.h.size();
			for (int e = 0; e <= delar; e++) {
				const float w = e / (float)delar;
				const V3 sid0 = norm(kryss(rk, N), { 1, 0, 0 }), sid = norm(sid0 * std::cos(vrid) + N * std::sin(vrid)), nn = norm(N + kryss(sid, rk) * (gles ? .08f : .28f) * (dot(kryss(sid, rk), N) < 0 ? -1.f : 1.f));
				const float br_ = q.b * (.80f + .30f * std::sin(w * 2.4f)) * .5f * (.85f + .3f * L / q.L * .5f);
				for (int g = 0; g < 2; g++) {
					Horn h = mall;
					h.p = x + sid * (g ? br_ : -br_), h.n = nn;
					h.u = (tofs + .02f + .96f * ((g != 0) != spegel ? 1.f : 0.f)) / TOFSAR, h.v = w * .995f + .0025f;
					h.c0[3] = (uint8_t)((.72f + .28f * w) * (.35f + .65f * ao) * 255.f);
					satt(h, { std::sqrt(f.x), std::sqrt(f.y), std::sqrt(f.z) }, w * w);
					ut.h.push_back(h);
				}
				x = x + rk * (L / delar);
				rk = norm(rk + V3{ 0, -1, 0 } * (q.ner * 1.15f / delar * 2.f * (.6f + .6f * t.f())));
				for (int g = 0; g < 4; g++) { // inte genom kroppen
					const float av = g_allt.vid(x);
					if (av > .0015f) {
						break;
					}
					x = x + g_allt.lut(x, .002f) * (.0022f - av);
				}
			}
			for (int e = 0; e < delar; e++) {
				const uint32_t z = o + (uint32_t)e * 2;
				ut.hi.insert(ut.hi.end(), { z, z + 1, z + 2, z + 1, z + 3, z + 2 });
			}
		}
	}
}

static Bild tofsar() { // åtta tofsar bredvid varandra, roten upptill
	constexpr int B = 1024, H = 512, G = 2; // ritas i dubbel storlek och krymps
	Karta k;
	k.b = B * G, k.h = H * G;
	k.f = [](V3 p, float &u, float &v) { u = p.x * B * G, v = p.y * H * G; };
	k.borja();
	Tarning t(77);
	for (int q = 0; q < TOFSAR; q++) {
		const float x0 = (q + .5f) / TOFSAR, w = .5f / TOFSAR;
		const int klasar = 3 + q % 3;
		const bool gles = q >= TOFSAR / 2;
		for (int i = 0; i < (gles ? 44 : 120); i++) {
			const int kl = (int)(t.f() * klasar);
			const float kx = klasar > 1 ? (kl / (float)(klasar - 1) - .5f) * 1.15f : 0.f, r = t.g();
			const float kl_l = .72f + .28f * std::fabs(std::sin(kl * 2.3f + q)); // klasarna är olika långa
			const float L = std::min(.985f, kl_l * (.50f + .52f * std::sqrt(t.f())));
			const float xr = klamp(kx * .62f + .30f * r, -.80f, .80f), xt = klamp(kx * .80f + .10f * r * (1.3f - L) + .09f * t.klocka() + .10f * std::sin(q * 1.7f + kl), -.70f, .70f);
			Stra s;
			s.p0 = { x0 + xr * w, .10f * t.f() * t.f(), 0 }, s.p2 = { x0 + xt * w, L, 0 };
			s.p1 = { x0 + klamp(bland(xr, xt, .5f) + .16f * std::sin(q * 2.1f + kl * 1.3f) + .06f * t.klocka(), -.93f, .93f) * w, L * .52f, 0 };
			s.tvar = { 1, 0, 0 };
			s.vag = { .20f * w * (.7f + .5f * t.f()), 0, 0 }, s.per = 6.283f * L * (1.5f + .16f * (q % 4)), s.fas = q * 1.9f + kl * .7f + .5f * t.klocka();
			s.w0 = (2.1f + 1.2f * t.f()) / B, s.w1 = .55f / B;
			s.h = t.f(), s.a = 0;
			const float l = .74f + .42f * t.f();
			s.f0 = V3{ 1, 1, 1 } * (l * .74f), s.f1 = V3{ 1, 1, 1 } * std::min(1.f, l * .98f);
			rita(k, s, 20);
		}
	}
	Bild ut(B, H);
	std::vector<V3> f((size_t)B * H);
	std::vector<float> a((size_t)B * H), z((size_t)B * H);
	const int S = SS * G;
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < B; x++) {
			float n = 0;
			V3 s;
			for (int e = 0; e < S * S; e++) {
				const size_t o = (size_t)(y * S + e / S) * B * S + x * S + e % S;
				if (k.z[o] > -1e8f) {
					const uint16_t *q = &k.c[o * 4];
					const float skug = .62f + .38f * k.z[o];
					s += V3{ (float)q[0], (float)q[1], (float)q[2] } * (skug / 65535.f), n++;
				}
			}
			const size_t o = (size_t)y * B + x;
			a[o] = n / (S * S) * mjuk(0.f, .16f, y / (float)H), f[o] = n > 0 ? s * (1 / n) : V3{};
		}
	}
	std::vector<uint8_t> ok(a.size());
	for (size_t o = 0; o < a.size(); o++) {
		ok[o] = a[o] > .02f;
	}
	for (int varv = 0; varv < 40; varv++) { // färgen fylls ut under det genomskinliga, inom tofsens egen spalt
		std::vector<uint8_t> o2 = ok;
		for (int y = 0; y < H; y++) {
			for (int x = 0; x < B; x++) {
				const size_t o = (size_t)y * B + x;
				if (ok[o]) {
					continue;
				}
				V3 s;
				float n = 0;
				for (int e = 0; e < 9; e++) {
					const int i = x + e % 3 - 1, j = y + e / 3 - 1;
					if (i >= 0 && j >= 0 && i < B && j < H && i / (B / TOFSAR) == x / (B / TOFSAR) && ok[(size_t)j * B + i]) {
						s += f[(size_t)j * B + i], n++;
					}
				}
				if (n > 0) {
					f[o] = s * (1 / n), o2[o] = 1;
				}
			}
		}
		ok = o2;
	}
	for (size_t o = 0; o < a.size(); o++) {
		const V3 g = ok[o] ? f[o] : V3{ .5f, .5f, .5f };
		ut.d[o * 4] = (uint8_t)(till_srgb(g.x) * 255.f + .5f), ut.d[o * 4 + 1] = (uint8_t)(till_srgb(g.y) * 255.f + .5f), ut.d[o * 4 + 2] = (uint8_t)(till_srgb(g.z) * 255.f + .5f), ut.d[o * 4 + 3] = (uint8_t)(a[o] * 255.f + .5f);
	}
	return ut;
}

// ---------------------------------------------------------------- nos, mun, ögon och klor

static Nat slata() {
	Nat sl;
	{ // nostryffeln
		Form f;
		f.k = .0065f;
		f.klot({ 0, .6050f, -.4990f }, { .0176f, .0104f, .0128f });
		f.klot({ 0, .5955f, -.5010f }, { .0098f, .0100f, .0108f });
		for (int s = -1; s < 2; s += 2) {
			f.klot({ s * .0118f, .5995f, -.4985f }, { .0068f, .0088f, .0112f });
		}
		f.op = O_MINUS;
		for (int s = -1; s < 2; s += 2) {
			f.k = .0026f;
			f.klot({ s * .0084f, .6010f, -.5120f }, { .0040f, .0035f, .0085f });
			f.k = .0016f;
			f.klot({ s * .0148f, .5975f, -.5055f }, { .0060f, .0013f, .0080f });
			f.vrid(axelvinkel({ 0, 0, 1 }, s * -.45f));
		}
		f.k = .0018f;
		f.klot({ 0, .5930f, -.5125f }, { .0008f, .0110f, .0042f });
		Nat a = gor(f, f, .0011f, 1500, .00008f, .0005f, .012f, [&](Horn &h) {
			const float g = .5f + .5f * cell3(h.p, .0016f, 9).r;
			satt(h, V3{ .185f, .130f, .115f } * (.80f + .35f * g), 1 / 255.f);
		});
		fast(a, HUVUD);
		sl.lagg(a);
	}
	auto tand = [&](V3 a, V3 b, float ra, float rb, int ben) {
		Form t;
		t.kon(a, b, ra, rb);
		Nat n = gor(t, t, .0009f, 44, .0002f, .0005f, .004f, [&](Horn &h) { satt(h, { .85f, .80f, .70f }, 1 / 255.f); });
		fast(n, ben);
		sl.lagg(n);
	};
	for (int s = -1; s < 2; s += 2) { // hörntänderna
		tand({ s * .0138f, .5760f, -.4735f }, { s * .0134f, .5655f, -.4750f }, .0026f, .0007f, HUVUD);
		tand({ s * .0112f, .5650f, -.4660f }, { s * .0120f, .5752f, -.4690f }, .0023f, .0007f, KAKE);
	}
	for (int s = -1; s < 2; s += 2) { // kindtänderna
		for (int i = 0; i < 3; i++) {
			const float x = s * (.0142f + i * .0018f), z = -.4560f + i * .0115f;
			tand({ x, .5660f, z }, { x * 1.02f, .5742f + i * .0006f, z + .0008f }, .0028f + i * .0004f, .0009f, KAKE);
			tand({ x * 1.10f, .5745f, z - .0060f }, { x * 1.10f, .5678f, z - .0055f }, .0028f + i * .0004f, .0009f, HUVUD);
		}
	}
	for (int i = 0; i < 6; i++) { // framtänderna
		const float x = (i - 2.5f) * .0033f;
		tand({ x, .5650f, -.4722f + x * x * 28 }, { x * 1.05f, .5708f, -.4735f + x * x * 28 }, .0015f, .0011f, KAKE);
		tand({ x * 1.1f, .5760f, -.4825f + x * x * 26 }, { x * 1.1f, .5702f, -.4830f + x * x * 26 }, .0017f, .0012f, HUVUD);
	}
	{ // tungan ligger rak i munnen, shadern böjer ut den över tänderna när den flåsar
		Form f;
		f.k = .010f;
		f.klot({ 0, .5640f, -.402f }, { .0118f, .0040f, .022f });
		f.klot({ 0, .5643f, -.436f }, { .0132f, .0034f, .028f });
		f.klot({ 0, .5641f, -.456f }, { .0126f, .0029f, .014f });
		f.op = O_MINUS;
		f.k = .0045f;
		f.klot({ 0, .5688f, -.434f }, { .0012f, .0028f, .040f });
		Nat t = gor(f, f, .0016f, 1100, .0004f, .001f, .02f, [&](Horn &h) {
			const float g = .5f + .5f * brus3(h.p * 900.f), kant = klamp(std::fabs(h.p.x) / .013f, 0.f, 1.f);
			satt(h, bland(V3{ .74f, .40f, .39f }, V3{ .80f, .47f, .46f }, kant) * (.94f + .09f * g), 4 / 255.f);
		});
		fast(t, KAKE);
		sl.lagg(t);
	}
	for (int s = 0; s < 2; s++) { // ögonen: hela klot, iris och pupill målas i shadern
		const float x = s ? 1.f : -1.f;
		const V3 c{ x * vila::oga.x, vila::oga.y, vila::oga.z };
		std::vector<std::pair<float, float>> pr;
		const float R = vila::OGA_R;
		for (int i = 0; i <= 16; i++) {
			const float a = PI * i / 16;
			pr.push_back({ R * std::sin(a) + 1e-5f, -R * std::cos(a) });
		}
		Nat a = svarv(pr, 28, -1);
		for (Horn &h : a.h) {
			h.u = h.n.x, h.v = h.n.y; // riktningen i ögat
			h.p = h.p + c + h.n * (.0011f * mjuk(.50f, .95f, -h.n.z)); // hornhinnan buktar ut
			satt(h, { h.n.x * .5f + .5f, h.n.y * .5f + .5f, h.n.z * .5f + .5f }, 5 / 255.f);
		}
		fast(a, s ? OGA_H : OGA_V);
		sl.lagg(a);
	}
	for (int k = 0; k < 4; k++) { // klor och trampdynor
		const bool fram = k < 2;
		const float x = (k & 1) ? 1.f : -1.f, Tx = fram ? .080f : .079f, tz = fram ? -.176f : .230f, bz = fram ? 1.f : .94f;
		static const int B[4] = { FV3, FH3, BV3, BH3 };
		Form f, d;
		for (int t = 0; t < 4; t++) {
			static const float U[4] = { -1.f, -.35f, .35f, 1.f };
			const float u = U[t] * bz, ut = std::fabs(U[t]) > .5f ? .0085f : 0.f;
			f.kon({ x * (Tx + u * .0192f), .0125f, tz - .0365f + ut }, { x * (Tx + u * .0198f), .0052f, tz - .0452f + ut }, .0034f, .0014f);
			d.klot({ x * (Tx + u * .0180f), .0040f, tz - .0260f + ut }, { .0062f, .0042f, .0085f });
		}
		d.k = .006f;
		d.klot({ x * Tx, .0040f, tz + .0040f }, { .0130f, .0048f, .0100f });
		d.klot({ x * (Tx - .008f), .0040f, tz + .0080f }, { .0070f, .0046f, .0070f });
		d.klot({ x * (Tx + .008f), .0040f, tz + .0080f }, { .0070f, .0046f, .0070f });
		Nat a = gor(f, f, .0016f, 200, .0005f, .0008f, .01f, [&](Horn &h) { satt(h, bland(V3{ .52f, .43f, .36f }, V3{ .30f, .22f, .18f }, mjuk(.012f, .006f, h.p.y)), 1 / 255.f); });
		a.lagg(gor(d, d, .0026f, 260, .0006f, .001f, .01f, [&](Horn &h) { satt(h, V3{ .26f, .20f, .185f } * (.9f + .2f * cell3(h.p, .002f, 4).r), 1 / 255.f); }));
		fast(a, B[k]);
		sl.lagg(a);
	}
	return sl;
}

// Ögonlocken fälls ner när den blinkar, annars ligger de gömda under ögonbågen. Pälsen lånas från kinden, kanten är bar och mörk.
static void lock(const Karta &k, Nat &pals_, Nat &sl) {
	constexpr int NA = 9, NB = 16;
	const float R = vila::OGA_R;
	for (int s = 0; s < 2; s++) {
		const V3 c{ (s ? 1.f : -1.f) * vila::oga.x, vila::oga.y, vila::oga.z };
		float u0, v0;
		k.f({ .049f, .642f, -.376f }, u0, v0);
		Nat b, rand;
		for (int i = 0; i <= NA + 1; i++) {
			const float v = bland(2.2f, .62f, std::min(1.f, i / (float)NA));
			for (int j = 0; j <= NB; j++) {
				const float u = (j / (float)NB * 2 - 1) * 1.35f, vv = v - (1 - std::cos(u)) * .30f * (i / (float)NA);
				Horn h;
				h.n = { std::sin(u), std::cos(u) * std::sin(vv), -std::cos(u) * std::cos(vv) };
				h.p = c + h.n * (i > NA ? R + .0002f : R + .0014f + .0006f * mjuk(1.1f, .75f, v) * std::cos(u)); // lite tjockare mot kanten
				h.c0[0] = h.c0[1] = (uint8_t)(s ? LOCK_H : LOCK_V), h.c0[2] = 255;
				if (i >= NA) {
					h.c0[3] = i > NA ? 110 : 200;
					satt(h, { .15f, .105f, .09f }, 1 / 255.f);
					rand.h.push_back(h);
				}
				if (i <= NA) {
					h.c0[3] = (uint8_t)bland(100.f, 145.f, i / (float)NA); // lika mörkt som pälsen runt ögat
					h.u = (k.x + u0 + i / (float)NA * 34.f) / AB, h.v = (k.y + v0 + (j / (float)NB - .5f) * 52.f) / AH;
					satt(h, norm(V3{ .35f * std::sin(u), -std::cos(vv), -std::sin(vv) }) * .5f + V3{ .5f, .5f, .5f }, i == NA ? 0.f : .0010f / .012f);
					b.h.push_back(h);
				}
			}
		}
		auto rutor = [&](Nat &m, int rader) {
			for (int i = 0; i < rader; i++) {
				for (int j = 0; j < NB; j++) {
					const uint32_t q = (uint32_t)(i * (NB + 1) + j);
					m.hi.insert(m.hi.end(), { q, q + 1, q + NB + 1, q + 1, q + NB + 2, q + NB + 1 });
				}
			}
		};
		rutor(b, NA);
		rutor(rand, 1);
		pals_.lagg(b);
		sl.lagg(rand);
	}
	// Ett helt stängt öga: huden ligger slät över springan med en smal mörk söm. Den göms i ögat tills locket är nere (hundben.gdshaderinc).
	const Form hel = huvudform(false);
	for (int s = 0; s < 2; s++) {
		constexpr int VARV = 8, RUNT = 28, SOM = 18;
		const float sx = s ? 1.f : -1.f;
		const V3 c{ sx * vila::oga.x, vila::oga.y, vila::oga.z }, fr = norm(V3{ sx * .44f, .02f, -.90f }), u_ = V3{ -.02f * sx, 1, 0 }, up = norm(u_ - fr * dot(u_, fr)), ut = kryss(up, fr) * -sx;
		float u0, v0;
		k.f({ sx * .049f, .642f, -.376f }, u0, v0);
		auto som = [](float a) { const float t = (a - .09f) / 1.02f; return -.27f * std::max(0.f, 1 - t * t); };
		auto pa = [&](float a, float b, float over) { // vinklarna från ögats mitt, som i ogonspringa
			const V3 d = norm(fr + ut * std::tan(a) + up * std::tan(b - .13f * std::fabs(a)));
			float r = R * .8f;
			for (int i = 0; i < 60 && r < .034f; i++) {
				const float v = hel.vid(c + d * r);
				if (v > -.00003f) {
					break;
				}
				r += std::max(.00008f, -v * .8f);
			}
			Horn h;
			h.p = c + d * r;
			h.n = hel.lut(h.p, .0008f);
			h.c0[0] = HUVUD, h.c0[1] = (uint8_t)(s ? LOCK_H : LOCK_V), h.c0[2] = 255;
			h.c0[3] = (uint8_t)(255.f * klamp(skugga(hel, h.p, h.n, .06f), 0.f, 1.f) * (1 - .5f * std::exp(-std::pow((b - som(a)) * .0147f / .0017f, 2.f))));
			h.u = (k.x + u0 + 17.f + b * 24.f) / AB, h.v = (k.y + v0 + a * 24.f) / AH;
			satt(h, kamma(h.p, h.n, K_HUVUD) * .5f + V3{ .5f, .5f, .5f }, 0);
			h.p = h.p + h.n * over;
			return h;
		};
		Nat hud, linje;
		for (int i = 0; i <= VARV; i++) {
			const float ro = i / (float)VARV;
			for (int j = 0; j <= RUNT; j++) {
				const float v = 2 * PI * j / RUNT;
				hud.h.push_back(pa(.09f + 1.16f * ro * std::cos(v), .82f * ro * std::sin(v), bland(.0007f, -.0006f, mjuk(.76f, 1.f, ro))));
			}
		}
		for (int i = 0; i <= SOM; i++) {
			const float t = i / (float)SOM * 2 - 1, a = .09f + .90f * t, bredd = .00075f * std::sqrt(std::max(.02f, 1 - t * t)) / .0147f;
			for (int j = 0; j < 2; j++) {
				Horn h = pa(a, som(a) + (j ? bredd : -bredd), .0011f);
				h.c0[3] = 130;
				satt(h, { .14f, .098f, .085f }, 2 / 255.f); // matt
				linje.h.push_back(h);
			}
		}
		auto rutor = [&](Nat &m, int rader, int per) {
			for (int i = 0; i < rader; i++) {
				for (int j = 0; j < per; j++) {
					const uint32_t q = (uint32_t)(i * (per + 1) + j), w = q + (uint32_t)per + 1;
					m.hi.insert(m.hi.end(), { q, q + 1, w, q + 1, w + 1, w });
				}
			}
		};
		rutor(hud, VARV, RUNT);
		rutor(linje, SOM, 1);
		pals_.lagg(hud);
		sl.lagg(linje);
	}
}

static Nat halsduk(const Form &kropp) { // draperad över halsen och bringan, med knut i nacken
	const V3 X{ 1, 0, 0 }, a{ 0, .440f, -.172f }, b{ 0, .575f, -.282f }, ax = norm(b - a), c = bland(a, b, .50f), fram_ = norm(kryss(ax, X)); // fram_ pekar ut från strupen
	const float luft = .0055f; // pälsen under duken
	Nat m2;
	auto kant = [&](Horn &h, V3 p, V3 mot_, float u, float v, float fall) { // fall = meter till fållen
		h.p = p, h.n = mot_;
		h.u = u, h.v = v;
		ledvikt(h, K_BAL);
		h.c0[3] = 255;
		satt(h, { fall / .02f, 0, 0 }, 6 / 255.f);
	};
	auto yta = [&](int nx, int ny) {
		const uint32_t o = (uint32_t)m2.h.size() - (uint32_t)((nx + 1) * (ny + 1));
		for (int j = 0; j < ny; j++) {
			for (int i = 0; i < nx; i++) {
				const uint32_t q = o + (uint32_t)(j * (nx + 1) + i), r = q + (uint32_t)nx + 1;
				m2.hi.insert(m2.hi.end(), { q, r, q + 1, q + 1, r, r + 1 });
			}
		}
	};
	for (int j = 0; j <= 10; j++) { // bandet, vikt i mjuka veck
		const float s = j / 10.f, h0 = (s - .5f) * .044f;
		for (int i = 0; i <= 64; i++) {
			const float v = 2 * PI * i / 64;
			const V3 r = X * std::sin(v) + fram_ * std::cos(v), q = c + ax * (h0 + .005f * std::sin(v * 2.f + s * 3.f) - .010f * std::cos(v));
			float R = .15f;
			for (int k = 0; k < 80 && kropp.vid(q + r * R) > luft; k++) {
				R -= std::max(.0005f, kropp.vid(q + r * R) - luft + .0004f) * .7f;
			}
			R += .0030f + .0050f * std::sin(s * PI) + .0022f * std::sin(v * 11.f + s * 9.f) * std::sin(s * PI) + .0016f * std::sin(v * 5.f - s * 14.f) + .0012f * std::sin(s * 25.f + v * 2.f);
			Horn h;
			kant(h, q + r * R, r, i / 64.f * 4.4f, s * .44f, .02f);
			m2.h.push_back(h);
		}
	}
	yta(64, 10);
	const V3 strupe = m2.h[(size_t)5 * 65].p; // mitt fram på bandet
	for (int j = 0; j <= 14; j++) { // snibben
		const float s = j / 14.f, br = .070f * std::pow(1 - s, .85f) + .0015f;
		for (int i = 0; i <= 16; i++) {
			const float u = i / 8.f - 1.f, x = u * br;
			V3 q{ x, bland(strupe.y + .006f, strupe.y - .135f, s) + .012f * u * u * (1 - s), strupe.z - .09f };
			for (int k = 0; k < 140 && kropp.vid(q) > luft + .001f; k++) {
				q.z += std::max(.0005f, kropp.vid(q) - luft - .0006f) * .7f;
			}
			q.z -= .0062f + .0040f * std::sin(u * 7.f + s * 2.f) * (1 - s) + .0030f * std::sin(s * 9.f) + .006f * s;
			Horn h;
			kant(h, q, { 0, 0, -1 }, x * 10.f, s * 1.35f, std::min((1 - std::fabs(u)) * br, (1 - s) * .10f));
			m2.h.push_back(h);
		}
	}
	yta(16, 14);
	std::vector<V3> n(m2.h.size()); // riktningar ur ytan själv
	for (size_t k = 0; k < m2.hi.size(); k += 3) {
		const V3 z = kryss(m2.h[m2.hi[k + 1]].p - m2.h[m2.hi[k]].p, m2.h[m2.hi[k + 2]].p - m2.h[m2.hi[k]].p);
		for (int e = 0; e < 3; e++) {
			n[m2.hi[k + (size_t)e]] += z;
		}
	}
	for (size_t k = 0; k < n.size(); k++) {
		const V3 z = norm(n[k], m2.h[k].n);
		m2.h[k].n = dot(z, m2.h[k].n) < 0 ? -z : z;
		float o = 1, l = .004f;
		for (int e = 0; e < 6; e++, l *= 1.7f) {
			o = std::min(o, klamp(kropp.vid(m2.h[k].p + m2.h[k].n * l) / l, 0.f, 1.f));
		}
		m2.h[k].c0[3] = (uint8_t)(90 + 165 * o);
	}
	for (size_t j = 0; j <= 10; j++) { // skarven: samma riktning i början och slutet
		const V3 z = norm(m2.h[j * 65].n + m2.h[j * 65 + 64].n);
		m2.h[j * 65].n = m2.h[j * 65 + 64].n = z;
	}
	Form kn; // knuten i nacken med två öron
	kn.k = .008f;
	V3 nk = c - fram_ * .12f;
	for (int k = 0; k < 120 && kropp.vid(nk) > .013f; k++) {
		nk = nk + fram_ * .0008f;
	}
	kn.klot(nk, { .0135f, .0120f, .0120f });
	kn.kon(nk + V3{ .006f, 0, 0 }, nk + V3{ .040f, .010f, .012f }, .0060f, .0095f);
	kn.kon(nk + V3{ -.006f, 0, 0 }, nk + V3{ -.038f, -.006f, .016f }, .0060f, .0090f);
	Nat k2 = gor(kn, kn, .0036f, 420, .0006f, .0016f, .03f, [&](Horn &h) {
		h.u = h.p.x * 10.f, h.v = h.p.y * 10.f;
		satt(h, { 1, 0, 0 }, 6 / 255.f);
	});
	fast(k2, HALS);
	m2.lagg(k2);
	return m2;
}

// ---------------------------------------------------------------- allt ihop

int main(int antal, char **arg) {
	if (antal < 2) {
		std::printf("skvatt <utmapp> [form]\n");
		return 1;
	}
	const std::string ut = std::string(arg[1]) + "/";
	const bool bara_form = antal > 2 && std::string(arg[2]) == "form";
	std::printf("Skvätt\n");
	g_hel = kroppsform();
	{
		Form h = huvudform();
		h.d[0].k = .034f;
		g_hel.d.insert(g_hel.d.end(), h.d.begin(), h.d.end());
	}
	g_haka = hakform();
	for (int i = 0; i < 2; i++) {
		g_ora[i] = oraform(i ? 1 : -1);
	}
	g_allt = g_hel;
	for (const Form *f : { &g_ora[0], &g_ora[1] }) {
		g_allt.d.insert(g_allt.d.end(), f->d.begin(), f->d.end());
	}
	g_allt.d.push_back(g_haka.d[0]);
	std::vector<Karta> K = kartor();
	std::vector<Karta *> kp;
	for (Karta &q : K) {
		kp.push_back(&q);
	}

	auto delkropp = [&](V3 c, V3 n) {
		if (snitt(c) > .0030f - .0006f && std::fabs(dot(n, SN)) > .97f && g_hel.vid(c) < -.0012f) {
			return -1;
		}
		int b0, b1;
		float w;
		g_hel.vikter(c, .01f, b0, b1, w);
		const float s = c.x > 0 ? 1.f : -1.f;
		if (b0 >= SVANS1 && b0 <= SVANS3) {
			float q, a, r;
			A_svans.hitta(c, q, a, r);
			if (q > .052f) {
				return (int)K_SVANS;
			}
		}
		if (b0 >= FV1 && b0 <= FH3 && (c.y < .262f || (n.x * s < -.20f && c.y < .335f))) {
			return c.x > 0 ? (int)K_FH : (int)K_FV;
		}
		if (b0 >= BV1 && b0 <= BH3 && (c.y < .272f || (n.x * s < -.15f && c.y < .365f))) {
			return c.x > 0 ? (int)K_BH : (int)K_BV;
		}
		return n.z > .72f && c.z > .235f ? (int)K_STUSS : (int)K_BAL;
	};
	Form fk = g_hel, fh = g_hel;
	fk.op = fh.op = O_SNITT, fk.k = fh.k = 0;
	fk.fn([](V3 p) { return snitt(p) - .0030f; }, { 0, .3f, 0 }, 1e6f);
	fh.fn([](V3 p) { return -snitt(p) - .0030f; }, { 0, .62f, -.38f }, 1e6f);
	std::printf("  kroppen\n");
	const Skinn sk = skinn(fk, g_allt, .0064f, 9000, .0016f, .12f, delkropp);
	std::printf("  huvudet\n");
	const Skinn sh = skinn(fh, g_allt, .0021f, 7600, .00034f, .07f, [&](V3 c, V3 n) {
		if (snitt(c) < -.0030f + .0004f && std::fabs(dot(n, SN)) > .97f && g_hel.vid(c) < -.0008f) {
			return -1;
		}
		return (int)K_HUVUD;
	});
	std::printf("  öronen\n");
	Skinn so[2];
	for (int i = 0; i < 2; i++) {
		so[i] = skinn(g_ora[i], g_allt, .0030f, 760, .0010f, .06f, [&](V3 c, V3 n) { return n.x * (i ? 1.f : -1.f) > 0 ? K_OVU + 2 * i : K_OVI + 2 * i; });
		(void)oryta;
	}
	std::printf("  hakan\n");
	const Skinn sq = skinn(g_haka, g_haka, .0022f, 900, .00025f, .03f, [](V3 c, V3 n) { return i_gapet(c) && n.y > -.3f ? (int)K_GAP : (int)K_HAKA; });

	Nat sl = slata(), duk = halsduk(g_hel);
	auto under_duken = [&](V3 p) {
		for (const Horn &q : duk.h) {
			if (langd(q.p - p) < .017f) {
				return true;
			}
		}
		return false;
	};
	auto mala = [&](int fast_del) {
		return [&, fast_del](Horn &h) {
			int del = fast_del;
			if (del < 0) { // vilken ruta: ur platsen i kartan
				const float x = h.u * AB, y = h.v * AH;
				for (int j = 0; j < K_ANTAL; j++) {
					if (x >= K[(size_t)j].x && x < K[(size_t)j].x + K[(size_t)j].b && y >= K[(size_t)j].y && y < K[(size_t)j].y + K[(size_t)j].h) {
						del = j;
					}
				}
			}
			ledvikt(h, del);
			const V3 r = kamma(h.p, h.n, del);
			float skal = pals(h.p, h.n, del).skal * mjuk(.45f, .85f, tathet(h.p, del));
			float d = 1;
			for (const Horn &q : duk.h) {
				d = std::min(d, langd(q.p - h.p));
			}
			skal *= mjuk(.010f, .030f, d);
			satt(h, r * .5f + V3{ .5f, .5f, .5f }, skal / .012f);
		};
	};
	Nat pals_ = kartlagg(sk, kp, AB, AH, mala(-1));
	pals_.lagg(kartlagg(sh, kp, AB, AH, mala(K_HUVUD)));
	for (int i = 0; i < 2; i++) {
		pals_.lagg(kartlagg(so[i], kp, AB, AH, mala(-1)));
	}
	pals_.lagg(kartlagg(sq, kp, AB, AH, mala(K_HAKA)));
	lock(K[K_HUVUD], pals_, sl);
	std::printf("  hela skinnet: %zu trianglar, %zu hörn\n", pals_.hi.size() / 3, pals_.h.size());
	auto dela_farg = [](const Horn &h) { return V3{ h.c1[0] / 255.f * h.c1[0] / 255.f, h.c1[1] / 255.f * h.c1[1] / 255.f, h.c1[2] / 255.f * h.c1[2] / 255.f }; };
	auto slat_farg = [&](const Horn &h) {
		if (h.c1[3] == 5) {
			const float r = std::hypot(h.u, h.v);
			return h.n.z > 0 ? V3{ .2f, .16f, .14f } : (r < .28f ? V3{ .002f, .002f, .002f } : (r < .62f ? V3{ .055f, .022f, .008f } : V3{ .16f, .12f, .10f }));
		}
		return dela_farg(h);
	};
	Visa v;
	Bild bild(AB, AH), har(16, 16);
	Nat hk;
	if (bara_form) {
		v.d.push_back({ &pals_, nullptr, [](const Horn &) { return V3{ .42f, .36f, .30f }; }, 0 });
	} else {
		std::printf("  pälsen\n");
		std::fflush(stdout);
		for (Karta &q : K) {
			q.borja();
		}
		std::map<const Skinn *, int> alla{ { &sk, 1 }, { &sh, 2 }, { &so[0], 3 }, { &so[1], 4 }, { &sq, 5 } };
		size_t n = 0;
		for (const auto &q : alla) {
			for (size_t t = 0; t < q.first->del.size(); t++) { // underullen, var ruta för sig
				(void)t;
			}
		}
		for (const auto &q : alla) {
			const Skinn &s = *q.first;
			std::map<int, Skinn> per; // grunda() behöver färgen per ruta
			for (size_t t = 0; t < s.del.size(); t++) {
				Skinn &w = per[s.del[t]];
				if (w.p.empty()) {
					w.p = s.p, w.n = s.n, w.ao = s.ao;
				}
				w.del.push_back(s.del[t]);
				w.i.insert(w.i.end(), { s.i[t * 3], s.i[t * 3 + 1], s.i[t * 3 + 2] });
			}
			for (const auto &w : per) {
				const int del = w.first;
				grunda(w.second, kp, [del](V3 p) { return hudfarg(p, del); });
			}
		}
		for (const auto &q : alla) {
			n += vaxa(*q.first, K, q.second == 1 ? 4.2f : 4.6f, 100u + (uint32_t)q.second);
		}
		std::printf("    %zu strån\n", n);
		std::fflush(stdout);
		for (Karta &q : K) {
			framkalla(q, bild, .30f, .42f);
		}
		bild.skriv(ut + "hund.rgba");
		har = tofsar();
		har.skriv(ut + "har.rgba");
		std::printf("  håret\n");
		for (const auto &q : alla) {
			kort(hk, *q.first, 200u + (uint32_t)q.second, under_duken);
		}
		std::printf("    %zu kort, %zu trianglar\n", hk.hi.size() / 24, hk.hi.size() / 3);
		v.d.push_back({ &pals_, &bild, nullptr, 0 });
		v.d.push_back({ &hk, &har, dela_farg, 2 });
	}
	v.d.push_back({ &sl, nullptr, slat_farg, 1 });
	v.d.push_back({ &duk, nullptr, [](const Horn &) { return V3{ .50f, .235f, .028f }; }, 1 });
	const float H = PI / 2;
	v.rita(ut + "skvatt_hel.ppm", { 0, .36f, -.02f }, 1.02f, { { H, .03f }, { -.6f, .12f } }, 760, .82f);
	v.rita(ut + "skvatt_huvud.ppm", { 0, .600f, -.385f }, .34f, { { H, 0 }, { PI, .05f }, { PI - .75f, .10f } }, 560, .92f);
	std::ofstream f(ut + "skvatt.dat", std::ios::binary);
	skriv(f, "hund_pals", pals_);
	skriv(f, "hund_slat", sl);
	skriv(f, "hund_duk", duk);
	if (!bara_form) {
		skriv(f, "hund_har", hk);
	}
	return 0;
}
