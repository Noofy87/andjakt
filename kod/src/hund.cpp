#include "hund.h"
#include "hundvila.h"

namespace jakt {


struct M34 {
	float m[12];
};
static V3 mot(const M34 &a, V3 v) {
	return { a.m[0] * v.x + a.m[1] * v.y + a.m[2] * v.z + a.m[3], a.m[4] * v.x + a.m[5] * v.y + a.m[6] * v.z + a.m[7],
		a.m[8] * v.x + a.m[9] * v.y + a.m[10] * v.z + a.m[11] };
}
static M34 lag(Kv q, V3 fran, V3 till, V3 sk = { 1, 1, 1 }) { // vrid kring "fran" och flytta den till "till"
	const V3 x = rot(q, { 1, 0, 0 }) * sk.x, y = rot(q, { 0, 1, 0 }) * sk.y, z = rot(q, { 0, 0, 1 }) * sk.z;
	M34 a = { { x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0 } };
	const V3 r = mot(a, fran);
	a.m[3] = till.x - r.x;
	a.m[7] = till.y - r.y;
	a.m[11] = till.z - r.z;
	return a;
}
static M34 mul(const M34 &a, const M34 &b) {
	M34 r;
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 4; j++) {
			r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j] + (j == 3 ? a.m[i * 4 + 3] : 0.f);
		}
	}
	return r;
}
static M34 kring(V3 led, Kv q, V3 sk = { 1, 1, 1 }) { return lag(q, led, led, sk); }
static Kv axlar(V3 x, V3 y, V3 z) {
	const float t = x.x + y.y + z.z;
	if (t > 0) {
		const float s = std::sqrt(t + 1.f) * 2.f;
		return kvnorm({ (y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, .25f * s });
	}
	if (x.x > y.y && x.x > z.z) {
		const float s = std::sqrt(1.f + x.x - y.y - z.z) * 2.f;
		return kvnorm({ .25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s });
	}
	if (y.y > z.z) {
		const float s = std::sqrt(1.f + y.y - x.x - z.z) * 2.f;
		return kvnorm({ (y.x + x.y) / s, .25f * s, (z.y + y.z) / s, (z.x - x.z) / s });
	}
	const float s = std::sqrt(1.f + z.z - x.x - y.y) * 2.f;
	return kvnorm({ (z.x + x.z) / s, (z.y + y.z) / s, .25f * s, (x.y - y.x) / s });
}
static Kv ram(V3 d, V3 upp) { // -z längs d
	const V3 z = norm(-d), x = norm(kryss(upp, z), { 1, 0, 0 });
	return axlar(x, kryss(z, x), z);
}
static M34 segment(V3 a0, V3 b0, V3 a, V3 b, V3 pol0, V3 pol) {
	return lag(mul(ram(b - a, pol), konj(ram(b0 - a0, pol0))), a0, a);
}
static V3 knaled(V3 a, V3 c, float l1, float l2, V3 pol) { // var leden mellan två ben hamnar
	const V3 ac = c - a;
	float d = klamp(langd(ac), std::fabs(l1 - l2) + .002f, l1 + l2 - .0008f);
	const V3 u = norm(ac, { 0, -1, 0 });
	const float x = (l1 * l1 - l2 * l2 + d * d) / (2 * d), h = std::sqrt(std::max(0.f, l1 * l1 - x * x));
	const V3 n = norm(pol - u * dot(pol, u), { 0, 0, 1 });
	return a + u * x + n * h;
}

Hund::Hund() {
	std::memset(ben, 0, sizeof ben);
	satt({ 1.2f, 0, -3.f }, 0);
	steg(.001f);
}
float Hund::mark(float x, float z) const {
	if (rum && z > vagg_z) {
		return GOLV_RUM;
	}
	if (!rum && std::fabs(x) < BRYGGA_X && z > BRYGGA_FRAM && z < BRYGGA_BAK) {
		return 0;
	}
	return std::max(markhojd(x, z), VATTEN_Y - .16f); // den simmar när det är djupt
}
void Hund::satt(V3 q, float r) {
	p = mal = q;
	p.y = y = mark(q.x, q.z);
	vy = 0;
	rikt = r;
	fart = mal_fart = 0;
}

Lek Hund::onskad() const {
	Lek q{};
	q.svans = .1f + .5f * glad;
	q.vift = .15f + .85f * glad;
	q.gap = gap;
	q.tunga = gap > .3f ? .5f : 0.f;
	const float a = t_gor;
	switch (gor) {
		case HG_STA: q.bryn = .15f; break;
		case HG_SITT:
			q = { -.232f, .62f, -.012f, .52f, -.28f, -.30f, 0, .1f, -.25f, q.vift, gap, q.tunga, .3f, 0, 0, 0, 1, .02f };
			q.luta = .22f * std::sin(t * .37f) * (std::sin(t * .13f) > .3f ? 1.f : 0.f);
			break;
		case HG_NOSA:
			q.brost_h = -.045f;
			q.brost_v = -.13f;
			q.hals = -1.02f;
			q.huvud = .30f + .10f * std::sin(t * 3.1f);
			q.ora = -.1f;
			q.svans = .55f;
			q.vift = .75f;
			q.bryn = -.2f;
			q.gap = 0;
			break;
		case HG_STAND: // stelnar med en tass lyft och svansen rakt ut
			q.brost_h = -.02f;
			q.hals = -.38f;
			q.huvud = .20f;
			q.tass_h = 1;
			q.svans = .05f;
			q.vift = .035f;
			q.ora = .5f;
			q.bryn = -.5f;
			q.gap = 0;
			break;
		case HG_HOPP: {
			const float u = a;
			q.brost_h = u < .16f ? -.09f : .02f;
			q.back_h = u < .16f ? -.11f : 0.f;
			q.brost_v = u < .16f ? -.1f : .35f;
			q.ora = .9f;
			q.svans = .8f;
			q.gap = .5f;
			q.bryn = .4f;
		} break;
		case HG_RETAS: { // sätter sig, lägger huvudet på sned, räcker ut tungan och skrockar så att hela kroppen skakar
			q = { -.232f, .62f, -.012f, .52f, -.24f, -.22f, .34f, .2f, -.1f, .55f, 0, 0, .8f, .0f, 0, 0, 1, .02f };
			const float skratt = mjuk(.35f, .5f, a) * (1 - mjuk(1.75f, 1.95f, a)), sk = .5f + .5f * std::sin(a * 24.f);
			q.gap = skratt * (.45f + .35f * sk);
			q.tunga = skratt * 1.0f;
			q.brost_h -= skratt * .018f * sk;
			q.huvud += skratt * .12f * sk;
			q.blund = skratt * .55f;
			q.luta = .34f * (std::fmod(a, 1.1f) < .55f ? 1.f : .6f);
		} break;
		case HG_GASPA: {
			q = { -.232f, .62f, -.012f, .52f, -.28f, -.30f, 0, 0, -.4f, .05f, 0, 0, -.1f, .15f, 0, 0, 1, .02f };
			const float g = mjuk(.3f, .8f, a) * (1 - mjuk(1.5f, 1.9f, a));
			q.gap = 1.35f * g;
			q.tunga = .75f * g;
			q.blund = std::max(.2f, g);
			q.huvud += .42f * g;
			q.bryn = .7f * g;
			q.ora = -.5f * g;
		} break;
		case HG_BAR: // stolt: huvudet högt
			q.hals = .22f;
			q.huvud = .02f;
			q.svans = .85f;
			q.vift = 1.f;
			q.gap = gap; // så mycket som fågelns hals kräver (hund.gd)
			q.tunga = 0;
			q.bryn = .5f;
			q.ora = .2f;
			break;
		case HG_SKAKA:
			q.hals = -.35f;
			q.huvud = -.1f;
			q.brost_h = -.03f;
			q.blund = 1;
			q.svans = .2f;
			q.vift = 0;
			break;
		case HG_KLAPPAS:
			q.hals = -.05f;
			q.huvud = .32f + .04f * std::sin(t * 1.6f);
			q.luta = .16f * std::sin(t * .9f);
			q.blund = .92f;
			q.ora = -.35f;
			q.svans = .5f;
			q.vift = .9f;
			q.gap = .12f;
			q.bryn = .35f;
			break;
		case HG_SKALL: {
			const float sk = std::exp(-14.f * std::fabs(std::fmod(a, .36f) - .06f));
			q.gap = 1.0f * sk;
			q.hals = .12f + .12f * sk;
			q.huvud = .22f * sk;
			q.brost_h = .012f * sk;
			q.ora = .3f + .4f * sk;
			q.svans = .7f;
			q.bryn = .3f;
		} break;
		case HG_LIGG:
			q = { -.255f, .0f, -.245f, .06f, .10f, -.20f, 0, -.1f, -.55f, q.vift * .5f, gap * .6f, 0, .25f, .15f, 0, 0, 1, 1 };
			break;
		case HG_BUGA:
			q.brost_h = -.19f;
			q.brost_v = -.45f;
			q.back_h = .015f;
			q.hals = .55f;
			q.huvud = .10f;
			q.svans = 1.f;
			q.vift = 1.2f;
			q.fram_ut = .85f;
			q.gap = .55f;
			q.tunga = .5f;
			q.bryn = .7f;
			q.ora = .4f;
			break;
		case HG_VINKA:
			q = { -.232f, .62f, -.006f, .54f, -.24f, -.26f, .12f, .3f, 0, 1, .5f, .4f, .6f, 0, 0, 1.6f + .45f * std::sin(a * 11.f), 1, .02f };
			break;
		default: break;
	}
	return q;
}

void Hund::steg(float dt) {
	dt = klamp(dt, .0005f, .05f);
	t += dt;
	t_gor += dt;
	glad += (mal_glad - glad) * std::min(1.f, dt * 2.5f);
	gap += (mal_gap - gap) * std::min(1.f, dt * 6.f);

	// --- förflyttning ---
	const V3 dit{ mal.x - p.x, 0, mal.z - p.z };
	const float kvar = langd(dit);
	float v = mal_fart;
	const bool still = gor == HG_SITT || gor == HG_RETAS || gor == HG_GASPA || gor == HG_LIGG || gor == HG_BUGA || gor == HG_VINKA || gor == HG_SKAKA || gor == HG_KLAPPAS || gor == HG_STAND;
	if (still || kvar < .04f) {
		v = 0;
	} else {
		v = std::min(v, .18f + kvar * 2.6f); // bromsar in mjukt
	}
	fart += klamp(v - fart, -7.f * dt, 5.f * dt);
	float mal_r = rikt;
	if (kvar > .06f && v > .05f) {
		mal_r = std::atan2(-dit.x, -dit.z);
	} else if (!still || gor == HG_SITT || gor == HG_RETAS || gor == HG_GASPA || gor == HG_VINKA || gor == HG_BUGA || gor == HG_KLAPPAS) { // vänder sig mot det den tittar på
		const float r = std::atan2(-(blick.x - p.x), -(blick.z - p.z));
		float d = std::remainder(r - rikt, 2 * PI);
		if (std::fabs(d) > .35f || sving != 0) {
			mal_r = rikt + (std::fabs(d) > .06f ? d : 0.f);
		}
	}
	const float d = std::remainder(mal_r - rikt, 2 * PI);
	const float maxvrid = 2.4f + 2.6f * std::min(1.f, fart);
	const float vr = klamp(d * 6.f, -maxvrid, maxvrid);
	sving += (vr - sving) * std::min(1.f, dt * 10.f);
	if (std::fabs(d) < .03f && std::fabs(sving) < .1f) {
		sving = 0;
	}
	rikt = std::remainder(rikt + sving * dt, 2 * PI);
	const V3 fram{ -std::sin(rikt), 0, -std::cos(rikt) };
	const float rakt = klamp(1.2f - std::fabs(d) * .8f, .15f, 1.f); // saktar in när den måste vända
	p += fram * (fart * rakt * dt);
	const float my = mark(p.x, p.z), my2 = mark(p.x + fram.x * .25f, p.z + fram.z * .25f), my3 = mark(p.x - fram.x * .25f, p.z - fram.z * .25f);
	if (gor == HG_HOPP && t_gor - dt < .16f && t_gor >= .16f) {
		vy = 3.1f;
	}
	vy -= 9.8f * dt;
	y += vy * dt;
	const float mitt = std::max(my, (my2 + my3) * .5f);
	if (y <= mitt || (vy <= 0 && y - mitt < .06f)) {
		y = mitt < y ? std::max(mitt, y - 2.2f * dt) : std::min(mitt, y + 3.0f * dt);
		vy = 0;
	}
	const bool luft = y > mitt + .07f;
	p.y = y;
	nig += (std::atan2(my2 - my3, .5f) * (luft ? 0.f : .8f) + (luft ? klamp(vy * .16f, -.5f, .5f) : 0.f) - nig) * std::min(1.f, dt * 12.f);

	// --- hållning ---
	const Lek m = onskad();
	const float *mf = (const float *)&m;
	float *lf = (float *)&l;
	const float k = 1.f - std::exp(-dt * (gor == HG_HOPP || gor == HG_SKALL || gor == HG_RETAS ? 22.f : (gor == HG_STAND ? 14.f : 8.f)));
	for (size_t i = 0; i < sizeof(Lek) / sizeof(float); i++) {
		lf[i] += (mf[i] - lf[i]) * k;
	}

	// --- gångarter ---
	const float f = fart * rakt + std::fabs(sving) * .13f;
	auto dra = [&](float &x, float m_) { x += (m_ - x) * std::min(1.f, dt * 7.f); };
	dra(galopp, mjuk(2.3f, 3.1f, f));
	dra(trav, mjuk(.75f, 1.3f, f) * (1 - mjuk(2.3f, 3.1f, f)));
	dra(gang, mjuk(.03f, .15f, f));
	const float hz = bland(bland(1.25f + .75f * std::min(f, 1.2f), 2.35f, trav), 2.75f, galopp);
	fas = std::fmod(fas + dt * hz * (gang > .02f ? 1.f : 0.f), 1.f);
	const float langd_ = f / std::max(hz, .1f); // stegets längd
	const float andas = std::sin(t * (gap > .3f ? 17.f : 2.3f)) * (gap > .3f ? .0035f : .0028f);

	const float studs = gang * (trav * .016f * std::cos(fas * 4 * PI) + galopp * .040f * std::sin(fas * 2 * PI + .7f) + (1 - trav - galopp) * .006f * std::cos(fas * 4 * PI));
	const float vaggar = galopp * .13f * std::sin(fas * 2 * PI);
	const float skak = gor == HG_SKAKA ? mjuk(.05f, .25f, t_gor) * (1 - mjuk(1.0f, 1.35f, t_gor)) : 0.f, sv = std::sin(t * 52.f);
	const float sned = gang * (1 - galopp) * .035f * std::sin(fas * 2 * PI);

	M34 b[HUNDBEN];
	V3 pb = vila::backen + V3{ .30f * sned, l.back_h + studs - (luft ? 0.f : 0.f), 0 };
	V3 pf = vila::brost + V3{ -.30f * sned, l.brost_h + studs * (1 - 2 * galopp) + andas, l.back_h < -.12f ? 0.f : 0.f };
	if (l.platt > .01f && l.fram_ut < .5f) { // sitter: bakdelen in under kroppen
		pb.z -= .085f * l.platt;
		pf.z += .045f * l.platt;
	}
	const Kv qbas = axelvinkel({ 1, 0, 0 }, nig);
	const Kv qb = mul(axelvinkel({ 0, 0, 1 }, sned * 1.6f + skak * .42f * sv), axelvinkel({ 1, 0, 0 }, l.back_v + vaggar));
	const Kv qf = mul(axelvinkel({ 0, 0, 1 }, -sned * 1.6f + skak * .42f * std::sin(t * 52.f - 1.1f)), axelvinkel({ 1, 0, 0 }, l.brost_v - vaggar * .7f + (galopp + trav * .4f) * .05f));
	const V3 vrid_mitt{ 0, .30f, 0 };
	auto lut_ = [&](V3 v_) { return vrid_mitt + rot(qbas, v_ - vrid_mitt); };
	pb = lut_(pb);
	pf = lut_(pf);
	b[HB_BACKEN] = lag(mul(qbas, qb), vila::backen, pb);
	b[HB_BROST] = lag(mul(qbas, qf), vila::brost, pf);
	{ // ryggen spänns mellan bäckenet och bröstet
		const V3 r1 = mot(b[HB_BACKEN], vila::rygg), r2 = mot(b[HB_BROST], vila::rygg);
		const Kv q0 = ram(vila::brost - vila::backen, { 0, 1, 0 });
		b[HB_RYGG] = lag(mul(mul(ram(pf - pb, { 0, 1, 0 }), konj(q0)), axelvinkel({ 0, 0, 1 }, skak * .3f * std::sin(t * 52.f - .5f))), vila::rygg, (r1 + r2) * .5f);
	}

	// --- blicken: ögonen först, sedan huvudet, sist halsen ---
	const Kv yaw = axelvinkel({ 0, 1, 0 }, rikt);
	const V3 bl = rot(konj(yaw), blick - p) - mot(b[HB_BROST], vila::huvud);
	const float by = std::atan2(-bl.x, -bl.z), bn = std::atan2(bl.y, std::sqrt(bl.x * bl.x + bl.z * bl.z));
	const float ser = gor == HG_NOSA || gor == HG_SKAKA || gor == HG_HOPP ? .12f : (gor == HG_STAND ? .8f : 1.f);
	const float my_ = std::fabs(by) < 2.4f ? klamp(by, -1.25f, 1.25f) * ser : 0.f, mn_ = klamp(bn, -.8f, gor == HG_BAR ? .10f : .48f) * ser; // står man nära tittar den upp med ögonen, så att ansiktet syns
	hy += (my_ - hy) * std::min(1.f, dt * 6.5f);
	hn += (mn_ - hn) * std::min(1.f, dt * 6.5f);
	oy += (klamp(by - hy, -.42f, .42f) * ser - oy) * std::min(1.f, dt * 22.f);
	on += (klamp(bn - hn, -.25f, .30f) * ser - on) * std::min(1.f, dt * 22.f);

	const float nick_steg = gang * (.035f * std::cos(fas * 4 * PI) + galopp * .09f * std::sin(fas * 2 * PI + 1.6f));
	const float brostlut = l.brost_v; // huvudet hålls vågrätt även när kroppen lutar
	const Kv qh = mul(axelvinkel({ 0, 1, 0 }, hy * .45f), mul(axelvinkel({ 1, 0, 0 }, l.hals + hn * .35f - brostlut * .25f + nick_steg), axelvinkel({ 0, 0, 1 }, skak * .5f * std::sin(t * 52.f - 1.7f))));
	b[HB_HALS] = mul(b[HB_BROST], kring(vila::hals, qh));
	const Kv qhu = mul(axelvinkel({ 0, 1, 0 }, hy * .55f), mul(axelvinkel({ 1, 0, 0 }, l.huvud + hn * .65f - l.hals * .55f - brostlut * .45f - nick_steg * .8f), axelvinkel({ 0, 0, 1 }, l.luta + skak * .8f * std::sin(t * 52.f - 2.2f))));
	b[HB_HUVUD] = mul(b[HB_HALS], kring(vila::huvud, qhu));
	const float flas = gap > .3f && gor != HG_SKALL && gor != HG_BAR ? .10f * std::sin(t * 17.f) : 0.f;
	const float ka = klamp(l.gap + flas * std::min(1.f, l.gap * 2.f), 0.f, 1.4f) * .46f;
	b[HB_KAKE] = mul(b[HB_HUVUD], kring(vila::kake, axelvinkel({ 1, 0, 0 }, -ka)));
	tunga_ut = klamp(l.tunga, 0.f, 1.2f) * (1 + flas * 1.2f); // den böjs över tänderna i spel/shader/hund.gdshader
	b[HB_TUNGA] = b[HB_KAKE];
	// ögonen
	blink -= dt;
	if (blink < 0) {
		blinkar = .16f;
		blink = 1.6f + 3.6f * s.f();
	}
	blinkar = std::max(0.f, blinkar - dt);
	const float lock = std::max(std::max(.13f, l.blund), blinkar > 0 ? std::sin(blinkar / .16f * PI) : 0.f);
	for (int h = 0; h < 2; h++) {
		const float sx = h ? 1.f : -1.f;
		const V3 oga{ vila::oga.x * sx, vila::oga.y, vila::oga.z }, bryn{ vila::bryn.x * sx, vila::bryn.y, vila::bryn.z };
		b[HB_OGA_V + h] = mul(b[HB_HUVUD], kring(oga, mul(axelvinkel({ 0, 1, 0 }, oy), axelvinkel({ 1, 0, 0 }, on))));
		b[HB_LOCK_V + h] = mul(b[HB_HUVUD], kring(oga, axelvinkel({ 1, 0, 0 }, -1.32f * lock + on * .5f * (1 - lock))));
		const float br = l.bryn + .25f * klamp(on * 4.f, -1.f, 1.f) + (h ? .22f : -.12f) * std::sin(t * .8f) * .5f;
		b[HB_BRYN_V + h] = mul(b[HB_HUVUD], lag(axelvinkel({ 0, 0, 1 }, sx * -.16f * br), bryn, bryn + V3{ 0, .0052f * br, -.0006f * br }));
	}

	// --- öronen gungar efter huvudet ---
	const V3 hp = p + rot(yaw, mot(b[HB_HUVUD], vila::huvud)), hv = (hp - huvud_p) * (1.f / dt);
	const V3 ha = dt < .049f && langd(hp - huvud_p) < .3f ? (hv - huvud_v) * (1.f / dt) : V3{};
	huvud_p = hp;
	huvud_v = hv;
	const V3 al = rot(konj(yaw), V3{ klamp(ha.x, -60.f, 60.f), klamp(ha.y, -60.f, 60.f), klamp(ha.z, -60.f, 60.f) });
	const V3 vl = rot(konj(yaw), hv);
	for (int h = 0; h < 2; h++) {
		const float sx = h ? 1.f : -1.f;
		const float dr_v = al.z * 1.1f + vl.z * -2.2f, dr_f = -al.y * 1.0f - vl.y * 5.f + l.ora * 34.f + skak * 260.f * std::sin(t * 52.f - 2.6f) * sx;
		ora_dv[h] += (dr_v - ora_v[h] * 95.f - ora_dv[h] * 9.f) * dt;
		ora_df[h] += (dr_f - ora_f[h] * 95.f - ora_df[h] * 9.f) * dt;
		ora_v[h] = klamp(ora_v[h] + ora_dv[h] * dt, -.9f, .9f);
		ora_f[h] = klamp(ora_f[h] + ora_df[h] * dt, -.18f, 1.5f);
		const V3 o1{ vila::ora.x * sx, vila::ora.y, vila::ora.z }, o2{ vila::ora2.x * sx, vila::ora2.y, vila::ora2.z };
		// örat hänger rakt ner även när huvudet lutar
		const float hang = klamp(l.huvud + l.hals + hn, -1.f, 1.f) * -.55f;
		b[HB_ORA_V + h * 2] = mul(b[HB_HUVUD], kring(o1, mul(axelvinkel({ 0, 0, 1 }, sx * ora_f[h]), axelvinkel({ 1, 0, 0 }, -ora_v[h] + hang))));
		b[HB_ORA_V2 + h * 2] = mul(b[HB_ORA_V + h * 2], kring(o2, mul(axelvinkel({ 0, 0, 1 }, sx * (ora_f[h] * .5f + ora_df[h] * -.012f)), axelvinkel({ 1, 0, 0 }, -ora_v[h] * .7f + ora_dv[h] * .012f))));
	}

	// --- svansen ---
	const float vf = 9.f + 9.f * glad, va = l.vift * .62f;
	auto sva = [&](float amp, float fas_, float lyft) { return mul(axelvinkel({ 0, 1, 0 }, va * amp * std::sin(t * vf - fas_)), axelvinkel({ 1, 0, 0 }, lyft)); };
	b[HB_SVANS1] = mul(b[HB_BACKEN], kring(vila::svans1, sva(1.f, 0.f, -l.back_v * .5f + (l.svans - .3f) * .9f)));
	b[HB_SVANS2] = mul(b[HB_SVANS1], kring(vila::svans2, sva(.55f, .8f, (l.svans - .3f) * .35f)));
	b[HB_SVANS3] = mul(b[HB_SVANS2], kring(vila::svans3, sva(.45f, 1.5f, (l.svans - .3f) * .25f)));

	// --- benen ---
	const float simmar = mjuk(VATTEN_Y - .02f, VATTEN_Y - .12f, y);
	for (int i = 0; i < 4; i++) { // 0 vänster fram, 1 höger fram, 2 vänster bak, 3 höger bak
		const bool bak = i >= 2;
		const float sx = i & 1 ? 1.f : -1.f;
		static const float G[4] = { .25f, .75f, 0.f, .5f }, T[4] = { 0.f, .5f, .5f, 0.f }, L[4] = { .52f, .42f, .10f, 0.f };
		float fs = bland(bland(G[i], T[i], trav), L[i], galopp);
		const float duty = bland(bland(.64f, .50f, trav), .30f, galopp);
		const float u = std::fmod(fas + fs, 1.f);
		float dz, lyft, vik;
		if (u < duty) { // i marken: tassen står still medan kroppen går förbi
			dz = (u / duty - .5f) * langd_ * duty;
			lyft = vik = 0;
			if (!tassar[i] && gang > .3f) {
				stegnr++;
			}
			tassar[i] = true;
		} else {
			const float w = (u - duty) / (1 - duty);
			dz = (.5f - (w * w * (3 - 2 * w))) * langd_ * duty;
			lyft = std::sin(w * PI) * (.035f + .045f * trav + .085f * galopp);
			vik = std::sin(w * PI) * (.6f + .5f * trav + .7f * galopp);
			tassar[i] = false;
		}
		dz *= gang;
		lyft *= gang;
		vik *= gang;
		if (luft) {
			dz = bak ? .13f : -.12f;
			lyft = .06f + y - mitt;
			vik = .5f;
		}
		if (simmar > 0) {
			dz = bland(dz, .09f * std::sin(t * 11.f + fs * 2 * PI), simmar);
			lyft = bland(lyft, .10f + .05f * std::cos(t * 11.f + fs * 2 * PI), simmar);
			vik = bland(vik, .7f, simmar);
		}
		const V3 fr = rot(qbas, { 0, 0, 1 });
		const V3 grund = V3{ 0, (bak ? my3 : my2) - my, 0 } * (luft ? 0.f : .5f);
		if (!bak) {
			const V3 bog = mot(b[HB_BROST], { vila::bog.x * sx, vila::bog.y, vila::bog.z });
			const float tl = klamp(i ? l.tass_h : l.tass_v, 0.f, 2.2f);
			V3 tass = V3{ vila::framtass.x * sx, 0, vila::framtass.z - .20f * l.fram_ut + (l.platt > .5f && l.fram_ut < .5f ? .020f : 0.f) } + fr * dz + V3{ 0, lyft, 0 } + grund;
			tass += V3{ 0, .15f * std::min(tl, 1.f) + .16f * std::max(0.f, tl - 1.f), -.035f * tl };
			vik += std::min(tl, 1.f) * 1.1f - std::max(0.f, tl - 1.f) * 1.3f;
			vik *= 1.f - .5f * l.fram_ut;
			const float plan = l.fram_ut; // underarmen platt mot marken
			V3 hl = tass + rot(axelvinkel({ 1, 0, 0 }, vik), bland(vila::handled - vila::framtass, V3{ 0, .030f, .085f }, plan) * V3{ 1, 1, 1 }.x);
			hl.x = tass.x;
			const V3 ab = knaled(bog, hl, langd(vila::armbage - vila::bog), langd(vila::handled - vila::armbage), { 0, -.2f, 1 });
			const V3 b0{ vila::bog.x * sx, vila::bog.y, vila::bog.z }, a0{ vila::armbage.x * sx, vila::armbage.y, vila::armbage.z }, h0{ vila::handled.x * sx, vila::handled.y, vila::handled.z },
					t0{ vila::framtass.x * sx, vila::framtass.y, vila::framtass.z };
			// handleden kan inte ligga längre bort än benet räcker
			const V3 hl2 = ab + norm(hl - ab) * langd(vila::handled - vila::armbage);
			const int n = HB_FV1 + i * 3;
			b[n] = segment(b0, a0, bog, ab, { 0, 0, -1 }, { 0, 0, -1 });
			b[n + 1] = segment(a0, h0, ab, hl2, { 0, 0, -1 }, { 0, 0, -1 });
			b[n + 2] = segment(h0, t0, hl2, hl2 + (tass - hl), { 0, 0, -1 }, bland(V3{ 0, 0, -1 }, V3{ 0, 1, 0 }, plan * .9f));
		} else {
			const int j = i - 2;
			const V3 hoft = mot(b[HB_BACKEN], { vila::hoft.x * sx, vila::hoft.y, vila::hoft.z });
			const V3 tass_sta = V3{ vila::baktass.x * sx, 0, vila::baktass.z } + fr * dz + V3{ 0, lyft, 0 } + grund;
			const V3 tass_sitt = V3{ (vila::baktass.x + .030f) * sx, .012f, -.020f + (l.fram_ut > .5f ? .10f : 0.f) } + grund;
			const V3 tass = bland(tass_sta, tass_sitt, l.platt);
			const V3 has_sta = tass + rot(axelvinkel({ 1, 0, 0 }, vik * .8f), vila::has - vila::baktass) * 1.f;
			const V3 has_sitt = tass + V3{ -.010f * sx, .022f, .112f };
			V3 hs = bland(has_sta, has_sitt, l.platt);
			const V3 h0{ vila::hoft.x * sx, vila::hoft.y, vila::hoft.z }, k0{ vila::kna.x * sx, vila::kna.y, vila::kna.z }, s0{ vila::has.x * sx, vila::has.y, vila::has.z },
					t0{ vila::baktass.x * sx, vila::baktass.y, vila::baktass.z };
			const V3 kn = knaled(hoft, hs, langd(vila::kna - vila::hoft), langd(vila::has - vila::kna), V3{ sx * (.10f + .45f * l.platt), .1f + .5f * l.platt, -1 });
			const V3 hs2 = kn + norm(hs - kn) * langd(vila::has - vila::kna);
			const int n = HB_BV1 + j * 3;
			b[n] = segment(h0, k0, hoft, kn, { 0, 0, -1 }, { 0, .001f, -1 });
			b[n + 1] = segment(k0, s0, kn, hs2, { 0, 0, -1 }, bland(V3{ 0, 0, -1 }, V3{ 0, -.7f, -1 }, l.platt));
			b[n + 2] = segment(s0, t0, hs2, hs2 + (tass - hs), { 0, 0, -1 }, bland(V3{ 0, 0, -1 }, V3{ 0, 1, 0 }, l.platt));
		}
	}
	std::memcpy(ben, b, sizeof ben);

	const V3 mu = mot(b[HB_HUVUD], vila::mun);
	const V3 z = mot(b[HB_HUVUD], vila::mun + V3{ 0, 0, 1 }) - mu, yy = mot(b[HB_HUVUD], vila::mun + V3{ 0, 1, 0 }) - mu;
	mun.p = p + rot(yaw, mu);
	mun.q = kvnorm(mul(yaw, axlar(kryss(yy, z), yy, z)));
}

void Hund::ut(float *w) const {
	const Kv q = axelvinkel({ 0, 1, 0 }, rikt);
	for (int k = 0; k < 2; k++) {
		const Pose o = k ? mun : Pose{ p, q };
		const V3 x = rot(o.q, { 1, 0, 0 }), y_ = rot(o.q, { 0, 1, 0 }), z = rot(o.q, { 0, 0, 1 });
		const float m[12] = { x.x, x.y, x.z, y_.x, y_.y, y_.z, z.x, z.y, z.z, o.p.x, o.p.y, o.p.z };
		std::memcpy(w + k * 12, m, sizeof m);
	}
	w[24] = fart;
	w[25] = (float)stegnr;
	w[26] = langd(V3{ mal.x - p.x, 0, mal.z - p.z }) < .12f ? 1.f : 0.f; // framme
	w[27] = (float)gor;
	w[28] = t_gor;
	w[29] = mark(p.x, p.z);
	w[30] = p.y < VATTEN_Y - .03f ? 1.f : 0.f; // i vattnet
	w[31] = huvud_p.x;
	w[32] = huvud_p.y;
	w[33] = huvud_p.z;
	w[34] = tunga_ut;
}

} // namespace jakt
