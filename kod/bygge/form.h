// Vingslag – modellverktyg som körs på datorn. En form byggs av enkla volymer som smälts ihop, skärs och rundas. Den görs om till
// ett nät som behåller skarpa kanter, förenklas och får skuggor i vrårna.
#pragma once
#include "../src/bas.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace form {
using namespace jakt;

inline float mjukmin(float a, float b, float k) {
	if (k <= 0) {
		return std::min(a, b);
	}
	const float h = std::max(k - std::fabs(a - b), 0.f) / k;
	return std::min(a, b) - h * h * k * .25f;
}

struct Rad { // jämn kurva genom stödpunkter: x stigande
	std::vector<std::pair<float, float>> p;
	float operator()(float x) const {
		if (x <= p.front().first) {
			return p.front().second;
		}
		if (x >= p.back().first) {
			return p.back().second;
		}
		size_t i = 1;
		while (p[i].first < x) {
			i++;
		}
		const auto &a = p[i - 1], &b = p[i];
		const float h = b.first - a.first, t = (x - a.first) / h, k = (b.second - a.second) / h;
		auto lut = [&](size_t j) { // monoton lutning (Fritsch och Carlson, förenklad)
			if (j == 0) {
				return (p[1].second - p[0].second) / (p[1].first - p[0].first);
			}
			if (j + 1 == p.size()) {
				return (p[j].second - p[j - 1].second) / (p[j].first - p[j - 1].first);
			}
			const float k0 = (p[j].second - p[j - 1].second) / (p[j].first - p[j - 1].first), k1 = (p[j + 1].second - p[j].second) / (p[j + 1].first - p[j].first);
			return k0 * k1 <= 0 ? 0.f : 2 * k0 * k1 / (k0 + k1);
		};
		(void)k;
		const float m0 = lut(i - 1) * h, m1 = lut(i) * h, t2 = t * t, t3 = t2 * t;
		return a.second * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b.second * (-2 * t3 + 3 * t2) + m1 * (t3 - t2);
	}
};

enum Typ : uint8_t { T_KLOT, T_KON, T_LADA, T_CYL, T_TORUS, T_POLY, T_FN };
enum Op : uint8_t { O_PLUS, O_MINUS, O_SNITT };

struct Del {
	Typ typ = T_KLOT;
	Op op = O_PLUS;
	float k = 0; // hur mjukt den smälter ihop
	V3 c, h; // mitt, halva mått
	Kv q; // vridning (från världen till delen, redan inverterad)
	bool vriden = false;
	V3 a, b; // kon
	float ra = 0, rb = 0, rund = 0;
	std::vector<V3> pts; // polygon i (z, y), x används inte
	std::function<float(V3)> fn;
	int ben = 0, omr = 0;
	V3 mc; // omslutande klot
	float mr = 1e9f;

	float d(V3 p) const {
		V3 l = p - c;
		if (vriden) {
			l = rot(q, l);
		}
		switch (typ) {
			case T_KLOT: {
				const V3 u{ l.x / h.x, l.y / h.y, l.z / h.z }, v{ u.x / h.x, u.y / h.y, u.z / h.z };
				const float k0 = langd(u), k1 = langd(v);
				return k1 > 1e-9f ? k0 * (k0 - 1.f) / k1 : -std::min(h.x, std::min(h.y, h.z));
			}
			case T_KON: {
				const V3 ba = b - a, pa = p - a;
				const float l2 = dot(ba, ba), rr = ra - rb, a2 = l2 - rr * rr, il2 = 1.f / l2;
				const float y = dot(pa, ba), z = y - l2;
				const V3 x = pa * l2 - ba * y;
				const float x2 = dot(x, x), y2 = y * y * l2, z2 = z * z * l2;
				const float k_ = (rr > 0 ? 1.f : (rr < 0 ? -1.f : 0.f)) * rr * rr * x2;
				if ((z > 0 ? 1.f : -1.f) * a2 * z2 > k_) {
					return std::sqrt(x2 + z2) * il2 - rb;
				}
				if ((y > 0 ? 1.f : -1.f) * a2 * y2 < k_) {
					return std::sqrt(x2 + y2) * il2 - ra;
				}
				return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - ra;
			}
			case T_LADA: {
				const V3 e{ std::fabs(l.x) - h.x + rund, std::fabs(l.y) - h.y + rund, std::fabs(l.z) - h.z + rund };
				return langd(V3{ std::max(e.x, 0.f), std::max(e.y, 0.f), std::max(e.z, 0.f) }) + std::min(std::max(e.x, std::max(e.y, e.z)), 0.f) - rund;
			}
			case T_CYL: { // längs z, radien går från ra (vid -z) till rb
				const float r = std::sqrt(l.x * l.x + l.y * l.y), t = klamp(l.z / (2 * h.z) + .5f, 0.f, 1.f), R = bland(ra, rb, t);
				const float lut = std::cos(std::atan2(std::fabs(rb - ra), 2 * h.z));
				const float ex = (r - R) * lut + rund, ez = std::fabs(l.z) - h.z + rund;
				return std::sqrt(std::max(ex, 0.f) * std::max(ex, 0.f) + std::max(ez, 0.f) * std::max(ez, 0.f)) + std::min(std::max(ex, ez), 0.f) - rund;
			}
			case T_TORUS: { // ring kring z-axeln
				const float r = std::sqrt(l.x * l.x + l.y * l.y) - ra;
				return std::sqrt(r * r + l.z * l.z) - rb;
			}
			case T_POLY: {
				float dd = 1e18f, s = 1;
				const size_t n = pts.size();
				for (size_t i = 0, j = n - 1; i < n; j = i++) {
					const float ex = pts[j].z - pts[i].z, ey = pts[j].y - pts[i].y, wx = l.z - pts[i].z, wy = l.y - pts[i].y;
					const float t = klamp((wx * ex + wy * ey) / (ex * ex + ey * ey), 0.f, 1.f), bx = wx - ex * t, by = wy - ey * t;
					dd = std::min(dd, bx * bx + by * by);
					const bool c1 = l.y >= pts[i].y, c2 = l.y < pts[j].y, c3 = ex * wy > ey * wx;
					if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) {
						s = -s;
					}
				}
				const float e = s * std::sqrt(dd) + rund, ex = std::fabs(l.x) - h.x + rund;
				return std::sqrt(std::max(e, 0.f) * std::max(e, 0.f) + std::max(ex, 0.f) * std::max(ex, 0.f)) + std::min(std::max(e, ex), 0.f) - rund;
			}
			case T_FN: return fn(p);
		}
		return 1e9f;
	}
};

