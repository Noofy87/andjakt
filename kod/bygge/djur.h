// Vingslag – djurens dräkt. Varje hårstrå och fjäder läggs ut på kroppen i tre dimensioner och ritas sedan i kroppens karta, så att
// färgen, riktningen och skuggan mellan stråna blir som på ett riktigt djur. Allt räknas på datorn; i spelet är det vanliga kartor.
#pragma once
#include "form.h"
#include <array>
#include <cstdint>
#include <set>

namespace djur {
using namespace form;

// ---------------------------------------------------------------- slump och brus

struct Tarning {
	uint64_t s;
	explicit Tarning(uint64_t fro = 1) : s(fro * 0x9E3779B97F4A7C15ull + 7) {}
	uint32_t n() {
		s ^= s << 13, s ^= s >> 7, s ^= s << 17;
		return (uint32_t)(s >> 32);
	}
	float f() { return (n() >> 8) * (1.f / 16777216.f); }
	float g() { return f() * 2 - 1; } // -1..1
	float klocka() { return (f() + f() + f() - 1.5f) * .667f * 2.f; } // mest nära noll
};
inline uint32_t blanda(int x, int y, int z, uint32_t k = 0) {
	uint32_t a = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u ^ k * 2654435761u;
	a = (a ^ (a >> 13)) * 1274126177u;
	return a ^ (a >> 16);
}
inline float brus3(V3 p) { // mjukt brus -1..1
	const int x = (int)std::floor(p.x), y = (int)std::floor(p.y), z = (int)std::floor(p.z);
	float fx = p.x - x, fy = p.y - y, fz = p.z - z;
	fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy), fz = fz * fz * (3 - 2 * fz);
	float s = 0;
	for (int k = 0; k < 8; k++) {
		s += ((blanda(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2)) & 0xffff) / 32767.5f - 1.f) * ((k & 1) ? fx : 1 - fx) * ((k >> 1 & 1) ? fy : 1 - fy) * ((k >> 2) ? fz : 1 - fz);
	}
	return s;
}
struct Cell { // närmaste punkt i ett skakat rutnät
	V3 p;
	float d = 1e9f, r = 0, r2 = 0;
};
inline Cell cell3(V3 p, float ruta, uint32_t fro = 0) {
	const V3 q = p * (1.f / ruta);
	const int x = (int)std::floor(q.x), y = (int)std::floor(q.y), z = (int)std::floor(q.z);
	Cell b;
	for (int k = 0; k < 27; k++) {
		const int i = x + k % 3 - 1, j = y + k / 3 % 3 - 1, l = z + k / 9 - 1;
		const uint32_t h = blanda(i, j, l, fro + 1), h2 = blanda(i, j, l, fro + 77);
		const V3 c{ i + (h & 1023) / 1023.f, j + (h >> 10 & 1023) / 1023.f, l + (h >> 20 & 1023) / 1023.f };
		const float d = langd(c - q);
		if (d < b.d) {
			b.d = d, b.p = c * ruta, b.r = (h2 & 0xffff) / 65535.f, b.r2 = (h2 >> 16) / 65535.f;
		}
	}
	b.d *= ruta;
	return b;
}
inline float steg(float a, float b, float x) { return mjuk(a, b, x); }

// En kropp av tvärsnitt längs z: överkant, underkant, halva bredden, höjden där den är bredast och hur fyrkantig den är upptill och nertill.
struct Snitt {
	Rad topp, bott, bredd, mitt, nu, nn;
	float z0, z1;
	float vid(V3 p) const {
		const float z = klamp(p.z, z0, z1), yc = mitt(z), dy = p.y - yc, W = bredd(z), H = dy > 0 ? topp(z) - yc : yc - bott(z), n = dy > 0 ? nu(z) : nn(z);
		const float r = std::sqrt(p.x * p.x + dy * dy);
		float d;
		if (r < 1e-5f) {
			d = -std::min(W, H);
		} else {
			const float k = std::pow(std::pow(std::fabs(p.x) / W, n) + std::pow(std::fabs(dy) / H, n), 1 / n);
			d = r * (1 - 1 / k) * .88f;
		}
		const float e = std::max(z0 - p.z, p.z - z1);
		return e > 0 ? std::sqrt(std::max(d, 0.f) * std::max(d, 0.f) + e * e) : std::max(d, e);
	}
};

