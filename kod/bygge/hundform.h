// Skvätts kropp: måtten är tagna ur ett foto av en springer spaniel i profil och ett rakt framifrån.
#pragma once
#include "../src/hundvila.h"
#include "djur.h"

namespace hundform {
using namespace djur;

enum { BACKEN, RYGG, BROST, HALS, HUVUD, KAKE, ORA_V, ORA_V2, ORA_H, ORA_H2, SVANS1, SVANS2, SVANS3, BRYN_V, BRYN_H, FV1, FV2, FV3, FH1, FH2, FH3, BV1, BV2, BV3, BH1, BH2, BH3, TUNGA, OGA_V, OGA_H, LOCK_V, LOCK_H };

inline const Snitt &skalle() { // z framifrån och bakåt, i meter
	static const Snitt s{
		{ { { -.5010f, .6100f }, { -.4919f, .6203f }, { -.4706f, .6337f }, { -.4492f, .6433f }, { -.4407f, .6512f }, { -.4321f, .6650f }, { -.4265f, .6780f }, { -.4180f, .6885f }, { -.4065f, .6957f }, { -.3852f, .7000f },
				{ -.3638f, .7020f }, { -.3467f, .7028f }, { -.3297f, .7016f }, { -.3168f, .6965f }, { -.3040f, .6860f }, { -.2912f, .6720f }, { -.2784f, .6550f }, { -.2620f, .6300f } } },
		{ { { -.5010f, .5905f }, { -.4975f, .5815f }, { -.4919f, .5722f }, { -.4791f, .5635f }, { -.4578f, .5612f }, { -.4321f, .5612f }, { -.4200f, .5624f }, { -.4120f, .5638f }, { -.4060f, .5618f }, { -.3980f, .5560f }, { -.3880f, .5517f }, { -.3770f, .5510f },
				{ -.3638f, .5540f }, { -.3467f, .5610f }, { -.3297f, .5700f }, { -.3100f, .5820f }, { -.2900f, .5950f }, { -.2620f, .6100f } } },
		{ { { -.5010f, .0165f }, { -.4950f, .0222f }, { -.4850f, .0270f }, { -.4700f, .0306f }, { -.4500f, .0318f }, { -.4330f, .0332f }, { -.4200f, .0372f }, { -.4065f, .0435f }, { -.3900f, .0494f }, { -.3700f, .0534f },
				{ -.3500f, .0550f }, { -.3300f, .0540f }, { -.3100f, .0496f }, { -.2900f, .0425f }, { -.2620f, .0250f } } },
		{ { { -.5010f, .6000f }, { -.4800f, .5850f }, { -.4500f, .5860f }, { -.4300f, .5920f }, { -.4100f, .6050f }, { -.3900f, .6200f }, { -.3600f, .6320f }, { -.3300f, .6360f }, { -.2900f, .6350f }, { -.2620f, .6200f } } },
		{ { { -.5000f, 2.2f }, { -.4700f, 2.5f }, { -.4400f, 2.4f }, { -.4100f, 2.2f }, { -.3500f, 2.35f }, { -.2800f, 2.0f } } },
		{ { { -.5000f, 2.3f }, { -.4700f, 3.1f }, { -.4300f, 3.0f }, { -.4000f, 2.5f }, { -.3600f, 2.1f }, { -.2800f, 2.0f } } }, -.5010f, -.2620f
	};
	return s;
}
inline const Snitt &balen() {
	static const Snitt s{
		{ { { -.2850f, .3700f }, { -.2720f, .4080f }, { -.2500f, .4400f }, { -.2000f, .4660f }, { -.1500f, .4740f }, { -.1000f, .4730f }, { -.0400f, .4680f }, { .0300f, .4640f }, { .0900f, .4630f }, { .1500f, .4640f },
				{ .2000f, .4600f }, { .2500f, .4470f }, { .2850f, .4260f }, { .3050f, .3980f } } },
		{ { { -.2850f, .3300f }, { -.2720f, .3000f }, { -.2500f, .2720f }, { -.2000f, .2500f }, { -.1500f, .2420f }, { -.1000f, .2400f }, { -.0400f, .2470f }, { .0300f, .2650f }, { .0900f, .2870f }, { .1500f, .3050f },
				{ .2000f, .3140f }, { .2500f, .3220f }, { .2850f, .3380f }, { .3050f, .3650f } } },
		{ { { -.2850f, .0150f }, { -.2720f, .0420f }, { -.2500f, .0620f }, { -.2000f, .0770f }, { -.1500f, .0830f }, { -.1000f, .0870f }, { -.0400f, .0900f }, { .0300f, .0865f }, { .0900f, .0790f }, { .1500f, .0745f },
				{ .2000f, .0755f }, { .2500f, .0680f }, { .2850f, .0480f }, { .3050f, .0200f } } },
		{ { { -.2850f, .3500f }, { -.2300f, .3600f }, { -.1500f, .3640f }, { -.0400f, .3640f }, { .0600f, .3750f }, { .1500f, .3920f }, { .2300f, .3920f }, { .3050f, .3820f } } },
		{ { { -.2800f, 2.0f }, { -.1500f, 1.95f }, { .0000f, 2.1f }, { .1500f, 2.3f }, { .2800f, 2.0f } } },
		{ { { -.2800f, 2.0f }, { -.1500f, 1.95f }, { .0000f, 2.05f }, { .1500f, 2.1f }, { .2800f, 2.0f } } }, -.2850f, .3050f
	};
	return s;
}
inline const Snitt &haka() { // underkäken
	static const Snitt s{
		{ { { -.4775f, .5660f }, { -.4700f, .5700f }, { -.3550f, .5740f } } },
		{ { { -.4775f, .5605f }, { -.4740f, .5560f }, { -.4650f, .5530f }, { -.4500f, .5512f }, { -.4250f, .5500f }, { -.4050f, .5498f }, { -.3850f, .5530f }, { -.3550f, .5630f } } },
		{ { { -.4775f, .0050f }, { -.4740f, .0108f }, { -.4650f, .0156f }, { -.4500f, .0194f }, { -.4300f, .0232f }, { -.4100f, .0282f }, { -.3900f, .0345f }, { -.3550f, .0350f } } },
		{ { { -.4775f, .5635f }, { -.4600f, .5640f }, { -.3550f, .5680f } } }, { { { -.48f, 2.6f }, { -.35f, 2.6f } } }, { { { -.48f, 2.2f }, { -.35f, 2.2f } } }, -.4775f, -.3550f
	};
	return s;
}

// Ögats öppning: en mandel i en skål runt ögat, snett utåt. Ger avståndet till öppningens kant (minus inne i öppningen).
inline float ogonspringa(V3 p, float s) { // s = -1 vänster, 1 höger
	const V3 c{ vila::oga.x * s, vila::oga.y, vila::oga.z }, q = p - c;
	const V3 fr = norm(V3{ s * .44f, .02f, -.90f }), up = norm(V3{ -.02f * s, 1, 0 } - fr * dot(V3{ -.02f * s, 1, 0 }, fr)), ut = kryss(up, fr) * -s; // ut = mot tinningen
	const float r = langd(q), f = dot(q, fr);
	if (f < r * .1f) {
		return .02f;
	}
	const float a = std::atan2(dot(q, ut), f), b = std::atan2(dot(q, up), f) + .13f * std::fabs(a); // båda ögonvrårna lite lägre: snäll blick
	const float A = a > 0 ? .98f : .80f, t = a / A, h = b > 0 ? .62f * std::max(0.f, 1 - std::pow(std::fabs(t), 2.5f)) : .50f * std::max(0.f, 1 - t * t);
	const float d1 = std::fabs(b) - h, d2 = std::fabs(a) - A;
	return std::max(std::max(std::max(d1 * .92f, d2) * r, vila::OGA_R * .80f - r), r - vila::OGA_R - .0056f);
}

inline Form huvudform(bool springor = true) {
	Form f;
	f.ben = HUVUD;
	f.fn([](V3 p) { return skalle().vid(p); }, { 0, .628f, -.385f }, .150f);
	for (int i = -1; i < 2; i += 2) {
		const float s = (float)i;
		f.op = O_PLUS;
		f.k = .014f;
		f.klot({ s * .0275f, .6740f, -.4075f }, { .0170f, .0085f, .0110f }); // ögonbågen
		f.k = .009f;
		f.klot({ vila::oga.x * s, vila::oga.y, vila::oga.z }, vila::OGA_R + .0023f); // ögonlocken
		f.k = .020f;
		f.kon({ s * .0370f, .6300f, -.4220f }, { s * .0500f, .6400f, -.3650f }, .0070f, .0110f); // okbågen
		f.k = .011f;
		f.klot({ s * .0225f, .5790f, -.4640f }, { .0105f, .0165f, .0290f }); // läppen
		f.k = .010f;
		f.klot({ s * .0290f, .5690f, -.4180f }, { .0075f, .0085f, .0150f }); // mungipan
		f.op = O_MINUS;
		f.k = .012f;
		f.kon({ s * .0218f, .6470f, -.4290f }, { s * .0255f, .6300f, -.4430f }, .0012f, .0006f); // tårfåran
		if (springor) {
			f.k = .0012f;
			f.fn([s](V3 p) { return ogonspringa(p, s); }, { vila::oga.x * s, vila::oga.y, vila::oga.z }, .017f);
		}
	}
	f.op = O_MINUS;
	f.k = .013f;
	f.klot({ 0, .6790f, -.4370f }, { .0050f, .0170f, .0120f }); // fåran i pannan
	f.k = .004f;
	f.klot({ 0, .5655f, -.4530f }, { .0205f, .0125f, .0360f }); // munhålan
	f.op = O_PLUS;
	return f;
}

inline void benform(Form &f, int s, bool fram, bool nere) { // nere = bara det som ligger under armbågen eller knät
	const float x = (float)s;
	auto P = [x](float a, float b, float c) { return V3{ a * x, b, c }; };
	const int F = s > 0 ? FH1 : FV1, B = s > 0 ? BH1 : BV1;
	const float Tx = fram ? .080f : .079f, tz = fram ? -.176f : .230f;
	if (fram) {
		if (!nere) {
			f.k = .040f, f.ben = F;
			f.klot(P(.060f, .392f, -.152f), { .032f, .070f, .048f }); // skulderbladet
			f.klot(P(.066f, .335f, -.158f), { .030f, .062f, .044f });
			f.k = .024f;
			f.kon(P(.071f, .325f, -.160f), P(.079f, .238f, -.131f), .033f, .0275f);
		}
		f.k = .012f, f.ben = F + 1;
		f.klot(P(.078f, .240f, -.111f), { .0130f, .0185f, .0150f }); // armbågen
		f.kon(P(.080f, .232f, -.131f), P(.080f, .150f, -.141f), .0265f, .0205f);
		f.kon(P(.080f, .150f, -.141f), P(.080f, .097f, -.148f), .0205f, .0180f);
		f.k = .007f;
		f.klot(P(.080f, .093f, -.1500f), .0198f);
		f.klot(P(.080f, .083f, -.1325f), { .0065f, .0075f, .0065f }); // sporren
		f.ben = F + 2;
		f.kon(P(.080f, .086f, -.151f), P(.080f, .036f, -.164f), .0172f, .0186f);
	} else {
		if (!nere) {
			f.k = .048f, f.ben = B;
			f.klot(P(.058f, .348f, .208f), { .040f, .088f, .074f }); // låret
			f.k = .030f;
			f.klot(P(.071f, .288f, .186f), { .030f, .056f, .056f });
			f.k = .024f;
			f.kon(P(.070f, .335f, .195f), P(.083f, .256f, .156f), .046f, .0335f);
		}
		f.k = .016f, f.ben = B + 1;
		f.kon(P(.084f, .250f, .154f), P(.081f, .180f, .212f), .0325f, .0215f);
		f.kon(P(.081f, .180f, .212f), P(.080f, .124f, .258f), .0215f, .0150f);
		f.k = .010f;
		f.klot(P(.080f, .122f, .2690f), { .0125f, .0180f, .0120f }); // hasen
		f.ben = B + 2;
		f.kon(P(.080f, .114f, .2610f), P(.079f, .038f, .2440f), .0162f, .0172f);
	}
	const float bz = fram ? 1.f : .94f;
	f.k = .010f;
	f.klot(P(Tx, .0215f, tz + .001f), { .0250f * bz, .0190f, .0300f });
	for (int t = 0; t < 4; t++) { // tårna: de två mittersta längst fram, välvda knogar
		static const float U[4] = { -1.f, -.35f, .35f, 1.f };
		const float u = U[t] * bz, ut = std::fabs(U[t]) > .5f ? .0085f : 0.f;
		f.k = .0060f;
		f.klot(P(Tx + u * .0168f, .0270f, tz - .0140f + ut), { .0086f, .0092f, .0125f });
		f.k = .0035f;
		f.klot(P(Tx + u * .0190f, .0160f, tz - .0275f + ut), { .0092f, .0125f, .0150f });
	}
}
inline void svansform(Form &f) {
	f.k = .020f, f.ben = SVANS1;
	f.kon({ 0, .428f, .268f }, vila::svans2, .0225f, .0145f);
	f.k = .010f, f.ben = SVANS2;
	f.kon(vila::svans2, vila::svans3, .0145f, .0105f);
	f.ben = SVANS3;
	f.kon(vila::svans3, { 0, .650f, .4370f }, .0105f, .0055f);
}
inline void halsform(Form &f) {
	f.k = .050f, f.ben = HALS;
	f.kon({ 0, .438f, -.150f }, { 0, .628f, -.283f }, .058f, .0380f);
	f.kon({ 0, .400f, -.215f }, { 0, .596f, -.307f }, .058f, .0390f);
}
inline Form kroppsform() {
	Form f;
	f.ben = RYGG;
	f.fn([](V3 p) { return balen().vid(p); }, { 0, .365f, .010f }, .330f);
	halsform(f);
	for (int s = -1; s < 2; s += 2) {
		benform(f, s, true, false);
		benform(f, s, false, false);
	}
	svansform(f);
	return f;
}
struct Oramatt {
	Rad zc, hw, x;
};
inline const Oramatt &oramatt() { // efter fotot: höjd -> mitt, halva bredden, avstånd från huvudets mitt
	static const Oramatt m{
		{ { { .5360f, -.3120f }, { .5550f, -.3085f }, { .5750f, -.3045f }, { .6000f, -.3025f }, { .6200f, -.3015f }, { .6400f, -.3035f }, { .6650f, -.3100f }, { .6830f, -.3170f }, { .6920f, -.3190f } } },
		{ { { .5360f, .0010f }, { .5400f, .0100f }, { .5550f, .0240f }, { .5750f, .0345f }, { .6000f, .0410f }, { .6200f, .0425f }, { .6400f, .0420f }, { .6650f, .0385f }, { .6830f, .0300f }, { .6920f, .0180f } } },
		{ { { .5360f, .0670f }, { .5550f, .0690f }, { .5800f, .0700f }, { .6100f, .0690f }, { .6400f, .0650f }, { .6600f, .0590f }, { .6720f, .0510f }, { .6830f, .0390f }, { .6920f, .0290f } } }
	};
	return m;
}
inline float oryta(float y, float z) { // hur långt ut örat ligger, det kröker sig runt kinden
	const Oramatt &m = oramatt();
	const float t = klamp((z - m.zc(y)) / std::max(m.hw(y), .004f), -1.2f, 1.2f);
	return m.x(y) - .0085f * std::max(0.f, -t) * std::max(0.f, -t) * steg(.70f, .62f, y) - .0060f * std::max(0.f, t) * std::max(0.f, t) + .0022f * std::sin(z * 190.f + y * 60.f) * steg(.66f, .58f, y);
}
inline Form oraform(int s) {
	Form f;
	f.ben = s > 0 ? ORA_H : ORA_V;
	f.fn([s](V3 p) {
		const Oramatt &m = oramatt();
		const float x = p.x * s, y = klamp(p.y, .5362f, .6918f), hw = m.hw(y), t = std::fabs(p.z - m.zc(y)) - hw, th = .0030f + .0016f * steg(.62f, .69f, y);
		const float a = (t + th) * .72f, b = std::fabs(x - oryta(y, p.z)) - th * 0.f, e = std::max(std::max(.5362f - p.y, p.y - .6918f), 0.f);
		const float u = std::max(a, 0.f);
		return (std::sqrt(u * u + b * b + e * e) - th) * .9f + std::min(0.f, std::max(a, b - th)) * 0.f;
	}, { s * .064f, .614f, -.308f }, .092f);
	return f;
}
inline Form hakform() {
	Form f;
	f.ben = KAKE;
	f.fn([](V3 p) { return haka().vid(p); }, { 0, .560f, -.416f }, .078f);
	f.op = O_MINUS;
	f.k = .004f;
	f.klot({ 0, .5765f, -.430f }, { .0150f, .0125f, .0430f });
	return f;
}
} // namespace hundform