class Form {
public:
	std::vector<Del> d;
	int ben = 0, omr = 0; // gäller för det som läggs till härnäst
	float k = 0;
	Op op = O_PLUS;

	Del &ny(Typ t) {
		d.emplace_back();
		Del &q = d.back();
		q.typ = t, q.op = op, q.k = k, q.ben = ben, q.omr = omr;
		return q;
	}
	Del &vrid(Kv q) {
		d.back().q = konj(q);
		d.back().vriden = true;
		return d.back();
	}
	Del &klot(V3 c, V3 r) {
		Del &q = ny(T_KLOT);
		q.c = c, q.h = r, q.mc = c, q.mr = std::max(r.x, std::max(r.y, r.z));
		return q;
	}
	Del &klot(V3 c, float r) { return klot(c, { r, r, r }); }
	Del &kon(V3 a, V3 b, float ra, float rb) {
		Del &q = ny(T_KON);
		q.a = a, q.b = b, q.ra = ra, q.rb = rb, q.mc = (a + b) * .5f, q.mr = langd(b - a) * .5f + std::max(ra, rb);
		return q;
	}
	Del &lada(V3 c, V3 h, float rund) {
		Del &q = ny(T_LADA);
		q.c = c, q.h = h, q.rund = rund, q.mc = c, q.mr = langd(h);
		return q;
	}
	Del &cyl(V3 c, float ra, float rb, float hz, float rund) {
		Del &q = ny(T_CYL);
		q.c = c, q.ra = ra, q.rb = rb, q.h = { 0, 0, hz }, q.rund = rund, q.mc = c, q.mr = std::sqrt(hz * hz + std::max(ra, rb) * std::max(ra, rb));
		return q;
	}
	Del &torus(V3 c, float R, float r) {
		Del &q = ny(T_TORUS);
		q.c = c, q.ra = R, q.rb = r, q.mc = c, q.mr = R + r;
		return q;
	}
	Del &poly(std::vector<V3> p, float hx, float rund, V3 c = {}) { // punkter som {0, y, z}
		Del &q = ny(T_POLY);
		V3 lo{ 0, 1e9f, 1e9f }, hi{ 0, -1e9f, -1e9f };
		for (const V3 &v : p) {
			lo.y = std::min(lo.y, v.y), lo.z = std::min(lo.z, v.z), hi.y = std::max(hi.y, v.y), hi.z = std::max(hi.z, v.z);
		}
		q.pts = std::move(p), q.h = { hx, 0, 0 }, q.rund = rund, q.c = c;
		q.mc = (lo + hi) * .5f + c, q.mr = std::sqrt(hx * hx + langd(hi - lo) * langd(hi - lo) * .25f);
		return q;
	}
	Del &fn(std::function<float(V3)> f, V3 c, float r) {
		Del &q = ny(T_FN);
		q.fn = std::move(f), q.mc = c, q.mr = r;
		return q;
	}
	void spegla(size_t fran, int benskift = 0) { // speglar allt från och med "fran" i x = 0
		const size_t n = d.size();
		for (size_t i = fran; i < n; i++) {
			Del q = d[i];
			q.c.x = -q.c.x, q.a.x = -q.a.x, q.b.x = -q.b.x, q.mc.x = -q.mc.x;
			if (q.vriden) {
				q.q.y = -q.q.y, q.q.z = -q.q.z;
			}
			q.ben += benskift;
			d.push_back(q);
		}
	}