// ---------------------------------------------------------------- färg

inline float till_srgb(float x) {
	x = klamp(x, 0.f, 1.f);
	return x <= .0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - .055f;
}
inline float fran_srgb(float x) { return x <= .04045f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f); }
inline V3 lin(float r, float g, float b) { return { fran_srgb(r / 255.f), fran_srgb(g / 255.f), fran_srgb(b / 255.f) }; } // 0..255 som i en bild
inline V3 ggr(V3 a, V3 b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }

// ---------------------------------------------------------------- mittlinjen som en kroppsdel rullas ut kring

struct Axel {
	std::vector<V3> p, t;
	std::vector<float> s;
	V3 sida;
	float L = 0;
	Axel() = default;
	Axel(const std::vector<V3> &h, V3 sida_ = { 1, 0, 0 }, int per = 8) : sida(sida_) {
		const int n = (int)h.size();
		for (int i = 0; i + 1 < n; i++) {
			const V3 a = h[(size_t)std::max(0, i - 1)], b = h[(size_t)i], c = h[(size_t)i + 1], d = h[(size_t)std::min(n - 1, i + 2)];
			for (int k = 0; k < per + (i + 2 == n); k++) {
				const float u = k / (float)per, u2 = u * u, u3 = u2 * u;
				p.push_back((b * 2.f + (c - a) * u + (a * 2.f - b * 5.f + c * 4.f - d) * u2 + (b * 3.f - a - c * 3.f + d) * u3) * .5f);
			}
		}
		s.push_back(0);
		for (size_t i = 1; i < p.size(); i++) {
			s.push_back(s.back() + langd(p[i] - p[i - 1]));
		}
		L = s.back();
		for (size_t i = 0; i < p.size(); i++) {
			t.push_back(norm(p[std::min(p.size() - 1, i + 1)] - p[i ? i - 1 : 0]));
		}
	}
	V3 vid(float q) const {
		if (q <= 0) {
			return p[0] + t[0] * q;
		}
		if (q >= L) {
			return p.back() + t.back() * (q - L);
		}
		const size_t i = (size_t)(std::upper_bound(s.begin(), s.end(), q) - s.begin());
		return bland(p[i - 1], p[i], (q - s[i - 1]) / (s[i] - s[i - 1]));
	}
	V3 rikt(float q) const {
		const size_t i = std::min(p.size() - 1, (size_t)(std::upper_bound(s.begin(), s.end(), klamp(q, 0.f, L)) - s.begin()));
		return norm(bland(t[i ? i - 1 : 0], t[i], i ? klamp((q - s[i - 1]) / (s[i] - s[i - 1]), 0.f, 1.f) : 0.f));
	}
	V3 upp(float q) const { return norm(kryss(sida, rikt(q))); }
	void hitta(V3 q, float &s_, float &a, float &r) const { // var längs linjen, vinkel runt den, avstånd
		float av[256], bd = 1e9f; // vägt medel av de närmaste, så att inget sträcks där linjen böjer sig
		const size_t n = std::min(p.size(), (size_t)256);
		for (size_t i = 0; i < n; i++) {
			const V3 e = q - p[i];
			av[i] = dot(e, e), bd = std::min(bd, av[i]);
		}
		constexpr float SIG = 1 / (.022f * .022f);
		float w = 0, sw = 0;
		for (size_t i = 0; i < n; i++) {
			const float e = (av[i] - bd) * SIG;
			if (e < 7.f) {
				const float v = std::exp(-e);
				w += v, sw += v * (s[i] + dot(q - p[i], t[i]));
			}
		}
		s_ = sw / w;
		const V3 T = rikt(s_), U = norm(kryss(sida, T)), c = vid(s_);
		V3 d = q - c;
		d = d - T * dot(d, T);
		a = std::atan2(dot(d, sida), dot(d, U)), r = langd(d);
	}
};

// ---------------------------------------------------------------- ritduken

