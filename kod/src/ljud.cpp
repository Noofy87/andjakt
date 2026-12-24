#include "ljud.h"
#if defined(__SSE__) || defined(__x86_64__)
#include <immintrin.h>
#define JAKT_SSE 1
#elif defined(__aarch64__)
#include <arm_neon.h>
#define JAKT_NEON 1
#endif

namespace jakt {

void tysta_denormaler() {
#ifdef JAKT_SSE
	_mm_setcsr(_mm_getcsr() | 0x8040);
#elif defined(__aarch64__)
	uint64_t f;
	__asm__ __volatile__("mrs %0, fpcr" : "=r"(f));
	__asm__ __volatile__("msr fpcr, %0" : : "r"(f | (1ull << 24)));
#endif
}

Ljud::Ljud() {
	for (auto &k : kl) {
		k.store(nullptr);
	}
	for (int i = 0; i < B_ANTAL; i++) {
		vol[i].store(1.f);
		volnu[i] = 1.f;
	}
	ekobuf.assign(EKO_N, 0.f);
}

bool Ljud::satt_oron(const int16_t *d, int antal) {
	if (antal != ORON_EL * ORON_AZ * 2 * ORON) {
		return false;
	}
	oron.resize(antal);
	for (int i = 0; i < antal; i++) {
		oron[i] = d[i] * (1.f / 16384.f);
	}
	oron_klara.store(true, std::memory_order_release);
	return true;
}

void Ljud::satt_klipp(int i, std::unique_ptr<Klipp> k) {
	if (i < 0 || i >= MAX_KLIPP) {
		return;
	}
	kl[i].store(k.get(), std::memory_order_release);
	agda.push_back(std::move(k)); // gamla klipp får ligga kvar: en röst kan fortfarande läsa dem
}

int64_t Ljud::ns_vid(int64_t f) const {
	Klocka k = klock.hamta();
	return k.ns + (int64_t)((f - k.ram) * (1e9 / HZ));
}
int64_t Ljud::ram_vid(int64_t ns) const {
	Klocka k = klock.hamta();
	return k.ram + (int64_t)((ns - k.ns) * (HZ / 1e9));
}

// ---------------------------------------------------------------- kommandon

void Ljud::utfor(const Kommando &k) {
	if (k.typ == K_TYST) {
		for (Rost &q : r) {
			if (q.pa && !(q.buss == B_MUSIK)) {
				q.slutar = true;
				q.mal = 0;
				q.steg = 1.f / (.05f * HZ);
			}
		}
		return;
	}
	if (k.typ == K_FLYTTA || k.typ == K_SLUTA) {
		for (Rost &q : r) {
			if (!q.pa || q.nyckel != k.nyckel || q.slutar) {
				continue;
			}
			if (k.typ == K_SLUTA) {
				q.slutar = true;
				q.mal = 0;
				q.steg = 1.f / (std::max(.004f, k.ton) * HZ);
			} else {
				q.pos = k.pos;
				q.fart = k.fart;
				q.takt = k.takt;
				q.mal = k.gain;
				q.steg = 1.f / (.03f * HZ);
			}
		}
		return;
	}
	const Klipp *c = klipp(k.klipp);
	if (!c || c->ramar < 2) {
		return;
	}
	// Ledig plats, annars den svagaste rösten som inte är en slinga.
	Rost *q = nullptr;
	float minst = 1e9f;
	for (Rost &x : r) {
		if (!x.pa) {
			q = &x;
			break;
		}
		float s = x.gain * x.avst + ((x.flaggor & KF_SLINGA) ? 100.f : 0.f) + (x.buss == B_VAPEN ? 2.f : 0.f) - (float)(x.lage / x.k->ramar) * .2f;
		if (s < minst) {
			minst = s;
			q = &x;
		}
	}
	*q = Rost();
	q->pa = true;
	q->k = c;
	q->buss = k.buss < B_ANTAL ? k.buss : (uint8_t)B_VAPEN;
	q->flaggor = k.flaggor;
	q->nyckel = k.nyckel;
	q->marke = k.marke;
	q->lage = klamp((float)k.fran, 0.f, (float)c->ramar - 2);
	q->mal = k.gain;
	q->gain = k.ton > 0 ? 0.f : k.gain;
	q->steg = k.ton > 0 ? k.gain / (k.ton * HZ) : 1.f;
	q->takt = k.takt;
	q->pan = k.pan;
	q->nara = std::max(.05f, k.nara);
	q->pos = k.pos;
	q->fart = k.fart;
	int64_t nu = ram.load(std::memory_order_relaxed);
	q->start = k.ram > nu ? k.ram : nu;
	if (k.flaggor & KF_FORDROJ) { // ljudet behöver tid på sig att nå fram
		q->start += (int64_t)(langd(k.pos - huvud.hamta().p) * (HZ / 343.f));
	}
}

// ---------------------------------------------------------------- rumsligt ljud

void Ljud::filter_for(V3 d, float *v, float *h) const {
	d = norm(d, { 0, 0, -1 });
	float el = std::asin(klamp(d.y, -1.f, 1.f)) * (180.f / PI), az = std::atan2(d.x, -d.z) * (180.f / PI); // 0 = rakt fram, + = höger
	if (az < 0) {
		az += 360.f;
	}
	float fe = klamp((el + 90.f) / 7.5f, 0.f, ORON_EL - 1.001f), fa = az / 5.f;
	int e0 = (int)fe, a0 = (int)fa;
	fe -= e0;
	fa -= a0;
	a0 %= ORON_AZ;
	int a1 = (a0 + 1) % ORON_AZ;
	const float w[4] = { (1 - fe) * (1 - fa), (1 - fe) * fa, fe * (1 - fa), fe * fa };
	const float *b = oron.data();
	const float *p[4] = { b + (e0 * ORON_AZ + a0) * 2 * ORON, b + (e0 * ORON_AZ + a1) * 2 * ORON, b + ((e0 + 1) * ORON_AZ + a0) * 2 * ORON,
		b + ((e0 + 1) * ORON_AZ + a1) * 2 * ORON };
	for (int i = 0; i < ORON; i++) {
		v[i] = w[0] * p[0][i] + w[1] * p[1][i] + w[2] * p[2][i] + w[3] * p[3][i];
		h[i] = w[0] * p[0][i + ORON] + w[1] * p[1][i + ORON] + w[2] * p[2][i + ORON] + w[3] * p[3][i + ORON];
	}
}

// Faltar x (med ORON-1 äldre ramar före) med ett filter som glider från a0 till a1. Filtren ligger baklänges i minnet.
void Ljud::falta(const float *x, const float *a0, const float *a1, float *ut, int n, float g0, float g1) {
	const float dg = (g1 - g0) / n, inv = 1.f / n;
	for (int i = 0; i < n; i++) {
		const float *p = x + i;
		float s0, s1;
#ifdef JAKT_SSE
		__m128 u = _mm_setzero_ps(), w = _mm_setzero_ps();
		for (int j = 0; j < ORON; j += 4) {
			__m128 q = _mm_loadu_ps(p + j);
			u = _mm_add_ps(u, _mm_mul_ps(q, _mm_loadu_ps(a0 + j)));
			w = _mm_add_ps(w, _mm_mul_ps(q, _mm_loadu_ps(a1 + j)));
		}
		u = _mm_add_ps(u, _mm_movehl_ps(u, u));
		w = _mm_add_ps(w, _mm_movehl_ps(w, w));
		s0 = _mm_cvtss_f32(_mm_add_ss(u, _mm_shuffle_ps(u, u, 1)));
		s1 = _mm_cvtss_f32(_mm_add_ss(w, _mm_shuffle_ps(w, w, 1)));
#elif defined(JAKT_NEON)
		float32x4_t u = vdupq_n_f32(0), w = vdupq_n_f32(0);
		for (int j = 0; j < ORON; j += 4) {
			float32x4_t q = vld1q_f32(p + j);
			u = vfmaq_f32(u, q, vld1q_f32(a0 + j));
			w = vfmaq_f32(w, q, vld1q_f32(a1 + j));
		}
		s0 = vaddvq_f32(u);
		s1 = vaddvq_f32(w);
#else
		s0 = s1 = 0;
		for (int j = 0; j < ORON; j++) {
			s0 += p[j] * a0[j];
			s1 += p[j] * a1[j];
		}
#endif
		float t = (i + 1) * inv;
		ut[i] += (s0 + (s1 - s0) * t) * (g0 + dg * (i + 1));
	}
}

static inline float las(const Klipp *k, int64_t i, int kanal, bool slinga) {
	if (i >= k->ramar) {
		if (!slinga) {
			return 0.f;
		}
		i %= k->ramar;
	}
	return k->v[(size_t)i * k->kanaler + kanal];
}

void Ljud::rost(Rost &q, float *v, float *h, int n, const Pose &hu) {
	const int64_t nu = ram.load(std::memory_order_relaxed);
	int i0 = 0;
	if (q.start > nu) {
		if (q.start >= nu + n) {
			return;
		}
		i0 = (int)(q.start - nu);
	}
	if (q.marke) { // första ramen: när når den öronen?
		ko_marke.lagg({ q.marke, ns_vid(nu + i0) });
		q.marke = 0;
	}
	const Klipp *k = q.k;
	const bool slinga = q.flaggor & KF_SLINGA, rum = (q.flaggor & KF_RUM) && oron_klara.load(std::memory_order_acquire);
	float takt = q.takt;
	V3 rel;
	float avst = 0;
	if (rum) {
		rel = q.pos - hu.p;
		avst = langd(rel);
		float mot = avst > .1f ? -dot(q.fart, rel) / avst : 0.f; // fart mot lyssnaren
		takt *= klamp(343.f / (343.f - klamp(mot, -60.f, 60.f)), .8f, 1.25f);
	}
	const bool hel = std::fabs(takt - 1.f) < 1e-6f && q.lage == std::floor(q.lage);
	const float bussv = volnu[q.buss] * (q.buss == B_MUSIK ? 1.f - .45f * ducknu : (q.buss == B_MILJO ? 1.f - .6f * ducknu : 1.f));
	const float mal = q.mal;
	auto ton = [&]() {
		if (q.gain < mal) {
			q.gain = std::min(mal, q.gain + q.steg);
		} else if (q.gain > mal) {
			q.gain = std::max(mal, q.gain - q.steg);
		}
		return q.gain;
	};
	bool slut = false;
	if (!rum) { // rakt in i öronen
		const float pv = std::cos((q.pan + 1.f) * PI * .25f) * 1.41421f, ph = std::sin((q.pan + 1.f) * PI * .25f) * 1.41421f;
		const int kh = k->kanaler > 1 ? 1 : 0;
		for (int i = i0; i < n; i++) {
			int64_t a = (int64_t)q.lage;
			if (!slinga && a >= k->ramar - 1) {
				slut = true;
				break;
			}
			float sv, sh;
			if (hel) {
				sv = las(k, a, 0, slinga);
				sh = las(k, a, kh, slinga);
			} else {
				float f = (float)(q.lage - a);
				sv = bland(las(k, a, 0, slinga), las(k, a + 1, 0, slinga), f);
				sh = bland(las(k, a, kh, slinga), las(k, a + 1, kh, slinga), f);
			}
			float g = ton() * bussv;
			v[i] += sv * g * pv;
			h[i] += sh * g * ph;
			q.lage += takt;
		}
		q.avst = 1;
	} else {
		float x[ORON - 1 + BLOCK];
		std::memcpy(x, q.hist, sizeof q.hist);
		float *s = x + ORON - 1;
		// Långt bort blir ljudet svagare och dovare.
		q.avst = q.nara / std::max(q.nara, avst);
		q.avst *= std::exp(-avst * .0035f);
		float fc = 20000.f / (1.f + avst * .022f);
		float lpk = 1.f - std::exp(-2.f * PI * fc / HZ);
		if (q.ny) {
			q.lpk = lpk;
			q.avst_forra = q.avst;
		}
		q.lpk += (lpk - q.lpk) * .3f;
		for (int i = 0; i < n; i++) {
			float a = 0;
			if (i >= i0 && !slut) {
				int64_t j = (int64_t)q.lage;
				if (!slinga && j >= k->ramar - 1) {
					slut = true;
				} else {
					float f = (float)(q.lage - j);
					a = k->kanaler > 1 ? .5f * (bland(las(k, j, 0, slinga), las(k, j + 1, 0, slinga), f) + bland(las(k, j, 1, slinga), las(k, j + 1, 1, slinga), f))
									   : bland(las(k, j, 0, slinga), las(k, j + 1, 0, slinga), f);
					a *= ton() * bussv;
					q.lage += takt;
				}
			}
			q.lp += (a - q.lp) * q.lpk;
			s[i] = q.lp;
		}
		float nv[ORON], nh[ORON];
		filter_for(hu.in_rikt(rel), nv, nh);
		if (q.ny) {
			std::memcpy(q.fv, nv, sizeof nv);
			std::memcpy(q.fh, nh, sizeof nh);
			q.ny = false;
		}
		if (!(q.flaggor & KF_BARAEKO)) {
			falta(x, q.fv, nv, v, n, q.avst_forra, q.avst);
			falta(x, q.fh, nh, h, n, q.avst_forra, q.avst);
		}
		q.avst_forra = q.avst;
		std::memcpy(q.fv, nv, sizeof nv);
		std::memcpy(q.fh, nh, sizeof nh);
		std::memcpy(q.hist, x + n, sizeof q.hist);
		if (q.flaggor & KF_EKO) {
			for (int i = 0; i < n; i++) {
				ekobuf[(ekopos + i) & (EKO_N - 1)] += s[i] * q.avst;
			}
			ekotyst = 0;
		}
		if (slut) { // låt filtret klinga ut ett block till
			q.slutar = true;
			q.mal = 0;
			q.gain = 0;
			bool tyst = true;
			for (float z : q.hist) {
				tyst &= std::fabs(z) < 1e-5f;
			}
			slut = tyst;
		}
	}
	if (slut || (q.slutar && q.gain <= 0.f && !rum) || (q.slutar && q.gain <= 0.f && rum && q.lp * q.lp < 1e-9f)) {
		q.pa = false;
	}
}

void Ljud::block(float *ut, int n) {
	Kommando k;
	while (ko_skott.ta(k)) {
		utfor(k);
	}
	while (ko_spel.ta(k)) {
		utfor(k);
	}
	const Pose hu = huvud.hamta();
	for (int i = 0; i < B_ANTAL; i++) {
		volnu[i] += (vol[i].load(std::memory_order_relaxed) - volnu[i]) * .2f;
	}
	ducknu += (duck.load(std::memory_order_relaxed) - ducknu) * .12f;
	alignas(16) float v[BLOCK] = {}, h[BLOCK] = {};
	for (int i = 0; i < n; i++) { // rensa den nya biten av ekots minne innan rösterna skriver dit
		ekobuf[(ekopos + i) & (EKO_N - 1)] = 0;
	}
	int antal = 0;
	for (Rost &q : r) {
		if (q.pa) {
			rost(q, v, h, n, hu);
			antal++;
		}
	}
	roster.store(antal, std::memory_order_relaxed);
	ekotyst += n;
	if (ekotyst < EKO_N && oron_klara.load(std::memory_order_acquire)) {
		// Studsar: från vänster skogskant, rakt fram, höger och bakifrån. Fördröjning i sekunder, riktning, styrka, dovhet.
		static const struct {
			float t, x, z, g, lp;
		} E[EKO_T] = { { .262f, -.80f, -.60f, .125f, .22f }, { .385f, .62f, -.78f, .105f, .17f }, { .498f, -.18f, -.98f, .090f, .13f },
			{ .655f, .95f, -.30f, .062f, .10f }, { .820f, -.96f, .27f, .046f, .08f }, { 1.080f, .10f, -.99f, .034f, .06f } };
		for (int e = 0; e < EKO_T; e++) {
			float x[ORON - 1 + BLOCK], fv[ORON], fh[ORON];
			std::memcpy(x, ekohist[e], sizeof ekohist[e]);
			const uint32_t d = (uint32_t)(E[e].t * HZ);
			for (int i = 0; i < n; i++) {
				const uint32_t p = ekopos + i - d;
				// tre stammar tätt intill varandra ger en mjukare studs än en enda
				float s = ekobuf[p & (EKO_N - 1)] + .8f * ekobuf[(p - 211 - 37 * e) & (EKO_N - 1)] + .6f * ekobuf[(p - 523 + 61 * e) & (EKO_N - 1)];
				ekolp[e] += (s - ekolp[e]) * E[e].lp;
				x[ORON - 1 + i] = ekolp[e] * E[e].g;
			}
			filter_for(hu.in_rikt({ E[e].x, .10f, E[e].z }), fv, fh);
			falta(x, ekony ? fv : ekofv[e], fv, v, n, 1, 1);
			falta(x, ekony ? fh : ekofh[e], fh, h, n, 1, 1);
			std::memcpy(ekofv[e], fv, sizeof fv);
			std::memcpy(ekofh[e], fh, sizeof fh);
			std::memcpy(ekohist[e], x + n, sizeof ekohist[e]);
		}
		ekony = false;
	} else {
		ekony = true;
	}
	ekopos += n;
	// Begränsare utan väntetid: snabbt ner, långsamt upp. Topparna rundas av mjukt i stället för att klippas.
	const float mm = master.load(std::memory_order_relaxed);
	for (int i = 0; i < n; i++) {
		masternu += (mm - masternu) * .002f;
		float a = v[i] * masternu, b = h[i] * masternu;
		float t = std::max(std::fabs(a), std::fabs(b));
		float g = t > 1.15f ? 1.15f / t : 1.f;
		grans = g < grans ? g : grans + (1.f - grans) * .00035f;
		a *= grans;
		b *= grans;
		auto mjukt = [](float x) {
			float s = std::fabs(x);
			if (s <= .72f) {
				return x;
			}
			float u = (s - .72f) / .28f;
			s = .72f + .28f * (u / (1.f + u * .62f));
			return std::copysign(std::min(s, .995f), x);
		};
		ut[i * 2] = mjukt(a);
		ut[i * 2 + 1] = mjukt(b);
	}
	ram.fetch_add(n, std::memory_order_relaxed);
}

void Ljud::rendera(float *ut, int ramar) {
	int64_t t0 = nu_ns();
	for (int i = 0; i < ramar;) {
		int n = std::min(BLOCK, ramar - i);
		block(ut + i * 2, n);
		i += n;
	}
	float l = (float)((nu_ns() - t0) * 1e-9 * HZ / std::max(1, ramar));
	last.store(last.load(std::memory_order_relaxed) * .95f + l * .05f, std::memory_order_relaxed);
	last_max.store(std::max(last_max.load(std::memory_order_relaxed) * .9995f, l), std::memory_order_relaxed);
}

} // namespace jakt