	float vid(V3 p) const {
		float s = 1e9f;
		for (const Del &q : d) {
			const float grans = langd(p - q.mc) - q.mr;
			if (q.op == O_PLUS) {
				if (grans > s + q.k) {
					continue;
				}
				s = mjukmin(s, q.d(p), q.k);
			} else if (q.op == O_MINUS) {
				if (grans > std::max(0.f, -s) + q.k) {
					continue;
				}
				s = -mjukmin(-s, q.d(p), q.k);
			} else {
				s = -mjukmin(-s, -q.d(p), q.k);
			}
		}
		return s;
	}
	V3 lut(V3 p, float e) const {
		const float a = vid(p + V3{ e, -e, -e }), b = vid(p + V3{ -e, -e, e }), c = vid(p + V3{ -e, e, -e }), g = vid(p + V3{ e, e, e });
		return norm(V3{ a - b - c + g, -a - b + c + g, -a + b - c + g }, { 0, 1, 0 });
	}
	// Vilka två ben punkten följer mest.
	void vikter(V3 p, float mjukt, int &b0, int &b1, float &w) const {
		float bast[64];
		std::fill(bast, bast + 64, 1e9f);
		for (const Del &q : d) {
			if (q.op == O_PLUS) {
				bast[q.ben & 63] = std::min(bast[q.ben & 63], q.d(p));
			}
		}
		b0 = b1 = 0;
		for (int i = 0; i < 64; i++) {
			if (bast[i] < bast[b0]) {
				b0 = i;
			}
		}
		b1 = b0;
		float n = 1e9f;
		for (int i = 0; i < 64; i++) {
			if (i != b0 && bast[i] < n) {
				n = bast[i], b1 = i;
			}
		}
		const float e = std::exp(-(n - std::max(bast[b0], -.02f)) / mjukt);
		w = n > 1e8f ? 1.f : 1.f / (1.f + std::min(1.f, e));
	}
	int omrade(V3 p) const {
		float n = 1e9f;
		int o = 0;
		for (const Del &q : d) {
			if (q.op == O_PLUS) {
				const float e = q.d(p);
				if (e < n) {
					n = e, o = q.omr;
				}
			}
		}
		return o;
	}
	void ram(V3 &lo, V3 &hi) const {
		lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f };
		for (const Del &q : d) {
			if (q.op == O_PLUS) {
				const float r = q.mr + q.k * .3f;
				lo = { std::min(lo.x, q.mc.x - r), std::min(lo.y, q.mc.y - r), std::min(lo.z, q.mc.z - r) };
				hi = { std::max(hi.x, q.mc.x + r), std::max(hi.y, q.mc.y + r), std::max(hi.z, q.mc.z + r) };
			}
		}
	}
};

struct Horn { // färdigt hörn
	V3 p, n;
	float u = 0, v = 0;
	uint8_t c0[4] = {}, c1[4] = { 255, 255, 255, 0 }; // ben, ben, vikt, skugga; färg och område
};
struct Nat {
	std::vector<V3> p;
	std::vector<uint32_t> i;
	std::vector<Horn> h; // efter "fardig"
	std::vector<uint32_t> hi;
	void lagg(const Nat &o) {
		const uint32_t b = (uint32_t)h.size();
		h.insert(h.end(), o.h.begin(), o.h.end());
		for (uint32_t k : o.hi) {
			hi.push_back(k + b);
		}
	}
};