constexpr int SS = 2; // ritas dubbelt så fint och krymps sedan

struct Karta { // en ruta i den färdiga bilden
	int x = 0, y = 0, b = 0, h = 0; // plats
	std::function<void(V3, float &, float &)> f; // punkt på kroppen -> bildpunkt i rutan
	float varvx = 0, varvy = 0; // så många bildpunkter är ett varv runt, om den är utrullad
	std::vector<float> z;
	std::vector<uint16_t> c;
	void borja() {
		z.assign((size_t)b * h * SS * SS, -1e9f);
		c.assign((size_t)b * h * SS * SS * 4, 0);
	}
	void slut() {
		z = std::vector<float>();
		c = std::vector<uint16_t>();
	}
	struct P {
		float x, y, z;
		V3 f;
		float a;
	};
	void trekant(const P &A, const P &B, const P &C) { // i fina bildpunkter
		const int W = b * SS, H = h * SS;
		const float yt = (B.x - A.x) * (C.y - A.y) - (C.x - A.x) * (B.y - A.y);
		if (std::fabs(yt) < 1e-7f) {
			return;
		}
		const int x0 = std::max(0, (int)std::floor(std::min(A.x, std::min(B.x, C.x)))), x1 = std::min(W - 1, (int)std::ceil(std::max(A.x, std::max(B.x, C.x))));
		const int y0 = std::max(0, (int)std::floor(std::min(A.y, std::min(B.y, C.y)))), y1 = std::min(H - 1, (int)std::ceil(std::max(A.y, std::max(B.y, C.y))));
		const float iy = 1.f / yt;
		for (int py = y0; py <= y1; py++) {
			for (int px = x0; px <= x1; px++) {
				const float fx = px + .5f - A.x, fy = py + .5f - A.y;
				const float w1 = (fx * (C.y - A.y) - (C.x - A.x) * fy) * iy, w2 = ((B.x - A.x) * fy - fx * (B.y - A.y)) * iy, w0 = 1 - w1 - w2;
				if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) {
					continue;
				}
				const size_t o = (size_t)py * W + px;
				const float zz = A.z * w0 + B.z * w1 + C.z * w2;
				if (zz <= z[o]) {
					continue;
				}
				z[o] = zz;
				uint16_t *q = &c[o * 4];
				const V3 g = A.f * w0 + B.f * w1 + C.f * w2;
				q[0] = (uint16_t)(klamp(g.x, 0.f, 1.f) * 65535.f), q[1] = (uint16_t)(klamp(g.y, 0.f, 1.f) * 65535.f), q[2] = (uint16_t)(klamp(g.z, 0.f, 1.f) * 65535.f);
				q[3] = (uint16_t)(klamp(A.a * w0 + B.a * w1 + C.a * w2, 0.f, 1.f) * 65535.f);
			}
		}
	}
};

struct Stra { // ett strå: båge genom tre punkter, med bredd i meter
	V3 p0, p1, p2, tvar;
	float w0, w1, h; // bredd vid roten och toppen, toppens höjd över kroppen
	V3 f0, f1; // färg vid roten och i toppen
	float a; // fjärde kanalen
	V3 vag; // vågor: hur långt åt sidan
	float fas = 0, per = 0;
	V3 vid(float t) const {
		const V3 q = bland(bland(p0, p1, t), bland(p1, p2, t), t);
		return per > 0 ? q + vag * ((std::sin(fas + per * t) - std::sin(fas)) * std::min(1.f, t * 2.5f)) : q;
	}
};

