#include "tex.h"
#include <thread>

namespace jakt {

namespace {
struct Skrivare { // bitar från minst betydande
	uint8_t *d;
	int n = 0;
	void lagg(uint32_t v, int bitar) {
		for (int i = 0; i < bitar; i++, n++) {
			d[n >> 3] |= (uint8_t)(((v >> i) & 1u) << (n & 7));
		}
	}
};
uint32_t las(const uint8_t *d, int fran, int bitar) {
	uint32_t v = 0;
	for (int i = 0; i < bitar; i++) {
		v |= (uint32_t)((d[(fran + i) >> 3] >> ((fran + i) & 7)) & 1) << i;
	}
	return v;
}
const int VIKT[8] = { 0, 9, 18, 27, 37, 46, 55, 64 }; // tre bitar enligt standarden

// Blockläge för 4x4 vikter med 8 nivåer: R = 6 (tre bitar, låg precision), A = 2 (höjd 4), B = 0 (bredd 4).
// Bit: 0-1 = R1 R2, 2-3 = 0 0 (B+4 x A+2), 4 = R0, 5-6 = A, 7-8 = B, 9 = H, 10 = D.
constexpr uint32_t LAGE = [] {
	const uint32_t R = 7, A = 2, B = 0; // R=7 -> 8 nivåer när H = 0
	return ((R >> 1) & 3) | 0u << 2 | (R & 1) << 4 | A << 5 | B << 7;
}();

// Med alfa blir det åtta hörntal på 63 bitar. Standarden väljer då själv 192 nivåer: sex bitar och en tredelssiffra.
struct Tal192 {
	uint8_t av[192]; // nivå -> 0..255
	uint8_t till[256]; // 0..255 -> närmaste nivå
	uint8_t T[3][3][3][3][3]; // fem tredelssiffror -> åtta bitar
	uint8_t siffror[256][5];
	Tal192() {
		for (int v = 0; v < 192; v++) {
			const int m = v & 63, D = v >> 6, a = m & 1, A = a ? 0x1FF : 0, b = m >> 1; // b = fedcb
			const int B = (b << 4) | (b >> 4); // fedcb000f
			int x = (D * 5 + B) ^ A;
			av[v] = (uint8_t)((A & 0x80) | (x >> 2));
		}
		for (int i = 0; i < 256; i++) {
			int bast = 0;
			for (int v = 1; v < 192; v++) {
				if (std::abs(av[v] - i) < std::abs(av[bast] - i)) {
					bast = v;
				}
			}
			till[i] = (uint8_t)bast;
		}
		for (int v = 255; v >= 0; v--) {
			int t0, t1, t2, t3, t4, C;
			if (((v >> 2) & 7) == 7) {
				C = ((v >> 5) & 7) << 2 | (v & 3);
				t4 = t3 = 2;
			} else {
				C = v & 31;
				if (((v >> 5) & 3) == 3) {
					t4 = 2;
					t3 = v >> 7;
				} else {
					t4 = v >> 7;
					t3 = (v >> 5) & 3;
				}
			}
			if ((C & 3) == 3) {
				t2 = 2;
				t1 = (C >> 4) & 1;
				t0 = ((C >> 3) & 1) << 1 | (((C >> 2) & 1) & ~((C >> 3) & 1) & 1);
			} else if (((C >> 2) & 3) == 3) {
				t2 = t1 = 2;
				t0 = C & 3;
			} else {
				t2 = (C >> 4) & 1;
				t1 = (C >> 2) & 3;
				t0 = ((C >> 1) & 1) << 1 | ((C & 1) & ~((C >> 1) & 1) & 1);
			}
			const int s[5] = { t0, t1, t2, t3, t4 };
			for (int i = 0; i < 5; i++) {
				siffror[v][i] = (uint8_t)s[i];
			}
			T[t0][t1][t2][t3][t4] = (uint8_t)v; // de minsta talen skrivs sist, så korta följder får nollor högst upp
		}
	}
};
const Tal192 &t192() {
	static const Tal192 t;
	return t;
}
} // namespace

void astc_block(const uint8_t px[64], uint8_t ut[16]) {
	std::memset(ut, 0, 16);
	float m[4] = {};
	int lo[4] = { 255, 255, 255, 255 }, hi[4] = {};
	for (int i = 0; i < 16; i++) {
		for (int c = 0; c < 4; c++) {
			const int v = px[i * 4 + c];
			m[c] += v;
			lo[c] = std::min(lo[c], v);
			hi[c] = std::max(hi[c], v);
		}
	}
	const bool alfa = lo[3] < 255;
	if (lo[0] == hi[0] && lo[1] == hi[1] && lo[2] == hi[2] && lo[3] == hi[3]) { // en enda färg
		Skrivare s{ ut };
		s.lagg(0x1FC, 9); // tomt block
		s.lagg(0, 1); // LDR
		s.lagg(3, 2);
		for (int i = 0; i < 4; i++) { // hela bilden: 8191
			s.lagg(0x1FFF, 13);
		}
		for (int c = 0; c < 4; c++) {
			s.lagg((uint32_t)lo[c] * 257u, 16);
		}
		return;
	}
	const int K = alfa ? 4 : 3;
	for (float &v : m) {
		v /= 16.f;
	}
	float kov[4][4] = {};
	for (int i = 0; i < 16; i++) {
		for (int a = 0; a < K; a++) {
			for (int b = a; b < K; b++) {
				kov[a][b] += (px[i * 4 + a] - m[a]) * (px[i * 4 + b] - m[b]);
			}
		}
	}
	float ax[4] = { 0, 0, 0, 0 };
	{ // börja längs den axel som varierar mest
		int st = 0;
		for (int a = 1; a < K; a++) {
			if (kov[a][a] > kov[st][st]) {
				st = a;
			}
		}
		for (int a = 0; a < K; a++) {
			ax[a] = a <= st ? kov[a][st] : kov[st][a];
		}
	}
	for (int v = 0; v < 6; v++) {
		float ny[4] = {}, l = 0;
		for (int a = 0; a < K; a++) {
			for (int b = 0; b < K; b++) {
				ny[a] += (a <= b ? kov[a][b] : kov[b][a]) * ax[b];
			}
			l += ny[a] * ny[a];
		}
		if (l < 1e-6f) {
			break;
		}
		l = 1.f / std::sqrt(l);
		for (int a = 0; a < K; a++) {
			ax[a] = ny[a] * l;
		}
	}
	float t0 = 1e9f, t1 = -1e9f, t[16];
	{
		float l = 0;
		for (int a = 0; a < K; a++) {
			l += ax[a] * ax[a];
		}
		l = l > 1e-12f ? 1.f / std::sqrt(l) : 0.f;
		for (int a = 0; a < K; a++) {
			ax[a] *= l;
		}
	}
	for (int i = 0; i < 16; i++) {
		t[i] = 0;
		for (int a = 0; a < K; a++) {
			t[i] += (px[i * 4 + a] - m[a]) * ax[a];
		}
		t0 = std::min(t0, t[i]);
		t1 = std::max(t1, t[i]);
	}
	float e0[4], e1[4];
	for (int a = 0; a < 4; a++) {
		e0[a] = a < K ? m[a] + ax[a] * t0 : 255.f;
		e1[a] = a < K ? m[a] + ax[a] * t1 : 255.f;
	}
	int bast_e[2][4] = {}, bast_w[16] = {};
	float bast_fel = 1e30f;
	for (int varv = 0; varv < 3; varv++) { // hörn -> vikter -> bättre hörn
		int q[2][4];
		int tal[2][4]; // det som skrivs i blocket
		for (int a = 0; a < 4; a++) {
			for (int k = 0; k < 2; k++) {
				const float v = klamp(k ? e1[a] : e0[a], 0.f, 255.f);
				const int h8 = (int)(v + .5f);
				tal[k][a] = alfa ? t192().till[h8] : h8;
				q[k][a] = alfa ? t192().av[tal[k][a]] : h8;
			}
		}
		float d[4], l = 0;
		for (int a = 0; a < K; a++) {
			d[a] = (float)(q[1][a] - q[0][a]);
			l += d[a] * d[a];
		}
		float fel = 0;
		int w[16];
		for (int i = 0; i < 16; i++) {
			float u = 0;
			for (int a = 0; a < K; a++) {
				u += (px[i * 4 + a] - q[0][a]) * d[a];
			}
			u = l > 0 ? klamp(u / l, 0.f, 1.f) : 0.f;
			w[i] = (int)(u * 7.f + .5f);
			const float r = VIKT[w[i]] / 64.f;
			for (int a = 0; a < K; a++) {
				const float e = px[i * 4 + a] - (q[0][a] + d[a] * r);
				fel += e * e;
			}
		}
		if (fel < bast_fel) {
			bast_fel = fel;
			std::memcpy(bast_e, tal, sizeof tal);
			std::memcpy(bast_w, w, sizeof w);
		}
		// minsta kvadrat: vilka hörn passar vikterna bäst?
		float aa = 0, ab = 0, bb = 0, ya[4] = {}, yb[4] = {};
		for (int i = 0; i < 16; i++) {
			const float b = VIKT[w[i]] / 64.f, a = 1.f - b;
			aa += a * a, ab += a * b, bb += b * b;
			for (int c = 0; c < K; c++) {
				ya[c] += a * px[i * 4 + c];
				yb[c] += b * px[i * 4 + c];
			}
		}
		const float det = aa * bb - ab * ab;
		if (std::fabs(det) < 1e-4f) {
			break;
		}
		for (int c = 0; c < K; c++) {
			e0[c] = (bb * ya[c] - ab * yb[c]) / det;
			e1[c] = (aa * yb[c] - ab * ya[c]) / det;
		}
	}
	// Summan av hörn två får inte vara mindre än hörn ett, annars tolkas blocket som blåförskjutet.
	const int s0 = bast_e[0][0] + bast_e[0][1] + bast_e[0][2], s1 = bast_e[1][0] + bast_e[1][1] + bast_e[1][2];
	if (alfa) { // jämför på samma skala som avkodaren
		int u0 = 0, u1 = 0;
		for (int c = 0; c < 3; c++) {
			u0 += t192().av[bast_e[0][c]];
			u1 += t192().av[bast_e[1][c]];
		}
		if (u1 < u0) {
			std::swap(bast_e[0], bast_e[1]);
			for (int &w : bast_w) {
				w = 7 - w;
			}
		}
	} else if (s1 < s0) {
		std::swap(bast_e[0], bast_e[1]);
		for (int &w : bast_w) {
			w = 7 - w;
		}
	}
	Skrivare s{ ut };
	s.lagg(LAGE, 11);
	s.lagg(0, 2); // en partition
	s.lagg(alfa ? 12 : 8, 4); // RGBA eller RGB, direkt
	if (!alfa) {
		for (int c = 0; c < 3; c++) {
			s.lagg((uint32_t)bast_e[0][c], 8);
			s.lagg((uint32_t)bast_e[1][c], 8);
		}
	} else {
		int v[10] = {};
		for (int c = 0; c < 4; c++) {
			v[c * 2] = bast_e[0][c];
			v[c * 2 + 1] = bast_e[1][c];
		}
		static const int BIT[5] = { 2, 2, 1, 2, 1 };
		for (int g = 0; g < 2; g++) {
			const int *w = v + g * 5;
			int T = t192().T[w[0] >> 6][w[1] >> 6][w[2] >> 6][w[3] >> 6][w[4] >> 6];
			for (int i = 0; i < (g ? 3 : 5); i++) {
				s.lagg((uint32_t)(w[i] & 63), 6);
				s.lagg((uint32_t)(T & ((1 << BIT[i]) - 1)), BIT[i]);
				T >>= BIT[i];
			}
		}
	}
	for (int i = 0; i < 16; i++) { // vikterna ligger baklänges från blockets slut
		for (int b = 0; b < 3; b++) {
			const int n = 127 - (i * 3 + b);
			ut[n >> 3] |= (uint8_t)(((bast_w[i] >> b) & 1) << (n & 7));
		}
	}
}

void astc_las(const uint8_t b[16], uint8_t ut[64]) {
	if ((las(b, 0, 9)) == 0x1FC) {
		for (int i = 0; i < 16; i++) {
			for (int c = 0; c < 4; c++) {
				ut[i * 4 + c] = (uint8_t)(las(b, 64 + c * 16, 16) >> 8);
			}
		}
		return;
	}
	const bool alfa = las(b, 13, 4) == 12;
	int e[2][4] = { { 0, 0, 0, 255 }, { 0, 0, 0, 255 } };
	if (!alfa) {
		for (int i = 0; i < 6; i++) {
			e[i & 1][i >> 1] = (int)las(b, 17 + i * 8, 8);
		}
	} else {
		static const int BIT[5] = { 2, 2, 1, 2, 1 };
		int p = 17;
		for (int g = 0; g < 2; g++) {
			const int n = g ? 3 : 5;
			int m[5] = {}, T = 0, hur = 0;
			for (int i = 0; i < n; i++) {
				m[i] = (int)las(b, p, 6);
				T |= (int)las(b, p + 6, BIT[i]) << hur;
				hur += BIT[i];
				p += 6 + BIT[i];
			}
			for (int i = 0; i < n; i++) {
				const int k = g * 5 + i;
				e[k & 1][k >> 1] = t192().av[t192().siffror[T][i] << 6 | m[i]];
			}
		}
	}
	for (int i = 0; i < 16; i++) {
		int w = 0;
		for (int k = 0; k < 3; k++) {
			const int n = 127 - (i * 3 + k);
			w |= ((b[n >> 3] >> (n & 7)) & 1) << k;
		}
		const int v = VIKT[w];
		for (int c = 0; c < 4; c++) {
			const int c0 = e[0][c] * 257, c1 = e[1][c] * 257;
			ut[i * 4 + c] = (uint8_t)(((c0 * (64 - v) + c1 * v + 32) >> 6) >> 8);
		}
	}
}

void astc_packa(const uint8_t *px, int b, int h, uint8_t *ut, int tradar) {
	const int bx = (b + 3) / 4, by = (h + 3) / 4;
	std::atomic<int> rad{ 0 };
	auto jobb = [&]() {
		uint8_t k[64];
		for (int y; (y = rad.fetch_add(1)) < by;) {
			for (int x = 0; x < bx; x++) {
				for (int j = 0; j < 4; j++) {
					const uint8_t *r = px + (size_t)std::min(h - 1, y * 4 + j) * b * 4;
					if (x * 4 + 4 <= b) {
						std::memcpy(k + j * 16, r + x * 16, 16);
					} else {
						for (int i = 0; i < 4; i++) {
							std::memcpy(k + j * 16 + i * 4, r + (size_t)std::min(b - 1, x * 4 + i) * 4, 4);
						}
					}
				}
				astc_block(k, ut + ((size_t)y * bx + x) * 16);
			}
		}
	};
	std::vector<std::thread> t;
	for (int i = 1; i < tradar; i++) {
		t.emplace_back(jobb);
	}
	jobb();
	for (std::thread &q : t) {
		q.join();
	}
}

} // namespace jakt