// Dubbla konturer: ett hörn per ruta som ytan går igenom, lagt där tangentplanen möts. Då blir kanter skarpa.
inline Nat nata(const Form &f, float cell, float mjuk_ = .04f) {
	V3 lo, hi;
	f.ram(lo, hi);
	lo = lo - V3{ cell * 2.3f, cell * 2.7f, cell * 2.1f };
	const int B = 8;
	const int nx = (int)((hi.x - lo.x) / cell / B) + 2, ny = (int)((hi.y - lo.y) / cell / B) + 2, nz = (int)((hi.z - lo.z) / cell / B) + 2;
	Nat m;
	std::unordered_map<uint64_t, uint32_t> ruta;
	auto nyckel = [](int x, int y, int z) { return ((uint64_t)(uint32_t)x << 42) ^ ((uint64_t)(uint32_t)y << 21) ^ (uint64_t)(uint32_t)z; };
	struct Kant {
		int x, y, z, ax;
		bool inat;
	};
	std::vector<Kant> kanter;
	std::vector<float> v((size_t)(B + 1) * (B + 1) * (B + 1));
	const float diag = cell * B * .5f * 1.7321f * 1.35f;
	for (int bz = 0; bz < nz; bz++) {
		for (int by = 0; by < ny; by++) {
			for (int bx = 0; bx < nx; bx++) {
				const V3 b0 = lo + V3{ (float)(bx * B), (float)(by * B), (float)(bz * B) } * cell;
				if (std::fabs(f.vid(b0 + V3{ 1, 1, 1 } * (cell * B * .5f))) > diag) {
					continue;
				}
				for (int z = 0; z <= B; z++) {
					for (int y = 0; y <= B; y++) {
						for (int x = 0; x <= B; x++) {
							v[(size_t)(z * (B + 1) + y) * (B + 1) + x] = f.vid(b0 + V3{ (float)x, (float)y, (float)z } * cell);
						}
					}
				}
				auto V = [&](int x, int y, int z) { return v[(size_t)(z * (B + 1) + y) * (B + 1) + x]; };
				for (int z = 0; z < B; z++) {
					for (int y = 0; y < B; y++) {
						for (int x = 0; x < B; x++) {
							int mask = 0;
							for (int k = 0; k < 8; k++) {
								mask |= (V(x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2)) < 0) << k;
							}
							if (mask == 0 || mask == 255) {
								continue;
							}
							const V3 c0 = b0 + V3{ (float)x, (float)y, (float)z } * cell;
							V3 mitt;
							V3 P[12], N[12];
							int n = 0;
							static const int E[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
							for (const auto &e : E) {
								const bool a = mask >> e[0] & 1, b = mask >> e[1] & 1;
								if (a == b) {
									continue;
								}
								auto H = [&](int k) { return c0 + V3{ (float)(k & 1), (float)((k >> 1) & 1), (float)(k >> 2) } * cell; };
								V3 pa = H(e[0]), pb = H(e[1]);
								float da = V(x + (e[0] & 1), y + ((e[0] >> 1) & 1), z + (e[0] >> 2)), db = V(x + (e[1] & 1), y + ((e[1] >> 1) & 1), z + (e[1] >> 2));
								V3 q;
								for (int t = 0; t < 3; t++) {
									q = pa + (pb - pa) * klamp(da / (da - db), .02f, .98f);
									const float dq = f.vid(q);
									if ((dq < 0) == (da < 0)) {
										pa = q, da = dq;
									} else {
										pb = q, db = dq;
									}
								}
								P[n] = q;
								N[n++] = f.lut(q, cell * .12f);
								mitt += q;
							}
							mitt = mitt * (1.f / n);
							// minsta kvadrat: punkten som ligger på alla tangentplan, dragen mot mitten
							float A[6] = { mjuk_ * n, 0, 0, mjuk_ * n, 0, mjuk_ * n }, R[3] = {};
							for (int k = 0; k < n; k++) {
								const V3 a = N[k];
								const float s = dot(a, P[k] - mitt);
								A[0] += a.x * a.x, A[1] += a.x * a.y, A[2] += a.x * a.z, A[3] += a.y * a.y, A[4] += a.y * a.z, A[5] += a.z * a.z;
								R[0] += a.x * s, R[1] += a.y * s, R[2] += a.z * s;
							}
							const float c00 = A[3] * A[5] - A[4] * A[4], c01 = A[2] * A[4] - A[1] * A[5], c02 = A[1] * A[4] - A[2] * A[3];
							const float det = A[0] * c00 + A[1] * c01 + A[2] * c02;
							V3 p = mitt;
							if (std::fabs(det) > 1e-12f) {
								const V3 o{ (R[0] * c00 + R[1] * c01 + R[2] * c02) / det, (R[0] * c01 + R[1] * (A[0] * A[5] - A[2] * A[2]) + R[2] * (A[1] * A[2] - A[0] * A[4])) / det,
									(R[0] * c02 + R[1] * (A[1] * A[2] - A[0] * A[4]) + R[2] * (A[0] * A[3] - A[1] * A[1])) / det };
								p = mitt + o;
								const float g = cell * .35f;
								p = { klamp(p.x, c0.x - g, c0.x + cell + g), klamp(p.y, c0.y - g, c0.y + cell + g), klamp(p.z, c0.z - g, c0.z + cell + g) };
							}
							const int gx = bx * B + x, gy = by * B + y, gz = bz * B + z;
							ruta[nyckel(gx, gy, gz)] = (uint32_t)m.p.size();
							m.p.push_back(p);
							const bool s0 = mask & 1;
							if (s0 != (bool)(mask >> 1 & 1)) {
								kanter.push_back({ gx, gy, gz, 0, s0 });
							}
							if (s0 != (bool)(mask >> 2 & 1)) {
								kanter.push_back({ gx, gy, gz, 1, s0 });
							}
							if (s0 != (bool)(mask >> 4 & 1)) {
								kanter.push_back({ gx, gy, gz, 2, s0 });
							}
						}
					}
				}
			}
		}
	}
	for (const Kant &e : kanter) {
		static const int O[3][4][3] = { { { 0, 0, 0 }, { 0, -1, 0 }, { 0, -1, -1 }, { 0, 0, -1 } }, { { 0, 0, 0 }, { 0, 0, -1 }, { -1, 0, -1 }, { -1, 0, 0 } }, { { 0, 0, 0 }, { -1, 0, 0 }, { -1, -1, 0 }, { 0, -1, 0 } } };
		uint32_t q[4];
		bool ok = true;
		for (int k = 0; k < 4 && ok; k++) {
			const auto it = ruta.find(nyckel(e.x + O[e.ax][k][0], e.y + O[e.ax][k][1], e.z + O[e.ax][k][2]));
			ok = it != ruta.end();
			if (ok) {
				q[k] = it->second;
			}
		}
		if (!ok) {
			continue;
		}
		if (!e.inat) {
			std::swap(q[1], q[3]);
		}
		if (langd(m.p[q[0]] - m.p[q[2]]) <= langd(m.p[q[1]] - m.p[q[3]])) {
			for (uint32_t k : { q[0], q[1], q[2], q[0], q[2], q[3] }) {
				m.i.push_back(k);
			}
		} else {
			for (uint32_t k : { q[0], q[1], q[3], q[1], q[2], q[3] }) {
				m.i.push_back(k);
			}
		}
	}
	return m;
}