inline void rita(Karta &k, const Stra &s, int delar) {
	const float SSf = (float)SS;
	float ex[2] = {}, ey[2] = {};
	V3 f_;
	float z_ = 0, rx = 0, ry = 0;
	struct R {
		float x[2], y[2], z;
		V3 f;
	};
	std::vector<R> r((size_t)delar + 1);
	for (int i = 0; i <= delar; i++) {
		const float t = i / (float)delar, w = bland(s.w0, s.w1, t * t) * .5f;
		const V3 c = s.vid(t);
		R &q = r[(size_t)i];
		for (int e = 0; e < 2; e++) {
			k.f(c + s.tvar * (e ? w : -w), ex[e], ey[e]);
			if (i == 0 && e == 0) {
				rx = ex[0], ry = ey[0];
			}
			if (k.varvx > 0) {
				ex[e] -= k.varvx * std::round((ex[e] - rx) / k.varvx);
			}
			if (k.varvy > 0) {
				ey[e] -= k.varvy * std::round((ey[e] - ry) / k.varvy);
			}
			q.x[e] = ex[e] * SSf, q.y[e] = ey[e] * SSf;
		}
		// aldrig smalare än en fin bildpunkt, annars blir strået prickigt
		const float dx = q.x[1] - q.x[0], dy = q.y[1] - q.y[0], l = std::sqrt(dx * dx + dy * dy);
		if (l < 1.15f) {
			const float g = l > 1e-4f ? (1.15f / l - 1) * .5f : 0.f;
			q.x[0] -= dx * g, q.x[1] += dx * g, q.y[0] -= dy * g, q.y[1] += dy * g;
		}
		q.z = s.h * (1 - (1 - t) * (1 - t));
		q.f = bland(s.f0, s.f1, t);
	}
	(void)f_, (void)z_;
	const int vx = k.varvx > 0, vy = k.varvy > 0;
	for (int g = -(vx | vy); g <= (vx | vy); g++) { // utrullade delar ritas även på andra sidan skarven
		const float gx = g * k.varvx * SSf, gy = g * k.varvy * SSf;
		if (r[0].x[0] + gx < -200 || r[0].x[0] + gx > k.b * SSf + 200 || r[0].y[0] + gy < -200 || r[0].y[0] + gy > k.h * SSf + 200) {
			continue;
		}
		for (int i = 0; i < delar; i++) {
			const R &a = r[(size_t)i], &b = r[(size_t)i + 1];
			const Karta::P A{ a.x[0] + gx, a.y[0] + gy, a.z, a.f, s.a }, B{ a.x[1] + gx, a.y[1] + gy, a.z, a.f, s.a }, C{ b.x[0] + gx, b.y[0] + gy, b.z, b.f, s.a }, D{ b.x[1] + gx, b.y[1] + gy, b.z, b.f, s.a };
			k.trekant(A, B, C);
			k.trekant(B, D, C);
		}
	}
}

struct Bild {
	int b, h;
	std::vector<uint8_t> d; // rgba, färgen som i en vanlig bild (sRGB)
	Bild(int b_ = 0, int h_ = 0) : b(b_), h(h_), d((size_t)b_ * h_ * 4, 0) {}
	void skriv(const std::string &fil) const {
		std::ofstream f(fil, std::ios::binary);
		const uint32_t a[2] = { (uint32_t)b, (uint32_t)h };
		f.write((const char *)a, 8);
		f.write((const char *)d.data(), (std::streamsize)d.size());
	}
	void hamta(float u, float v, float *q) const { // med mjuka övergångar, färgen linjär
		const float x = klamp(u * b - .5f, 0.f, b - 1.001f), y = klamp(v * h - .5f, 0.f, h - 1.001f);
		const int i = (int)x, j = (int)y;
		const float fx = x - i, fy = y - j;
		for (int k = 0; k < 4; k++) {
			auto g = [&](int a, int c) {
				const float e = d[((size_t)(j + c) * b + i + a) * 4 + (size_t)k] / 255.f;
				return k < 3 ? e * e * (e * .305f + .682f) + e * .0125f : e;
			};
			q[k] = bland(bland(g(0, 0), g(1, 0), fx), bland(g(0, 1), g(1, 1), fx), fy);
		}
	}
};