// Förenkling med kvadratiska fel (Garland och Heckbert), i svep med stigande gräns.
inline void forenkla(Nat &m, size_t vill, float maxfel) {
	struct Q {
		double a[10] = {};
		void plan(V3 n, double d, double w) {
			const double x = n.x, y = n.y, z = n.z;
			a[0] += w * x * x, a[1] += w * x * y, a[2] += w * x * z, a[3] += w * x * d, a[4] += w * y * y, a[5] += w * y * z, a[6] += w * y * d, a[7] += w * z * z, a[8] += w * z * d, a[9] += w * d * d;
		}
		void plus(const Q &o) {
			for (int i = 0; i < 10; i++) {
				a[i] += o.a[i];
			}
		}
		double fel(V3 p) const {
			const double x = p.x, y = p.y, z = p.z;
			return a[0] * x * x + 2 * a[1] * x * y + 2 * a[2] * x * z + 2 * a[3] * x + a[4] * y * y + 2 * a[5] * y * z + 2 * a[6] * y + a[7] * z * z + 2 * a[8] * z + a[9];
		}
	};
	const size_t nv = m.p.size();
	std::vector<Q> q(nv);
	std::vector<uint8_t> dod(m.i.size() / 3, 0);
	std::vector<V3> &p = m.p;
	for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
		const V3 a = p[m.i[t]], b = p[m.i[t + 1]], c = p[m.i[t + 2]], x = kryss(b - a, c - a);
		const float l = langd(x);
		if (l < 1e-14f) {
			continue;
		}
		const V3 n = x * (1 / l);
		for (int k = 0; k < 3; k++) {
			q[m.i[t + (size_t)k]].plan(n, -dot(n, a), 1);
		}
	}
	size_t antal = m.i.size() / 3;
	std::vector<std::vector<uint32_t>> runt(nv);
	std::vector<uint32_t> rorda(nv, 0);
	for (int svep = 0; svep < 60 && antal > vill; svep++) {
		for (auto &r : runt) {
			r.clear();
		}
		for (size_t t = 0; t < dod.size(); t++) {
			if (!dod[t]) {
				for (int k = 0; k < 3; k++) {
					runt[m.i[t * 3 + (size_t)k]].push_back((uint32_t)t);
				}
			}
		}
		struct E {
			float f;
			uint32_t a, b;
			V3 p;
		};
		std::vector<E> es;
		for (size_t t = 0; t < dod.size(); t++) {
			if (dod[t]) {
				continue;
			}
			for (int k = 0; k < 3; k++) {
				const uint32_t a = m.i[t * 3 + (size_t)k], b = m.i[t * 3 + (size_t)(k + 1) % 3];
				if (a > b) {
					continue;
				}
				Q s = q[a];
				s.plus(q[b]);
				V3 bast = p[a];
				double f = 1e30;
				// bästa punkten längs kanten, eller den fria lösningen om den ligger nära
				const double *A = s.a;
				const double c00 = A[4] * A[7] - A[5] * A[5], c01 = A[2] * A[5] - A[1] * A[7], c02 = A[1] * A[5] - A[2] * A[4], det = A[0] * c00 + A[1] * c01 + A[2] * c02;
				if (std::fabs(det) > 1e-7) {
					const double r0 = -A[3], r1 = -A[6], r2 = -A[8];
					const V3 o{ (float)((r0 * c00 + r1 * c01 + r2 * c02) / det), (float)((r0 * c01 + r1 * (A[0] * A[7] - A[2] * A[2]) + r2 * (A[1] * A[2] - A[0] * A[5])) / det),
						(float)((r0 * c02 + r1 * (A[1] * A[2] - A[0] * A[5]) + r2 * (A[0] * A[4] - A[1] * A[1])) / det) };
					if (langd(o - (p[a] + p[b]) * .5f) < langd(p[a] - p[b]) * 1.2f) {
						bast = o, f = s.fel(o);
					}
				}
				for (float u : { 0.f, .5f, 1.f }) {
					const V3 o = bland(p[a], p[b], u);
					const double g = s.fel(o) + 1e-13;
					if (g < f) {
						f = g, bast = o;
					}
				}
				es.push_back({ (float)(f + 1e-10 * langd(p[a] - p[b])), a, b, bast });
			}
		}
		const size_t ta = std::min(es.size(), std::max<size_t>(64, es.size() / 4));
		std::nth_element(es.begin(), es.begin() + (long)ta - 1, es.end(), [](const E &a, const E &b) { return a.f < b.f; });
		std::sort(es.begin(), es.begin() + (long)ta, [](const E &a, const E &b) { return a.f < b.f; });
		size_t gjorda = 0;
		for (size_t i = 0; i < ta && antal > vill; i++) {
			const E &e = es[i];
			if (e.f > maxfel * maxfel || rorda[e.a] == (uint32_t)svep + 1 || rorda[e.b] == (uint32_t)svep + 1) {
				continue;
			}
			bool ok = true;
			int gemensamma = 0;
			for (int s = 0; s < 2 && ok; s++) { // vänds någon triangel bort, eller blir den en skärva?
				const uint32_t v0 = s ? e.b : e.a, v1 = s ? e.a : e.b;
				for (uint32_t t : runt[v0]) {
					const uint32_t *r = &m.i[t * 3];
					if (dod[t]) {
						continue;
					}
					if (r[0] == v1 || r[1] == v1 || r[2] == v1) {
						gemensamma += !s;
						continue;
					}
					V3 a[3], b[3];
					for (int k = 0; k < 3; k++) {
						a[k] = b[k] = p[r[k]];
						if (r[k] == v0) {
							b[k] = e.p;
						}
					}
					const V3 n0 = kryss(a[1] - a[0], a[2] - a[0]), n1 = kryss(b[1] - b[0], b[2] - b[0]);
					const float l0 = langd(n0), l1 = langd(n1), kl = std::max(langd(b[1] - b[0]), std::max(langd(b[2] - b[0]), langd(b[2] - b[1])));
					if (l1 < kl * kl * .035f || dot(n0, n1) < .55f * l0 * l1) {
						ok = false;
						break;
					}
				}
			}
			if (ok) { // bara två gemensamma grannar, annars går nätet sönder
				int g = 0;
				static thread_local std::vector<uint32_t> A;
				A.clear();
				for (uint32_t t : runt[e.a]) {
					if (!dod[t]) {
						for (int k = 0; k < 3; k++) {
							A.push_back(m.i[t * 3 + (size_t)k]);
						}
					}
				}
				std::sort(A.begin(), A.end());
				A.erase(std::unique(A.begin(), A.end()), A.end());
				static thread_local std::vector<uint32_t> C;
				C.clear();
				for (uint32_t t : runt[e.b]) {
					if (!dod[t]) {
						for (int k = 0; k < 3; k++) {
							const uint32_t w = m.i[t * 3 + (size_t)k];
							if (w != e.a && w != e.b && std::binary_search(A.begin(), A.end(), w)) {
								C.push_back(w);
							}
						}
					}
				}
				std::sort(C.begin(), C.end());
				g = (int)(std::unique(C.begin(), C.end()) - C.begin());
				ok = g == gemensamma;
			}
			if (!ok) {
				continue;
			}
			for (uint32_t t : runt[e.b]) {
				if (dod[t]) {
					continue;
				}
				uint32_t *r = &m.i[t * 3];
				if (r[0] == e.a || r[1] == e.a || r[2] == e.a) {
					dod[t] = 1;
					antal--;
					continue;
				}
				for (int k = 0; k < 3; k++) {
					if (r[k] == e.b) {
						r[k] = e.a;
					}
				}
				runt[e.a].push_back(t);
			}
			p[e.a] = e.p;
			q[e.a].plus(q[e.b]);
			for (uint32_t t : runt[e.a]) {
				if (!dod[t]) {
					for (int k = 0; k < 3; k++) {
						rorda[m.i[t * 3 + (size_t)k]] = (uint32_t)svep + 1;
					}
				}
			}
			gjorda++;
		}
		if (!gjorda) {
			break;
		}
	}
	std::vector<uint32_t> ut;
	for (size_t t = 0; t < dod.size(); t++) {
		if (!dod[t]) {
			ut.insert(ut.end(), { m.i[t * 3], m.i[t * 3 + 1], m.i[t * 3 + 2] });
		}
	}
	m.i = ut;
}

// Hörnens riktning, kartläggning i meter (rakt mot närmaste sida) och skugga.
inline void fardig(Nat &m, const Form &f, const Form &allt, float kant, float skuggl, std::function<void(Horn &)> mala = nullptr) {
	struct K {
		uint32_t v;
		int ax;
		V3 n;
		uint32_t ut;
	};
	std::unordered_map<uint32_t, std::vector<K>> karta;
	for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
		const V3 a = m.p[m.i[t]], b = m.p[m.i[t + 1]], c = m.p[m.i[t + 2]];
		const V3 fn = norm(kryss(b - a, c - a), { 0, 1, 0 }), mitt = (a + b + c) * (1 / 3.f);
		const V3 mn = norm(f.lut(mitt, kant) + fn);
		const float ax_ = std::fabs(mn.x), ay = std::fabs(mn.y), az = std::fabs(mn.z);
		const int ax = ax_ >= ay && ax_ >= az ? 0 : (ay >= az ? 1 : 2);
		for (int k = 0; k < 3; k++) {
			const uint32_t v = m.i[t + (size_t)k];
			const V3 p = m.p[v];
			const V3 q = p + (mitt - p) * .12f;
			V3 n = f.lut(q, kant);
			if (dot(n, fn) < .5f) {
				n = fn;
			}
			auto &l = karta[v];
			int hit = -1;
			for (const K &e : l) {
				if (e.ax == ax && dot(e.n, n) > .92f) {
					hit = (int)e.ut;
					break;
				}
			}
			if (hit < 0) {
				Horn h;
				h.p = p, h.n = n;
				h.u = ax == 0 ? p.z : (ax == 1 ? p.z : p.x);
				h.v = ax == 0 ? p.y : (ax == 1 ? p.x : p.y);
				hit = (int)m.h.size();
				m.h.push_back(h);
				l.push_back({ v, ax, n, (uint32_t)hit });
			}
			m.hi.push_back((uint32_t)hit);
		}
	}
	static const int N = 20;
	V3 r[N];
	for (int i = 0; i < N; i++) {
		const float u = (i + .5f) / N, s = std::sqrt(u), v = i * 2.39996f;
		r[i] = { s * std::cos(v), s * std::sin(v), std::sqrt(1 - u) };
	}
	for (Horn &h : m.h) {
		const V3 t = norm(kryss(std::fabs(h.n.y) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 }, h.n)), b = kryss(h.n, t);
		float s = 0;
		for (const V3 &e : r) {
			const V3 d = t * e.x + b * e.y + h.n * e.z;
			float l = skuggl * .03f, o = 1;
			for (int k = 0; k < 18 && l < skuggl; k++) {
				const float a = allt.vid(h.p + h.n * (skuggl * .012f) + d * l);
				o = std::min(o, klamp(a / (l * .35f) + .15f, 0.f, 1.f));
				if (o < .02f) {
					break;
				}
				l += std::max(a, skuggl * .035f);
			}
			s += o;
		}
		h.c0[3] = (uint8_t)(klamp(s / N, 0.f, 1.f) * 255.f + .5f);
		if (mala) {
			mala(h);
		}
	}
}