// Krymper duken till den färdiga bilden, skuggar mellan tofsarna och fyller ut det som ingen ritat på.
inline void framkalla(Karta &k, Bild &ut, float djup, float styrka) {
	const int W = k.b, H = k.h;
	std::vector<float> z((size_t)W * H), m;
	std::vector<V3> f((size_t)W * H);
	std::vector<float> a((size_t)W * H);
	std::vector<uint8_t> ok((size_t)W * H, 0);
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			float sz = 0, n = 0, sa = 0;
			V3 sf;
			for (int e = 0; e < SS * SS; e++) {
				const size_t o = (size_t)(y * SS + e / SS) * W * SS + x * SS + e % SS;
				if (k.z[o] > -1e8f) {
					const uint16_t *q = &k.c[o * 4];
					sf += V3{ (float)q[0], (float)q[1], (float)q[2] }, sa += q[3], sz += k.z[o], n++;
				}
			}
			const size_t o = (size_t)y * W + x;
			if (n > 0) {
				(void)sa;
				f[o] = sf * (1.f / (n * 65535.f)), z[o] = sz / n, a[o] = z[o], ok[o] = 1; // fjärde kanalen: hur högt det översta strået når
			}
		}
	}
	m = z;
	for (int led = 0; led < 2; led++) { // höjdens medel runt om
		std::vector<float> t = m;
		const int R = 5;
		for (int y = 0; y < H; y++) {
			for (int x = 0; x < W; x++) {
				float s = 0, n = 0;
				for (int e = -R; e <= R; e++) {
					const int i = led ? x : x + e, j = led ? y + e : y;
					if (i >= 0 && j >= 0 && i < W && j < H && ok[(size_t)j * W + i]) {
						s += t[(size_t)j * W + i], n++;
					}
				}
				m[(size_t)y * W + x] = n > 0 ? s / n : 0;
			}
		}
	}
	for (size_t o = 0; o < f.size(); o++) {
		if (ok[o]) {
			f[o] = f[o] * klamp(1 + styrka * (z[o] - m[o]) / djup, .45f, 1.35f);
		}
	}
	for (int varv = 0; varv < 24; varv++) {
		std::vector<uint8_t> o2 = ok;
		bool nagot = false;
		for (int y = 0; y < H; y++) {
			for (int x = 0; x < W; x++) {
				const size_t o = (size_t)y * W + x;
				if (ok[o]) {
					continue;
				}
				V3 s;
				float n = 0, sa = 0;
				for (int e = 0; e < 9; e++) {
					const int i = x + e % 3 - 1, j = y + e / 3 - 1;
					if (i >= 0 && j >= 0 && i < W && j < H && ok[(size_t)j * W + i]) {
						s += f[(size_t)j * W + i], sa += a[(size_t)j * W + i], n++;
					}
				}
				if (n > 0) {
					f[o] = s * (1 / n), a[o] = sa / n, o2[o] = 1, nagot = true;
				}
			}
		}
		ok = o2;
		if (!nagot) {
			break;
		}
	}
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			const size_t o = (size_t)y * W + x;
			uint8_t *q = &ut.d[((size_t)(y + k.y) * ut.b + x + k.x) * 4];
			q[0] = (uint8_t)(till_srgb(f[o].x) * 255.f + .5f), q[1] = (uint8_t)(till_srgb(f[o].y) * 255.f + .5f), q[2] = (uint8_t)(till_srgb(f[o].z) * 255.f + .5f);
			q[3] = (uint8_t)(klamp(a[o], 0.f, 1.f) * 255.f + .5f);
		}
	}
	k.slut();
}

// ---------------------------------------------------------------- nät med karta

struct Skinn { // en kropp där varje triangel hör till en ruta i kartan
	std::vector<V3> p, n;
	std::vector<float> ao;
	std::vector<uint32_t> i;
	std::vector<int> del; // ruta per triangel
};

inline float skugga(const Form &allt, V3 p, V3 n, float l_) {
	static std::vector<V3> r;
	const int N = 28;
	if (r.empty()) {
		for (int i = 0; i < N; i++) {
			const float u = (i + .5f) / N, s = std::sqrt(u), v = i * 2.39996f;
			r.push_back({ s * std::cos(v), s * std::sin(v), std::sqrt(1 - u) });
		}
	}
	const V3 t = norm(kryss(std::fabs(n.y) < .9f ? V3{ 0, 1, 0 } : V3{ 1, 0, 0 }, n)), b = kryss(n, t);
	float s = 0;
	for (const V3 &e : r) {
		const V3 d = t * e.x + b * e.y + n * e.z;
		float l = l_ * .03f, o = 1;
		for (int k = 0; k < 18 && l < l_; k++) {
			const float a = allt.vid(p + n * (l_ * .012f) + d * l);
			o = std::min(o, klamp(a / (l * .35f) + .15f, 0.f, 1.f));
			if (o < .02f) {
				break;
			}
			l += std::max(a, l_ * .035f);
		}
		s += o;
	}
	return klamp(s / N, 0.f, 1.f);
}