inline Nat gor(const Form &f, const Form &allt, float cell, size_t tri, float fel, float kant, float skuggl, std::function<void(Horn &)> mala = nullptr, float mjuk_ = .04f) {
	Nat m = nata(f, cell, mjuk_);
	const size_t n0 = m.i.size() / 3;
	forenkla(m, tri, fel);
	fardig(m, f, allt, kant, skuggl, mala);
	std::printf("    %zu -> %zu trianglar, %zu hörn\n", n0, m.hi.size() / 3, m.h.size());
	std::fflush(stdout);
	return m;
}

// Svarvad form kring z-axeln: profil av (radie, z). Skarpa hörn delas.
inline Nat svarv(const std::vector<std::pair<float, float>> &pr, int seg, float skarp = .82f) {
	Nat m;
	const size_t n = pr.size();
	auto rikt = [&](size_t i) {
		const float dr = pr[i + 1].first - pr[i].first, dz = pr[i + 1].second - pr[i].second, l = std::sqrt(dr * dr + dz * dz) + 1e-12f;
		return std::pair<float, float>{ dz / l, -dr / l };
	};
	float langs = 0;
	for (size_t i = 0; i + 1 < n; i++) {
		const auto a = rikt(i);
		auto na = a, nb = a;
		if (i > 0) {
			const auto f = rikt(i - 1);
			if (f.first * a.first + f.second * a.second > skarp) {
				na = { f.first + a.first, f.second + a.second };
			}
		}
		if (i + 2 < n) {
			const auto e = rikt(i + 1);
			if (e.first * a.first + e.second * a.second > skarp) {
				nb = { e.first + a.first, e.second + a.second };
			}
		}
		const uint32_t b = (uint32_t)m.h.size();
		const float l = std::hypot(pr[i + 1].first - pr[i].first, pr[i + 1].second - pr[i].second);
		for (int s = 0; s <= seg; s++) {
			const float v = 2 * PI * s / seg, c = std::cos(v), si = std::sin(v);
			for (int k = 0; k < 2; k++) {
				Horn h;
				const float r = pr[i + (size_t)k].first;
				const auto &q = k ? nb : na;
				h.p = { r * c, r * si, pr[i + (size_t)k].second };
				h.n = norm(V3{ q.first * c, q.first * si, q.second });
				h.u = v / (2 * PI), h.v = langs + l * k;
				h.c0[2] = 255, h.c0[3] = 255;
				m.h.push_back(h);
			}
		}
		for (int s = 0; s < seg; s++) {
			const uint32_t o = b + (uint32_t)s * 2;
			for (uint32_t k : { o, o + 2, o + 1, o + 1, o + 2, o + 3 }) {
				m.hi.push_back(k);
			}
		}
		langs += l;
	}
	return m;
}