inline Skinn skinn(const Form &f, const Form &allt, float cell, size_t tri, float fel, float skuggl, std::function<int(V3, V3)> delfn) {
	Nat m = nata(f, cell, .04f);
	const size_t n0 = m.i.size() / 3;
	forenkla(m, tri, fel);
	Skinn s;
	std::vector<int> ny(m.p.size(), -1);
	for (size_t t = 0; t < m.i.size(); t += 3) {
		const V3 a = m.p[m.i[t]], b = m.p[m.i[t + 1]], c = m.p[m.i[t + 2]];
		V3 n = norm(kryss(b - a, c - a));
		const V3 mitt = (a + b + c) * (1 / 3.f), g = f.lut(mitt, cell * .35f);
		const int d = delfn(mitt, dot(n, g) < 0 ? -n : n);
		if (d < 0) { // snittytor och annat som inte ska med
			continue;
		}
		s.del.push_back(d);
		for (int e = 0; e < 3; e++) {
			const uint32_t k = m.i[t + (size_t)e];
			if (ny[k] < 0) {
				ny[k] = (int)s.p.size();
				s.p.push_back(m.p[k]);
				s.n.push_back(allt.lut(m.p[k], cell * .35f));
				s.ao.push_back(skugga(allt, m.p[k], s.n.back(), skuggl));
			}
			s.i.push_back((uint32_t)ny[k]);
		}
	}
	std::printf("    %zu -> %zu trianglar, %zu hörn\n", n0, s.i.size() / 3, s.p.size());
	std::fflush(stdout);
	return s;
}

inline Nat kartlagg(const Skinn &s, const std::vector<Karta *> &k, int B, int H, std::function<void(Horn &)> mala) {
	Nat m;
	std::unordered_map<uint64_t, uint32_t> nyckel;
	for (size_t t = 0; t < s.del.size(); t++) {
		const Karta &q = *k[(size_t)s.del[t]];
		float x[3], y[3];
		const V3 mitt = (s.p[s.i[t * 3]] + s.p[s.i[t * 3 + 1]] + s.p[s.i[t * 3 + 2]]) * (1 / 3.f);
		float mx, my;
		q.f(mitt, mx, my);
		for (int e = 0; e < 3; e++) {
			q.f(s.p[s.i[t * 3 + (size_t)e]], x[e], y[e]);
			int v = 0;
			if (q.varvx > 0) {
				const float r = std::round((x[e] - mx) / q.varvx);
				x[e] -= r * q.varvx, v = (int)r;
			}
			if (q.varvy > 0) {
				const float r = std::round((y[e] - my) / q.varvy);
				y[e] -= r * q.varvy, v = (int)r;
			}
			const uint64_t n = (uint64_t)s.i[t * 3 + (size_t)e] | (uint64_t)s.del[t] << 32 | (uint64_t)(v + 2) << 48;
			const auto it = nyckel.find(n);
			if (it != nyckel.end()) {
				m.hi.push_back(it->second);
				continue;
			}
			Horn h;
			h.p = s.p[s.i[t * 3 + (size_t)e]], h.n = s.n[s.i[t * 3 + (size_t)e]];
			h.u = (klamp(x[e], 1.f, q.b - 1.f) + q.x) / B, h.v = (klamp(y[e], 1.f, q.h - 1.f) + q.y) / H;
			h.c0[2] = 255, h.c0[3] = (uint8_t)(s.ao[s.i[t * 3 + (size_t)e]] * 255.f + .5f);
			mala(h);
			nyckel[n] = (uint32_t)m.h.size();
			m.hi.push_back((uint32_t)m.h.size());
			m.h.push_back(h);
		}
	}
	return m;
}

// Vilka rutor som ligger nära varje triangel: strån intill en skarv ritas i båda.
inline std::vector<uint32_t> grannar(const Skinn &s, float r) {
	std::vector<V3> c(s.del.size());
	for (size_t t = 0; t < c.size(); t++) {
		c[t] = (s.p[s.i[t * 3]] + s.p[s.i[t * 3 + 1]] + s.p[s.i[t * 3 + 2]]) * (1 / 3.f);
	}
	std::vector<uint32_t> g(c.size());
	for (size_t t = 0; t < c.size(); t++) {
		g[t] = 1u << s.del[t];
		for (size_t e = 0; e < c.size(); e++) {
			if (s.del[e] != s.del[t] && !(g[t] >> s.del[e] & 1) && langd(c[e] - c[t]) < r) {
				g[t] |= 1u << s.del[e];
			}
		}
	}
	return g;
}

// Underullen: kroppens egen färg i varje bildpunkt, under alla strån.
inline void grunda(const Skinn &s, const std::vector<Karta *> &k, std::function<V3(V3)> farg) {
	for (size_t t = 0; t < s.del.size(); t++) {
		Karta &q = *k[(size_t)s.del[t]];
		Karta::P a[3];
		float mx, my;
		q.f((s.p[s.i[t * 3]] + s.p[s.i[t * 3 + 1]] + s.p[s.i[t * 3 + 2]]) * (1 / 3.f), mx, my);
		for (int e = 0; e < 3; e++) {
			const V3 p = s.p[s.i[t * 3 + (size_t)e]];
			q.f(p, a[e].x, a[e].y);
			if (q.varvx > 0) {
				a[e].x -= q.varvx * std::round((a[e].x - mx) / q.varvx);
			}
			if (q.varvy > 0) {
				a[e].y -= q.varvy * std::round((a[e].y - my) / q.varvy);
			}
			a[e].x *= SS, a[e].y *= SS, a[e].z = -.05f, a[e].f = farg(p), a[e].a = 0;
		}
		q.trekant(a[0], a[1], a[2]);
	}
}

// ---------------------------------------------------------------- förhandsvisning med karta och hårkort