inline Nat &visning() { // allt som skrivits sedan senaste förhandsbilden
	static Nat m;
	return m;
}
// Enkel förhandsbild från några håll, så att formen kan granskas utan spelmotor. farg ger grundfärgen för ett hörn.
inline void visa(const char *fil, V3 mitt, float bredd, const std::vector<std::pair<float, float>> &hall, int S, std::function<V3(const Horn &)> farg) {
	Nat &m = visning();
	const int B = S * (int)hall.size();
	std::vector<uint8_t> ut((size_t)B * S * 3, 0);
	for (size_t k = 0; k < hall.size(); k++) {
		const float a = hall[k].first, e = hall[k].second;
		const V3 fr{ -std::sin(a) * std::cos(e), -std::sin(e), -std::cos(a) * std::cos(e) }, ho = norm(kryss(fr, V3{ 0, 1, 0 }), { 1, 0, 0 }), up = kryss(ho, fr);
		const V3 sol = norm(ho * -.5f + up * .8f - fr * .55f);
		std::vector<float> z((size_t)S * S * 4, 1e9f);
		std::vector<V3> c((size_t)S * S * 4, V3{ .52f, .58f, .62f });
		const int N = S * 2;
		for (size_t t = 0; t + 2 < m.hi.size(); t += 3) {
			float x[3], y[3], d[3];
			const Horn *h[3];
			for (int j = 0; j < 3; j++) {
				h[j] = &m.h[m.hi[t + (size_t)j]];
				const V3 q = h[j]->p - mitt;
				x[j] = (dot(q, ho) / bredd + .5f) * N, y[j] = (.5f - dot(q, up) / bredd) * N, d[j] = dot(q, fr);
			}
			const float yt = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
			if (yt >= -1e-9f) { // baksidan
				continue;
			}
			for (int py = std::max(0, (int)std::min(y[0], std::min(y[1], y[2]))); py <= std::min(N - 1, (int)std::max(y[0], std::max(y[1], y[2]))); py++) {
				for (int px = std::max(0, (int)std::min(x[0], std::min(x[1], x[2]))); px <= std::min(N - 1, (int)std::max(x[0], std::max(x[1], x[2]))); px++) {
					const float fx = px + .5f, fy = py + .5f;
					const float w1 = ((fx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (fy - y[0])) / yt, w2 = ((x[1] - x[0]) * (fy - y[0]) - (fx - x[0]) * (y[1] - y[0])) / yt, w0 = 1 - w1 - w2;
					if (w0 < 0 || w1 < 0 || w2 < 0) {
						continue;
					}
					const float dd = d[0] * w0 + d[1] * w1 + d[2] * w2;
					const size_t o = (size_t)py * N + px;
					if (dd >= z[o]) {
						continue;
					}
					z[o] = dd;
					const V3 n = norm(h[0]->n * w0 + h[1]->n * w1 + h[2]->n * w2);
					const V3 f0 = farg(*h[0]) * w0 + farg(*h[1]) * w1 + farg(*h[2]) * w2;
					const float ao = (h[0]->c0[3] * w0 + h[1]->c0[3] * w1 + h[2]->c0[3] * w2) / 255.f;
					const float l = .75f * std::max(0.f, dot(n, sol)) + (.32f + .16f * dot(n, up)) * ao, sp = .16f * std::pow(std::max(0.f, dot(n, norm(sol - fr))), 40.f);
					c[o] = f0 * l + V3{ sp, sp, sp };
				}
			}
		}
		for (int y = 0; y < S; y++) {
			for (int x = 0; x < S; x++) {
				V3 s;
				for (int j = 0; j < 4; j++) {
					s += c[(size_t)(y * 2 + (j >> 1)) * N + x * 2 + (j & 1)] * .25f;
				}
				uint8_t *q = &ut[((size_t)y * B + (int)k * S + x) * 3];
				q[0] = (uint8_t)(std::pow(klamp(s.x, 0.f, 1.f), .4545f) * 255.f), q[1] = (uint8_t)(std::pow(klamp(s.y, 0.f, 1.f), .4545f) * 255.f), q[2] = (uint8_t)(std::pow(klamp(s.z, 0.f, 1.f), .4545f) * 255.f);
			}
		}
	}
	std::ofstream f(fil, std::ios::binary);
	f << "P6\n" << B << " " << S << "\n255\n";
	f.write((const char *)ut.data(), (std::streamsize)ut.size());
}

inline void skriv(std::ofstream &f, const std::string &namn, const Nat &m) { // namn, antal, hörn, index
	char n[32] = {};
	std::strncpy(n, namn.c_str(), 31);
	visning().lagg(m);
	const uint32_t a[2] = { (uint32_t)m.h.size(), (uint32_t)m.hi.size() };
	f.write(n, 32);
	f.write((const char *)a, 8);
	for (const Horn &h : m.h) {
		f.write((const char *)&h.p, 12);
	}
	for (const Horn &h : m.h) {
		f.write((const char *)&h.n, 12);
	}
	for (const Horn &h : m.h) {
		f.write((const char *)&h.u, 8);
	}
	for (const Horn &h : m.h) {
		f.write((const char *)h.c0, 4);
	}
	for (const Horn &h : m.h) {
		f.write((const char *)h.c1, 4);
	}
	std::vector<uint32_t> hi = m.hi; // spelmotorns framsida är medurs: vänd de trianglar som ligger moturs mot sin riktning
	for (size_t i = 0; i + 2 < hi.size(); i += 3) {
		const Horn &p = m.h[hi[i]], &q = m.h[hi[i + 1]], &r = m.h[hi[i + 2]];
		const V3 e = q.p - p.p, g = r.p - p.p, nn = p.n + q.n + r.n;
		const V3 k{ e.y * g.z - e.z * g.y, e.z * g.x - e.x * g.z, e.x * g.y - e.y * g.x };
		if (k.x * nn.x + k.y * nn.y + k.z * nn.z > 0) {
			std::swap(hi[i + 1], hi[i + 2]);
		}
	}
	f.write((const char *)hi.data(), (std::streamsize)(hi.size() * 4));
}

} // namespace form