struct Visa {
	struct Del {
		const Nat *m;
		const Bild *b;
		std::function<V3(const Horn &)> farg; // annars hörnets färg
		int sort; // 0 päls eller fjäder, 1 slätt, 2 kort med hål i
	};
	std::vector<Del> d;
	V3 sol = norm(V3{ -.55f, .75f, -.55f }), solf{ 2.1f, 1.95f, 1.7f }, himmel{ .95f, 1.05f, 1.2f }, mark{ .42f, .40f, .32f }, bak{ .30f, .36f, .33f };
	void rita(const std::string &fil, V3 mitt, float bredd, const std::vector<std::pair<float, float>> &hall, int S, float hojd = 1.f) const {
		const int HS = (int)(S * hojd), B = S * (int)hall.size();
		std::vector<uint8_t> ut((size_t)B * HS * 3, 0);
		for (size_t k = 0; k < hall.size(); k++) {
			const float a = hall[k].first, e = hall[k].second;
			const V3 fr{ -std::sin(a) * std::cos(e), -std::sin(e), -std::cos(a) * std::cos(e) }, ho = norm(kryss(fr, V3{ 0, 1, 0 }), { 1, 0, 0 }), up = kryss(ho, fr);
			const int N = S * 2, M = HS * 2;
			std::vector<float> z((size_t)N * M, 1e9f);
			std::vector<V3> c((size_t)N * M, bak);
			for (const Del &q : d) {
				const Nat &m = *q.m;
				for (size_t t = 0; t + 2 < m.hi.size(); t += 3) {
					float x[3], y[3], dj[3];
					const Horn *h[3];
					for (int j = 0; j < 3; j++) {
						h[j] = &m.h[m.hi[t + (size_t)j]];
						const V3 g = h[j]->p - mitt;
						x[j] = (dot(g, ho) / bredd + .5f) * N, y[j] = M * .5f - dot(g, up) / bredd * N, dj[j] = dot(g, fr);
					}
					const float yt = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
					if (std::fabs(yt) < 1e-9f || (q.sort < 2 && dot(h[0]->n + h[1]->n + h[2]->n, fr) > 0 && dot(kryss(h[1]->p - h[0]->p, h[2]->p - h[0]->p), fr) * dot(kryss(h[1]->p - h[0]->p, h[2]->p - h[0]->p), h[0]->n + h[1]->n + h[2]->n) > 0)) {
						continue;
					}
					for (int py = std::max(0, (int)std::min(y[0], std::min(y[1], y[2]))); py <= std::min(M - 1, (int)std::max(y[0], std::max(y[1], y[2]))); py++) {
						for (int px = std::max(0, (int)std::min(x[0], std::min(x[1], x[2]))); px <= std::min(N - 1, (int)std::max(x[0], std::max(x[1], x[2]))); px++) {
							const float fx = px + .5f, fy = py + .5f;
							const float w1 = ((fx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (fy - y[0])) / yt, w2 = ((x[1] - x[0]) * (fy - y[0]) - (fx - x[0]) * (y[1] - y[0])) / yt, w0 = 1 - w1 - w2;
							if (w0 < 0 || w1 < 0 || w2 < 0) {
								continue;
							}
							const float dd = dj[0] * w0 + dj[1] * w1 + dj[2] * w2;
							const size_t o = (size_t)py * N + px;
							if (dd >= z[o]) {
								continue;
							}
							V3 f;
							float g[4] = { 1, 1, 1, 1 };
							if (q.b) {
								q.b->hamta(h[0]->u * w0 + h[1]->u * w1 + h[2]->u * w2, h[0]->v * w0 + h[1]->v * w1 + h[2]->v * w2, g);
							}
							if (q.sort == 2 && g[3] < .42f) {
								continue;
							}
							f = q.farg ? ggr(q.farg(*h[0]) * w0 + q.farg(*h[1]) * w1 + q.farg(*h[2]) * w2, V3{ g[0], g[1], g[2] }) : V3{ g[0], g[1], g[2] };
							z[o] = dd;
							V3 n = norm(h[0]->n * w0 + h[1]->n * w1 + h[2]->n * w2);
							if (dot(n, fr) > 0 && q.sort == 2) {
								n = norm(n - fr * (1.2f * dot(n, fr)));
							}
							const float ao = (h[0]->c0[3] * w0 + h[1]->c0[3] * w1 + h[2]->c0[3] * w2) / 255.f;
							const float s = dot(n, sol), nv = klamp(-dot(n, fr), 0.f, 1.f);
							V3 l = bland(mark, himmel, n.y * .5f + .5f) * (.35f + .65f * ao) * .55f + solf * (std::max(0.f, q.sort == 1 ? s : s * .8f + .2f) * (.35f + .65f * ao) * .55f);
							V3 u = ggr(f, l);
							const V3 hv = norm(sol - fr);
							u += solf * (std::pow(std::max(0.f, dot(n, hv)), q.sort == 1 ? 60.f : 14.f) * (q.sort == 1 ? .35f : .018f)) + himmel * (.05f * std::pow(1 - nv, 3.f) * (q.sort == 1 ? 1.f : .6f) * ao);
							c[o] = u;
						}
					}
				}
			}
			for (int y = 0; y < HS; y++) {
				for (int x = 0; x < S; x++) {
					V3 s;
					for (int j = 0; j < 4; j++) {
						s += c[(size_t)(y * 2 + (j >> 1)) * N + x * 2 + (j & 1)] * .25f;
					}
					uint8_t *q = &ut[((size_t)y * B + (int)k * S + x) * 3];
					auto kurva = [](float v) { return (uint8_t)(till_srgb(klamp(v * (2.51f * v + .03f) / (v * (2.43f * v + .59f) + .14f), 0.f, 1.f)) * 255.f); };
					q[0] = kurva(s.x), q[1] = kurva(s.y), q[2] = kurva(s.z);
				}
			}
		}
		std::ofstream f(fil, std::ios::binary);
		f << "P6\n" << B << " " << HS << "\n255\n";
		f.write((const char *)ut.data(), (std::streamsize)ut.size());
	}
};

} // namespace djur
