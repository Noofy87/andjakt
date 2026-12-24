// Vingslag – bakar landskapet på datorn: träd och vass ritas av från detaljerade modeller, ljussätts med himlens riktiga sol och
// läggs ihop med himlen till en panoramabild per miljö. Spelaren står stilla, så allt bortom 45 meter kan vara färdigräknat.
//
//   landskap bild <recept.txt> <utmapp>              ritar av modeller till bilder med färg, riktning, djup och skugga
//   landskap miljo <miljo.txt> <bildmapp> <utfil>    himmel + skog + atlas för en miljö
#include "../src/mark.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#define NOMINMAX
#include <windows.h>
#undef RGB
#undef near
#undef far

using namespace jakt;
using u8 = uint8_t;

static float slin[256];
static inline float srgb(float x) { return x <= .0031308f ? 12.92f * x : 1.055f * std::pow(x, 1 / 2.4f) - .055f; }
static inline float hashf(uint32_t a) {
	a = (a ^ 61u) ^ (a >> 16);
	a *= 9u;
	a ^= a >> 4;
	a *= 0x27d4eb2du;
	a ^= a >> 15;
	return (a >> 8) * (1.f / 16777216.f);
}
// Samma tonkurva som i spelets shader (ljus.gdshaderinc).
static inline float ton(float x) { return klamp((x * (2.51f * x + .03f)) / (x * (2.43f * x + .59f) + .14f), 0.f, 1.f); }

struct Fil { // en fil läst direkt från disken, utan att fylla minnet
	u8 *p = nullptr;
	size_t n = 0;
	bool oppna(const std::string &namn, size_t skriv = 0) {
		HANDLE f = CreateFileA(namn.c_str(), skriv ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ, nullptr, skriv ? CREATE_ALWAYS : OPEN_EXISTING, 0, nullptr);
		if (f == INVALID_HANDLE_VALUE) {
			std::fprintf(stderr, "kan inte öppna %s\n", namn.c_str());
			std::exit(2);
		}
		LARGE_INTEGER s;
		GetFileSizeEx(f, &s);
		n = skriv ? skriv : (size_t)s.QuadPart;
		HANDLE m = CreateFileMappingA(f, nullptr, skriv ? PAGE_READWRITE : PAGE_READONLY, (DWORD)((uint64_t)n >> 32), (DWORD)n, nullptr);
		p = m ? (u8 *)MapViewOfFile(m, skriv ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, 0) : nullptr;
		if (!p) {
			std::fprintf(stderr, "kan inte läsa %s\n", namn.c_str());
			std::exit(2);
		}
		return true;
	}
};

// ================================================================ rita av modeller

struct Textur {
	struct Niva {
		int b, h;
		std::vector<u8> d;
	};
	std::vector<Niva> m;
	void las(const std::string &namn, int b, int h) {
		std::ifstream f(namn, std::ios::binary);
		Niva n{ b, h, std::vector<u8>((size_t)b * h * 4) };
		f.read((char *)n.d.data(), (std::streamsize)n.d.size());
		m.push_back(std::move(n));
		while (m.back().b > 1 && m.back().h > 1) {
			const Niva &a = m.back();
			Niva c{ a.b / 2, a.h / 2, std::vector<u8>((size_t)(a.b / 2) * (a.h / 2) * 4) };
			for (int y = 0; y < c.h; y++) {
				for (int x = 0; x < c.b; x++) {
					float s[4] = { 0, 0, 0, 0 }, q[3] = { 0, 0, 0 };
					for (int k = 0; k < 4; k++) {
						const u8 *t = &a.d[((size_t)(y * 2 + (k >> 1)) * a.b + x * 2 + (k & 1)) * 4];
						for (int i = 0; i < 3; i++) {
							s[i] += slin[t[i]] * t[3];
							q[i] += slin[t[i]];
						}
						s[3] += t[3];
					}
					u8 *u = &c.d[((size_t)y * c.b + x) * 4];
					for (int i = 0; i < 3; i++) {
						u[i] = (u8)(srgb(s[3] > 1 ? s[i] / s[3] : q[i] / 4) * 255.f + .5f);
					}
					u[3] = (u8)(s[3] / 4 + .5f);
				}
			}
			m.push_back(std::move(c));
		}
	}
	const u8 *vid(float u, float v, int niva) const {
		const Niva &n = m[(size_t)std::max(0, std::min(niva, (int)m.size() - 1))];
		int x = (int)((u - std::floor(u)) * n.b), y = (int)((v - std::floor(v)) * n.h);
		return &n.d[((size_t)std::min(y, n.h - 1) * n.b + std::min(x, n.b - 1)) * 4];
	}
};
struct Prim {
	const u8 *pos, *nrm, *uv, *idx;
	int sp, sn, su, it;
	size_t nv, ni;
	int tex;
	float uo, vo, us, vs, tint[3], puff;
	int fran, till; // vilka placeringar den gäller
};
struct Inst {
	float x, y, z, vrid, s;
};

constexpr int GPX = 16; // färg 3, alfa, riktning 3, himmel, sol från åtta håll
struct Sprite { // färdig bild av en modell
	int b = 0, h = 0;
	float ppm = 1, x0 = 0, y1 = 0; // px per meter, vänsterkant, överkant
	std::vector<u8> g; // b*h*8: färg, alfa, riktning, himmel
	std::vector<float> z; // djup mot betraktaren
	int gx = 0, gy = 0, gz = 0;
	float cell = .2f, ox = 0, oy = 0, oz = 0;
	std::vector<float> tat; // täthet i ett rutnät, för skuggorna
	struct Niva {
		int b, h;
		std::vector<u8> d;
	};
	std::vector<Niva> m;

	void spara(const std::string &namn) const {
		std::ofstream f(namn, std::ios::binary);
		int32_t i[5] = { b, h, gx, gy, gz };
		float r[7] = { ppm, x0, y1, cell, ox, oy, oz };
		f.write((const char *)i, sizeof i);
		f.write((const char *)r, sizeof r);
		f.write((const char *)g.data(), (std::streamsize)g.size());
		f.write((const char *)z.data(), (std::streamsize)(z.size() * 4));
		f.write((const char *)tat.data(), (std::streamsize)(tat.size() * 4));
	}
	bool las(const std::string &namn) {
		std::ifstream f(namn, std::ios::binary);
		if (!f) {
			return false;
		}
		int32_t i[5];
		float r[7];
		f.read((char *)i, sizeof i);
		f.read((char *)r, sizeof r);
		b = i[0], h = i[1], gx = i[2], gy = i[3], gz = i[4];
		ppm = r[0], x0 = r[1], y1 = r[2], cell = r[3], ox = r[4], oy = r[5], oz = r[6];
		g.resize((size_t)b * h * 8);
		z.resize((size_t)b * h);
		tat.resize((size_t)gx * gy * gz);
		f.read((char *)g.data(), (std::streamsize)g.size());
		f.read((char *)z.data(), (std::streamsize)(z.size() * 4));
		f.read((char *)tat.data(), (std::streamsize)(tat.size() * 4));
		return (bool)f;
	}
	float genom(V3 p, V3 d, float skarp) const { // hur mycket ljus som når p från hållet d
		float s = 0;
		const float st = cell * .9f;
		p = p + d * (cell * 1.1f);
		for (int k = 0; k < 90; k++) {
			const int x = (int)((p.x - ox) / cell), y = (int)((p.y - oy) / cell), z_ = (int)((p.z - oz) / cell);
			if (y >= gy || x < 0 || z_ < 0 || x >= gx || z_ >= gz) {
				break;
			}
			if (y < 0) {
				return 0;
			}
			s += tat[((size_t)y * gz + z_) * gx + x] * st;
			if (s * skarp > 6) {
				return 0;
			}
			p = p + d * st;
		}
		return std::exp(-s * skarp);
	}
	void himmel() { // hur mycket av himlen varje punkt ser
		static const int N = 14;
		V3 d[N];
		for (int i = 0; i < N; i++) {
			const float u = (i + .5f) / N, r = std::sqrt(u), v = i * 2.39996f;
			d[i] = norm(V3{ r * std::cos(v), std::sqrt(1 - u) + .12f, r * std::sin(v) });
		}
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < b; x++) {
				u8 *q = &g[((size_t)y * b + x) * 8];
				if (!q[3]) {
					continue;
				}
				const V3 p{ x0 + (x + .5f) / ppm, y1 - (y + .5f) / ppm, z[(size_t)y * b + x] };
				float s = 0;
				for (const V3 &e : d) {
					s += genom(p, e, .55f);
				}
				q[7] = (u8)(klamp(s / N, 0.f, 1.f) * 255.f + .5f);
			}
		}
	}
	void nivaer(float solhojd) { // räkna solens skuggor från åtta håll och bygg mindre bilder
		m.clear();
		Niva n{ b, h, std::vector<u8>((size_t)b * h * GPX) };
		V3 s[8];
		for (int i = 0; i < 8; i++) { // 0 = solen bakom betraktaren, sedan åt höger
			const float a = i * PI / 4;
			s[i] = { std::sin(a) * std::cos(solhojd), std::sin(solhojd), std::cos(a) * std::cos(solhojd) };
		}
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < b; x++) {
				const u8 *q = &g[((size_t)y * b + x) * 8];
				u8 *u = &n.d[((size_t)y * b + x) * GPX];
				if (!q[3]) {
					continue;
				}
				std::memcpy(u, q, 8);
				const V3 p{ x0 + (x + .5f) / ppm, y1 - (y + .5f) / ppm, z[(size_t)y * b + x] };
				for (int i = 0; i < 8; i++) {
					u[8 + i] = (u8)(genom(p, s[i], .8f) * 255.f + .5f);
				}
			}
		}
		m.push_back(std::move(n));
		while (m.back().b > 2 && m.back().h > 2) {
			const Niva &a = m.back();
			Niva c{ a.b / 2, a.h / 2, std::vector<u8>((size_t)(a.b / 2) * (a.h / 2) * GPX) };
			for (int y = 0; y < c.h; y++) {
				for (int x = 0; x < c.b; x++) {
					float t[GPX] = {};
					for (int k = 0; k < 4; k++) {
						const u8 *q = &a.d[((size_t)(y * 2 + (k >> 1)) * a.b + x * 2 + (k & 1)) * GPX];
						for (int i = 0; i < GPX; i++) {
							t[i] += i == 3 ? q[3] : (i < 3 ? slin[q[i]] : (float)q[i]) * q[3];
						}
					}
					u8 *u = &c.d[((size_t)y * c.b + x) * GPX];
					for (int i = 0; i < GPX && t[3] > 0; i++) {
						u[i] = (u8)((i == 3 ? t[3] / 4 : (i < 3 ? srgb(t[i] / t[3]) * 255.f : t[i] / t[3])) + .5f);
					}
				}
			}
			m.push_back(std::move(c));
		}
	}
	// Mjuk avläsning. Ger färgen (linjär), riktningen, himmel och sol, och alfa som svar.
	float hamta(float x, float y, int niva, float solhall, float *ut) const {
		const Niva &n = m[(size_t)niva];
		x = x / (1 << niva) - .5f;
		y = y / (1 << niva) - .5f;
		const int xi = (int)std::floor(x), yi = (int)std::floor(y);
		const float fx = x - xi, fy = y - yi;
		const float sh = (solhall < 0 ? solhall + 2 * PI : solhall) / (PI / 4);
		const int s0 = (int)sh & 7, s1 = (s0 + 1) & 7;
		const float sf = sh - std::floor(sh);
		float a = 0;
		for (int i = 0; i < 8; i++) {
			ut[i] = 0;
		}
		for (int k = 0; k < 4; k++) {
			const int px = xi + (k & 1), py = yi + (k >> 1);
			if (px < 0 || py < 0 || px >= n.b || py >= n.h) {
				continue;
			}
			const u8 *q = &n.d[((size_t)py * n.b + px) * GPX];
			const float w = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy) * q[3] * (1 / 255.f);
			a += w;
			ut[0] += slin[q[0]] * w;
			ut[1] += slin[q[1]] * w;
			ut[2] += slin[q[2]] * w;
			for (int i = 0; i < 3; i++) {
				ut[3 + i] += (q[4 + i] * (2 / 255.f) - 1) * w;
			}
			ut[6] += q[7] * w * (1 / 255.f);
			ut[7] += bland((float)q[8 + s0], (float)q[8 + s1], sf) * w * (1 / 255.f);
		}
		if (a > 1e-4f) {
			for (int i = 0; i < 8; i++) {
				ut[i] /= a;
			}
		}
		return a;
	}
};

static uint32_t index(const Prim &p, size_t i) {
	return p.it == 5125 ? ((const uint32_t *)p.idx)[i] : (p.it == 5123 ? ((const uint16_t *)p.idx)[i] : p.idx[i]);
}

static void rita(const std::string &namn, float ppm, float vrid, const std::vector<Prim> &pr, const std::vector<Inst> &in, const std::vector<Textur> &tex, const std::string &ut) {
	constexpr int SS = 3;
	const float c0 = std::cos(vrid), s0 = std::sin(vrid);
	auto till = [&](V3 p) { return V3{ p.x * c0 + p.z * s0, p.y, -p.x * s0 + p.z * c0 }; };
	auto pos = [&](const Prim &p, uint32_t i, const Inst &q, float ci, float si) {
		const float *f = (const float *)(p.pos + (size_t)i * p.sp);
		return till(V3{ (f[0] * ci + f[2] * si) * q.s + q.x, f[1] * q.s + q.y, (-f[0] * si + f[2] * ci) * q.s + q.z });
	};
	V3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f };
	for (const Prim &p : pr) {
		for (int k = p.fran; k < p.till; k++) {
			const float ci = std::cos(in[k].vrid), si = std::sin(in[k].vrid);
			for (size_t i = 0; i < p.nv; i += p.nv > 200000 ? 7 : 1) {
				const V3 q = pos(p, (uint32_t)i, in[k], ci, si);
				lo = { std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z) };
				hi = { std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z) };
			}
		}
	}
	lo.y = std::max(lo.y, -.12f);
	Sprite sp;
	sp.ppm = ppm;
	sp.b = (int)std::ceil((hi.x - lo.x) * ppm) + 4;
	sp.h = (int)std::ceil((hi.y - lo.y) * ppm) + 4;
	sp.x0 = lo.x - 2 / ppm;
	sp.y1 = hi.y + 2 / ppm;
	const float storst = std::max(hi.y - lo.y, std::max(hi.x - lo.x, hi.z - lo.z));
	sp.cell = storst / 84.f;
	sp.ox = lo.x - sp.cell, sp.oy = lo.y, sp.oz = lo.z - sp.cell;
	sp.gx = (int)((hi.x - lo.x) / sp.cell) + 3, sp.gy = (int)((hi.y - lo.y) / sp.cell) + 2, sp.gz = (int)((hi.z - lo.z) / sp.cell) + 3;
	sp.tat.assign((size_t)sp.gx * sp.gy * sp.gz, 0.f);
	const int B = sp.b * SS, H = sp.h * SS;
	std::vector<float> zb((size_t)B * H, -1e9f);
	std::vector<u8> fb((size_t)B * H * 6, 0);
	const float px = ppm * SS;
	uint32_t tri = 0;
	for (const Prim &p : pr) {
		const Textur &t = tex[(size_t)p.tex];
		for (int k = p.fran; k < p.till; k++) {
			const float ci = std::cos(in[k].vrid), si = std::sin(in[k].vrid);
			for (size_t i = 0; i + 2 < p.ni; i += 3) {
				tri++;
				V3 q[3], n[3];
				float uv[3][2];
				for (int j = 0; j < 3; j++) {
					const uint32_t v = index(p, i + (size_t)j);
					q[j] = pos(p, v, in[k], ci, si);
					const float *f = (const float *)(p.nrm + (size_t)v * p.sn), *g = (const float *)(p.uv + (size_t)v * p.su);
					n[j] = till(V3{ f[0] * ci + f[2] * si, f[1], -f[0] * si + f[2] * ci });
					uv[j][0] = g[0] * p.us + p.uo;
					uv[j][1] = g[1] * p.vs + p.vo;
				}
				const float ax = (q[0].x - sp.x0) * px, ay = (sp.y1 - q[0].y) * px, bx = (q[1].x - sp.x0) * px, by = (sp.y1 - q[1].y) * px, cx = (q[2].x - sp.x0) * px,
							cy = (sp.y1 - q[2].y) * px;
				const float yta = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
				const float uvy = std::fabs((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[2][0] - uv[0][0]) * (uv[1][1] - uv[0][1])) * t.m[0].b * t.m[0].h;
				const float yta3 = langd(kryss(q[1] - q[0], q[2] - q[0]));
				const int niva = (int)(.5f * std::log2(std::max(1.f, uvy / std::max(yta3 * px * px, .05f))) + .3f);
				{ // tätheten, för skuggor
					const V3 m = (q[0] + q[1] + q[2]) * (1 / 3.f);
					const u8 *a = t.vid((uv[0][0] + uv[1][0] + uv[2][0]) / 3, (uv[0][1] + uv[1][1] + uv[2][1]) / 3, niva + 2);
					const int gx = (int)((m.x - sp.ox) / sp.cell), gy = (int)((m.y - sp.oy) / sp.cell), gz = (int)((m.z - sp.oz) / sp.cell);
					if (gx >= 0 && gy >= 0 && gz >= 0 && gx < sp.gx && gy < sp.gy && gz < sp.gz) {
						sp.tat[((size_t)gy * sp.gz + gz) * sp.gx + gx] += yta3 * .5f * (a[3] / 255.f) * .5f / (sp.cell * sp.cell * sp.cell);
					}
				}
				if (std::fabs(yta) < 1e-6f) {
					continue;
				}
				const int x0 = std::max(0, (int)std::floor(std::min(ax, std::min(bx, cx)))), x1 = std::min(B - 1, (int)std::ceil(std::max(ax, std::max(bx, cx))));
				const int y0 = std::max(0, (int)std::floor(std::min(ay, std::min(by, cy)))), y1 = std::min(H - 1, (int)std::ceil(std::max(ay, std::max(by, cy))));
				const float iy = 1 / yta;
				for (int y = y0; y <= y1; y++) {
					for (int x = x0; x <= x1; x++) {
						const float fx = x + .5f, fy = y + .5f;
						const float w1 = ((fx - ax) * (cy - ay) - (cx - ax) * (fy - ay)) * iy, w2 = ((bx - ax) * (fy - ay) - (fx - ax) * (by - ay)) * iy, w0 = 1 - w1 - w2;
						if (w0 < 0 || w1 < 0 || w2 < 0) {
							continue;
						}
						const float z = q[0].z * w0 + q[1].z * w1 + q[2].z * w2;
						const size_t o = (size_t)y * B + x;
						if (z <= zb[o]) {
							continue;
						}
						const u8 *c = t.vid(uv[0][0] * w0 + uv[1][0] * w1 + uv[2][0] * w2, uv[0][1] * w0 + uv[1][1] * w1 + uv[2][1] * w2, niva);
						if (c[3] < 250 && c[3] * (1 / 255.f) <= hashf((uint32_t)o * 3u + tri * 7919u) * .92f + .04f) {
							continue;
						}
						zb[o] = z;
						V3 nn = norm(n[0] * w0 + n[1] * w1 + n[2] * w2);
						if (nn.z < 0 && p.puff > 0) {
							nn = -nn;
						}
						if (p.puff > 0) { // löv: låt hela kronans form styra ljuset
							const V3 m = q[0] * w0 + q[1] * w1 + q[2] * w2;
							const float yy = lo.y + (hi.y - lo.y) * .35f;
							const V3 r = norm(V3{ m.x - (lo.x + hi.x) * .5f, (m.y - yy) * .55f, m.z - (lo.z + hi.z) * .5f });
							nn = norm(bland(nn, r, p.puff));
						}
						u8 *u = &fb[o * 6];
						for (int j = 0; j < 3; j++) {
							u[j] = (u8)(srgb(klamp(slin[c[j]] * p.tint[j], 0.f, 1.f)) * 255.f + .5f);
							u[3 + j] = (u8)(((&nn.x)[j] * .5f + .5f) * 255.f + .5f);
						}
					}
				}
			}
		}
	}
	sp.g.assign((size_t)sp.b * sp.h * 8, 0);
	sp.z.assign((size_t)sp.b * sp.h, 0.f);
	for (int y = 0; y < sp.h; y++) {
		for (int x = 0; x < sp.b; x++) {
			float s[6] = {}, z = 0;
			int n = 0;
			for (int j = 0; j < SS * SS; j++) {
				const size_t o = (size_t)(y * SS + j / SS) * B + x * SS + j % SS;
				if (zb[o] > -1e8f) {
					n++;
					z += zb[o];
					for (int i = 0; i < 6; i++) {
						s[i] += i < 3 ? slin[fb[o * 6 + i]] : fb[o * 6 + i];
					}
				}
			}
			if (n) {
				u8 *u = &sp.g[((size_t)y * sp.b + x) * 8];
				for (int i = 0; i < 3; i++) {
					u[i] = (u8)(srgb(s[i] / n) * 255.f + .5f);
					u[4 + i] = (u8)(s[3 + i] / n + .5f);
				}
				u[3] = (u8)(n * 255 / (SS * SS));
				sp.z[(size_t)y * sp.b + x] = z / n;
			}
		}
	}
	sp.himmel();
	sp.spara(ut + "/" + namn + ".spr");
	std::printf("  %-18s %4d x %4d px, %u trianglar\n", namn.c_str(), sp.b, sp.h, tri);
	std::fflush(stdout);
}

static int bild(const char *recept, const std::string &ut) {
	std::ifstream f(recept);
	std::string rad;
	std::map<std::string, Fil> filer;
	std::vector<Textur> tex;
	std::map<std::string, int> texnr;
	std::vector<Prim> pr;
	std::vector<Inst> in;
	std::string namn;
	float ppm = 34, vrid = 0;
	while (std::getline(f, rad)) {
		std::istringstream r(rad);
		std::string o;
		r >> o;
		if (o == "modell") {
			r >> namn >> ppm >> vrid;
			pr.clear();
			in.clear();
		} else if (o == "plats") {
			Inst i;
			r >> i.x >> i.y >> i.z >> i.vrid >> i.s;
			in.push_back(i);
		} else if (o == "prim") {
			Prim p;
			std::string bin, t;
			size_t po, no, uo, io;
			int tb, th;
			r >> bin >> po >> p.sp >> no >> p.sn >> uo >> p.su >> p.nv >> io >> p.it >> p.ni >> t >> tb >> th >> p.uo >> p.vo >> p.us >> p.vs >> p.tint[0] >> p.tint[1] >> p.tint[2] >> p.puff >> p.fran >> p.till;
			if (!filer.count(bin)) {
				filer[bin].oppna(bin);
			}
			const u8 *b = filer[bin].p;
			p.pos = b + po, p.nrm = b + no, p.uv = b + uo, p.idx = b + io;
			if (!texnr.count(t)) {
				texnr[t] = (int)tex.size();
				tex.emplace_back();
				tex.back().las(t, tb, th);
			}
			p.tex = texnr[t];
			pr.push_back(p);
		} else if (o == "rita") {
			rita(namn, ppm, vrid, pr, in, tex, ut);
		}
	}
	return 0;
}

// ================================================================ miljön

constexpr int PB = 8192, PH = 2136; // panoramats storlek; nedersta raden ligger 3,87 grader under horisonten
constexpr float GR = 360.f / PB;
constexpr float OGA = 1.58f; // ögats höjd över bryggan

struct RGB {
	float r = 0, g = 0, b = 0;
	RGB operator*(float s) const { return { r * s, g * s, b * s }; }
	RGB operator+(RGB o) const { return { r + o.r, g + o.g, b + o.b }; }
	RGB operator*(RGB o) const { return { r * o.r, g * o.g, b * o.b }; }
};
static RGB rgbe(const u8 *q) {
	if (!q[3]) {
		return {};
	}
	const float s = std::ldexp(1.f, q[3] - 136);
	return { q[0] * s, q[1] * s, q[2] * s };
}

struct Sort {
	std::string namn;
	float vikt, kant, djup; // hur ofta: överlag, i skogsbrynet, inne i skogen
	float hojd; // önskad höjd i meter (0 = modellens egen)
	RGB ton{ 1, 1, 1 };
	float az = 0; // atlasen: åt vilket håll växten står
	Sprite s;
};
struct Miljo {
	std::string hdr;
	float solaz = -60, expo = 1, dim = .004f, dis = 0, dis_h = 1.5f, solstyrka = 1, solmin = 0, dimtak = 1.f, lyft = 0;
	RGB dimton{ 1, 1, 1 }, mark{ .10f, .12f, .05f };
	std::vector<Sort> trad, atlas;
	float tat = 1, berg = 1;
};

static int miljo(const char *fil, const std::string &bilder, const std::string &ut) {
	Miljo M;
	{
		std::ifstream f(fil);
		std::string rad;
		while (std::getline(f, rad)) {
			std::istringstream r(rad);
			std::string o;
			r >> o;
			if (o == "hdr") {
				std::getline(r, M.hdr);
				M.hdr = M.hdr.substr(M.hdr.find_first_not_of(' '));
			} else if (o == "sol") {
				r >> M.solaz >> M.solstyrka >> M.solmin >> M.lyft;
			} else if (o == "expo") {
				r >> M.expo;
			} else if (o == "dimma") {
				r >> M.dim >> M.dimton.r >> M.dimton.g >> M.dimton.b >> M.dimtak;
			} else if (o == "dis") {
				r >> M.dis >> M.dis_h;
			} else if (o == "mark") {
				r >> M.mark.r >> M.mark.g >> M.mark.b;
			} else if (o == "skog") {
				r >> M.tat >> M.berg;
			} else if (o == "trad" || o == "atlas") {
				Sort s;
				r >> s.namn;
				if (o == "trad") {
					r >> s.kant >> s.djup >> s.hojd;
				}
				r >> s.ton.r >> s.ton.g >> s.ton.b;
				if (o == "atlas") {
					r >> s.az;
				}
				if (!s.s.las(bilder + "/" + s.namn + ".spr")) {
					std::fprintf(stderr, "saknar %s\n", s.namn.c_str());
					return 2;
				}
				(o == "trad" ? M.trad : M.atlas).push_back(std::move(s));
			}
		}
	}
	// --- läs himlen, rad för rad ---
	Fil h;
	h.oppna(M.hdr);
	size_t o = 0;
	int tomrad = 0;
	std::string rad;
	int HB = 0, HH = 0;
	while (o < h.n) {
		const char c = (char)h.p[o++];
		if (c == '\n') {
			if (rad.empty()) {
				tomrad = 1;
			} else if (tomrad) {
				std::sscanf(rad.c_str(), "-Y %d +X %d", &HH, &HB);
				break;
			}
			rad.clear();
		} else {
			rad += c;
		}
	}
	if (HB != PB) {
		std::fprintf(stderr, "oväntad storlek %d x %d\n", HB, HH);
		return 2;
	}
	std::vector<u8> him((size_t)PB * (HH / 2) * 4), r((size_t)PB * 4);
	double amb[6][3] = {};
	double solv[3] = {}, soltopp = 0;
	std::vector<float> liten(512 * 128 * 3, 0.f);
	for (int y = 0; y < HH / 2; y++) {
		if (h.p[o] != 2 || h.p[o + 1] != 2) {
			std::fprintf(stderr, "okänd packning\n");
			return 2;
		}
		o += 4;
		for (int k = 0; k < 4; k++) {
			for (int x = 0; x < PB;) {
				int n = h.p[o++];
				if (n > 128) {
					n -= 128;
					const u8 v = h.p[o++];
					while (n-- && x < PB) {
						r[(size_t)x++ * 4 + k] = v;
					}
				} else {
					while (n-- && x < PB) {
						r[(size_t)x++ * 4 + k] = h.p[o++];
					}
				}
			}
		}
		std::memcpy(&him[(size_t)y * PB * 4], r.data(), r.size());
		for (int x = 0; x < PB; x++) {
			const RGB c = rgbe(&r[(size_t)x * 4]);
			float *q = &liten[((size_t)(y / 16) * 512 + x / 16) * 3];
			q[0] += c.r / 256;
			q[1] += c.g / 256;
			q[2] += c.b / 256;
		}
	}
	// --- solen: den ljusaste fläcken, och hur mycket den ger utöver himlen runt om ---
	int sx = 0, sy = 0;
	for (int i = 0; i < 512 * 128; i++) {
		const double l = liten[i * 3] + liten[i * 3 + 1] + liten[i * 3 + 2];
		if (l > soltopp) {
			soltopp = l, sx = i % 512, sy = i / 512;
		}
	}
	{
		double bx = 0, by = 0, bw = 0;
		for (int y = std::max(0, sy * 16 - 60); y < std::min(HH / 2, sy * 16 + 76); y++) {
			for (int x = sx * 16 - 60; x < sx * 16 + 76; x++) {
				const RGB c = rgbe(&him[((size_t)y * PB + ((x + PB) & (PB - 1))) * 4]);
				const double w = std::pow((double)c.r + c.g + c.b, 3.);
				bx += x * w, by += y * w, bw += w;
			}
		}
		bx /= bw, by /= bw;
		const double px = std::pow(2 * PI / PB, 2.), cy = std::cos((.5 - (by + .5) / HH) * PI);
		double ring[3] = {}, rn = 0;
		const int R = 80;
		for (int pass = 0; pass < 2; pass++) {
			for (int y = std::max(0, (int)by - R); y < std::min(HH / 2, (int)by + R); y++) {
				for (int x = (int)bx - (int)(R / cy); x < (int)bx + (int)(R / cy); x++) {
					const double d = std::hypot((x - bx) * cy, y - by);
					const RGB c = rgbe(&him[((size_t)y * PB + ((x + PB) & (PB - 1))) * 4]);
					if (!pass && d > R * .8 && d < R) {
						ring[0] += c.r, ring[1] += c.g, ring[2] += c.b, rn++;
					} else if (pass && d < R * .8) {
						solv[0] += std::max(0., c.r - ring[0] / rn) * px * cy, solv[1] += std::max(0., c.g - ring[1] / rn) * px * cy, solv[2] += std::max(0., c.b - ring[2] / rn) * px * cy;
					}
				}
			}
		}
		sx = (int)bx, sy = (int)by;
	}
	const float solel = ((.5f - (sy + .5f) / HH) * 180.f + M.lyft) / (1 + M.lyft / 90.f) * PI / 180;
	std::vector<float> rad_av((size_t)PH); // vår rad -> källans rad
	for (int y = 0; y < PH; y++) {
		const float e = (.5f - (y + .5f) / HH) * 180.f, k = e - M.lyft * (1 - e / 90.f);
		rad_av[(size_t)y] = klamp((.5f - k / 180.f) * HH - .5f, 0.f, HH / 2 - 1.001f);
	}
	{ // expo i filen är hur ljus den typiska himlen framför spelaren ska bli
		double s = 0;
		int n = 0;
		const int c = sx / 16 - (int)std::lround((M.solaz / 360.f + .5f) * 512) + 256;
		for (int y = 128 - 64; y < 128 - 4; y++) {
			for (int x = -142; x < 142; x++) {
				const float *q = &liten[((size_t)y * 512 + ((c + x + 1024) & 511)) * 3];
				s += std::log(q[0] * .25f + q[1] * .6f + q[2] * .15f + 1e-4f);
				n++;
			}
		}
		M.expo /= (float)std::exp(s / n);
	}
	const int flytt = (int)std::lround(sx - (M.solaz / 360.f + .5f) * PB); // källans kolumn = vår kolumn + flytt
	const float sa = M.solaz * PI / 180;
	const V3 S{ std::sin(sa) * std::cos(solel), std::sin(solel), -std::cos(sa) * std::cos(solel) };
	auto him_vid = [&](int x, int y) {
		const float r_ = rad_av[(size_t)y];
		const int y0 = (int)r_, k = (x + flytt + 4 * PB) & (PB - 1);
		const float f_ = r_ - y0;
		const RGB a = rgbe(&him[((size_t)y0 * PB + k) * 4]);
		return M.lyft > 0 ? a * (1 - f_) + rgbe(&him[((size_t)std::min(y0 + 1, HH / 2 - 1) * PB + k) * 4]) * f_ : a;
	};

	// --- ljuset från himlen mot sex håll (solen själv undantagen) ---
	RGB E = {}; // hur mycket som faller mot marken
	for (int y = 0; y < 128; y++) {
		const float el = (.5f - (y + .5f) / 256) * PI;
		for (int x = 0; x < 512; x++) {
			const float az = ((x + .5f) / 512 - .5f) * 2 * PI;
			const V3 d{ std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el) };
			const float *q = &liten[((size_t)y * 512 + (((x * 16 + flytt + 4 * PB) / 16) & 511)) * 3];
			const float tak = 14.f / M.expo, w = std::cos(el) * (PI / 256) * (2 * PI / 512);
			const float l = std::max(q[0], std::max(q[1], q[2])), sk = l > tak ? tak / l : 1.f;
			const float a[6] = { d.x, -d.x, d.y, -d.y, d.z, -d.z };
			for (int k = 0; k < 6; k++) {
				if (a[k] > 0) {
					for (int i = 0; i < 3; i++) {
						amb[k][i] += q[i] * sk * a[k] * w / PI;
					}
				}
			}
		}
	}
	RGB sol{ (float)solv[0], (float)solv[1], (float)solv[2] };
	sol = sol * (M.solstyrka / PI);
	{ // en sol bakom tunna moln får ändå en tydlig riktning
		const float l = (sol.r + sol.g + sol.b) / 3, a = (float)(amb[2][0] + amb[2][1] + amb[2][2]) / 3, vill = M.solmin * a;
		if (l < vill) {
			const RGB varm{ 1.35f, 1.0f, .62f };
			sol = l > 1e-6f ? sol * (vill / l) : varm * vill;
		}
	}
	E = RGB{ (float)amb[2][0], (float)amb[2][1], (float)amb[2][2] } + sol * std::max(0.f, S.y);
	for (int k = 0; k < 6; k++) { // marken lyser tillbaka
		const float del = k == 3 ? 1.f : (k == 2 ? 0.f : .5f);
		amb[k][0] += del * E.r * M.mark.r, amb[k][1] += del * E.g * M.mark.g, amb[k][2] += del * E.b * M.mark.b;
	}
	auto himmelsljus = [&](V3 n) {
		const float a[3] = { n.x * n.x, n.y * n.y, n.z * n.z };
		const int i[3] = { n.x > 0 ? 0 : 1, n.y > 0 ? 2 : 3, n.z > 0 ? 4 : 5 };
		RGB c;
		for (int k = 0; k < 3; k++) {
			c = c + RGB{ (float)amb[i[k]][0], (float)amb[i[k]][1], (float)amb[i[k]][2] } * a[k];
		}
		return c;
	};

	// --- horisontens färg runt om: dimman och avståndet ska gå mot den ---
	std::vector<RGB> ring(PB / 16);
	{
		std::vector<RGB> t(ring.size());
		for (size_t i = 0; i < ring.size(); i++) {
			RGB c;
			int n = 0;
			for (int y = 0; y < 90; y += 5) {
				for (int x = 0; x < 16; x += 4) {
					RGB q = him_vid((int)i * 16 + x, HH / 2 - 2 - y);
					const float l = std::max(q.r, std::max(q.g, q.b)), tak = M.dimtak / M.expo;
					c = c + q * (l > tak ? tak / l : 1.f);
					n++;
				}
			}
			t[i] = c * (1.f / n);
		}
		for (size_t i = 0; i < ring.size(); i++) {
			RGB c;
			float w = 0;
			for (int k = -28; k <= 28; k++) {
				const float g = std::exp(-k * k / 300.f);
				c = c + t[(i + ring.size() + (size_t)k) % ring.size()] * g;
				w += g;
			}
			ring[i] = c * (1 / w) * M.dimton;
		}
	}
	auto dimfarg = [&](float az) { // az i radianer
		const float x = (az / (2 * PI) + .5f) * ring.size() - .5f;
		const int i = (int)std::floor(x);
		const float f = x - i;
		return ring[(size_t)(i + (int)ring.size()) % ring.size()] * (1 - f) + ring[(size_t)(i + 1 + (int)ring.size()) % ring.size()] * f;
	};
	auto dimma = [&](float avst, float y) { // hur mycket dimma det är mellan ögat och en punkt på höjden y
		const float a = OGA - VATTEN_Y, b = std::max(0.f, y - VATTEN_Y), hh = M.dis_h;
		const float m = std::fabs(a - b) < .01f ? std::exp(-a / hh) : hh * (std::exp(-std::min(a, b) / hh) - std::exp(-std::max(a, b) / hh)) / std::fabs(a - b);
		return 1.f - std::exp(-avst * (M.dim + M.dis * m));
	};

	// --- plantera skogen ---
	for (Sort &s : M.trad) {
		s.s.nivaer(std::max(solel, .06f));
	}
	struct Trad {
		float r, az, y, skala;
		int sort;
		float ton;
	};
	std::vector<Trad> skog;
	Slump sl;
	sl.s = 4711;
	auto valj = [&](float kant) {
		float sum = 0;
		for (const Sort &s : M.trad) {
			sum += bland(s.djup, s.kant, kant);
		}
		float t = sl.f() * sum;
		for (size_t i = 0; i < M.trad.size(); i++) {
			t -= bland(M.trad[i].djup, M.trad[i].kant, kant);
			if (t <= 0) {
				return (int)i;
			}
		}
		return (int)M.trad.size() - 1;
	};
	for (float ra = 178; ra > 44; ra -= 1.6f) {
		const int n = (int)(2 * PI * ra * 1.6f * .085f * M.tat);
		for (int i = 0; i < n; i++) {
			const float r_ = ra + 1.6f * sl.f(), az = (sl.f() * 2 - 1) * PI, x = std::sin(az) * r_, z = -std::cos(az) * r_;
			const float y = markhojd(x, z);
			if (y < VATTEN_Y + .32f) {
				continue;
			}
			const bool fram = std::cos(az) > -.12f && strand_z(x) - z > 0;
			const float rand_ = fram ? 86.f + brus1(az * 5.f) * 7.f + 4.f : 52.f + brus1(az * 7.f + 2.f) * 7.f; // skogsbrynet
			const float in_ = r_ - rand_;
			if (in_ < 0) {
				continue;
			}
			const float glanta = brus1(az * 23.f + r_ * .13f) + brus1(az * 9.f - r_ * .07f + 3.f); // gläntor och klungor
			if (glanta < -.75f || (in_ > 26 && sl.f() < .45f)) {
				continue;
			}
			const int so = valj(1 - mjuk(3.f, 20.f, in_));
			const Sprite &sp = M.trad[(size_t)so].s;
			const float hojd = sp.y1 * (M.trad[(size_t)so].hojd > 0 ? M.trad[(size_t)so].hojd / sp.y1 : 1.f);
			const float hv = (.72f + .50f * sl.f()) * (1.f + .13f * brus1(az * 13.f + 1.f)) * bland(.82f, 1.f, mjuk(0.f, 14.f, in_));
			skog.push_back({ r_, az, y - .1f, hojd / sp.y1 * hv, so, .80f + .4f * sl.f() });
		}
	}
	std::sort(skog.begin(), skog.end(), [](const Trad &a, const Trad &b) { return a.r > b.r; });

	Fil uf;
	uf.oppna(ut + ".rgb", (size_t)PB * PH * 3);
	constexpr int RB = 512, RH = 256;
	std::vector<RGB> spegel((size_t)RB * RH);
	constexpr int REMSA = 1024;
	std::vector<RGB> buf((size_t)REMSA * PH);
	for (int del = 0; del < PB / REMSA; del++) {
		const int bx = del * REMSA;
		for (int y = 0; y < PH; y++) {
			for (int x = 0; x < REMSA; x++) {
				RGB c;
				const float az = ((bx + x + .5f) / PB - .5f) * 2 * PI;
				if (y < HH / 2) {
					c = him_vid(bx + x, y);
					// diset ligger tätare nära horisonten
					const float el = (HH / 2 - y - .5f) * GR * PI / 180;
					const float d = 1.f - std::exp(-(M.dim * 90.f + M.dis * M.dis_h * 9.f) / (1.f + el * 60.f));
					const RGB f = dimfarg(az);
					c = c * (1 - d) + f * d;
				} else {
					c = dimfarg(az);
				}
				buf[(size_t)y * REMSA + x] = c;
			}
		}
		// blånande berg långt bort
		for (int lager = 0; lager < 3; lager++) {
			const float av = 2600.f / (1 + lager * 1.4f), dm = std::min(.965f, 1.f - std::exp(-av * (M.dim * .55f + .00045f)));
			for (int x = 0; x < REMSA; x++) {
				const float az = ((bx + x + .5f) / PB - .5f) * 2 * PI, a = az * (3.f + lager * 1.7f) + lager * 2.1f;
				// måste gå ihop runt om
				const float v = std::sin(a - std::fmod(a, 0.f) * 0) * 0 + .5f * std::sin(std::round(3.f + lager * 2) * az + lager * 1.7f) + .3f * std::sin(std::round(7.f + lager * 3) * az + 1.1f + lager) + .16f * std::sin(17 * az + 2.f * lager) + .07f * std::sin(41 * az + lager);
				const float tagg = (.5f + .5f * std::sin((bx + x) * 1.7f)) * .05f + hashf((uint32_t)((bx + x) / 2) * 31u + (uint32_t)lager * 977u) * .07f * (1 + lager * .8f);
				const float el = M.berg * (1.15f + .55f * lager * 0 + .95f * v * (1 - lager * .18f) + tagg - lager * .20f);
				const int topp = (int)(HH / 2 - el / GR);
				const RGB f = dimfarg(az), bas = himmelsljus({ 0, .7f, .7f }) * RGB{ .030f, .042f, .030f };
				for (int y = std::max(0, topp); y < PH; y++) {
					const float mj = klamp((y - topp + 1) / 2.5f, 0.f, 1.f), ner = klamp(1.f - (y - topp) / (el / GR + 1), 0.f, 1.f);
					const float d = std::min(.985f, dm + (1 - dm) * (1 - ner) * .55f);
					RGB &c = buf[(size_t)y * REMSA + x];
					c = c * (1 - mj) + (bas * (1 - d) + f * d) * mj;
				}
			}
		}
		// marken bortom ängen
		for (int y = HH / 2 - 12; y < PH; y++) {
			const float el = (HH / 2 - y - .5f) * GR * PI / 180;
			for (int x = 0; x < REMSA; x++) {
				const float az = ((bx + x + .5f) / PB - .5f) * 2 * PI;
				// var träffar blicken marken?
				float av = 0, yy = 0;
				bool traff = false;
				for (float d = 40; d < 190; d += 3.f) {
					yy = OGA + std::tan(el) * d;
					if (markhojd(std::sin(az) * d, -std::cos(az) * d) >= yy) {
						av = d;
						traff = true;
						break;
					}
				}
				if (!traff) {
					continue;
				}
				const V3 n{ 0, 1, 0 };
				const float br = 1.f + .35f * brus1(az * 60.f + av) + .3f * brus1(az * 13.f - av * .2f) + .45f * (hashf((uint32_t)(bx + x) * 3u + (uint32_t)(y / 7) * 8192u) - .4f);
				const float mot = klamp(std::sin(az) * S.x - std::cos(az) * S.z, 0.f, 1.f); // strån i motljus lyser
				const RGB lj = (himmelsljus(n) * 1.35f + sol * (std::max(0.f, S.y) * .9f + .12f + .35f * mot * mot)) * M.mark * std::max(.2f, br), f = dimfarg(az);
				const float d = dimma(av, yy);
				buf[(size_t)y * REMSA + x] = lj * (1 - d) + f * d;
			}
		}
		// träden, de bortersta först
		for (const Trad &t : skog) {
			const Sort &so = M.trad[(size_t)t.sort];
			const Sprite &sp = so.s;
			const float ppr = PB / (2 * PI);
			const float mitt = (t.az / (2 * PI) + .5f) * PB;
			const float v0 = sp.x0 * t.skala / t.r * ppr, v1 = (sp.x0 + sp.b / sp.ppm) * t.skala / t.r * ppr;
			for (int varv = -1; varv <= 1; varv++) {
				const float m = mitt + varv * PB - bx;
				const int xa = std::max(0, (int)std::floor(m + v0)), xb = std::min(REMSA - 1, (int)std::ceil(m + v1));
				if (xa > xb) {
					continue;
				}
				const float mpp = t.r / ppr; // meter per bildpunkt
				const float mi = mpp / t.skala * sp.ppm; // spritens punkter per bildpunkt
				const int niva = std::max(0, std::min((int)sp.m.size() - 1, (int)std::floor(std::log2(std::max(1.f, mi)) + .2f)));
				const float eltopp = std::atan2(t.y + sp.y1 * t.skala - OGA, t.r), elbot = std::atan2(t.y - OGA, t.r);
				const int ya = std::max(0, (int)std::floor(HH / 2 - eltopp * 180 / PI / GR)), yb = std::min(PH - 1, (int)std::ceil(HH / 2 - elbot * 180 / PI / GR));
				const V3 fr{ std::sin(t.az), 0, -std::cos(t.az) }, ho{ std::cos(t.az), 0, std::sin(t.az) };
				const V3 sl_{ dot(S, ho), S.y, -dot(S, fr) }; // solen i trädets egna riktningar
				const float hall = std::atan2(sl_.x, sl_.z);
				const float motljus = std::pow(klamp(-sl_.z, 0.f, 1.f), 2.f) * .9f;
				const RGB f = dimfarg(t.az);
				for (int y = ya; y <= yb; y++) {
					const float el = (HH / 2 - y - .5f) * GR * PI / 180, hy = OGA + std::tan(el) * t.r; // höjd i världen
					const float sy_ = (sp.y1 - (hy - t.y) / t.skala) * sp.ppm;
					const float d = dimma(t.r, hy);
					for (int x = xa; x <= xb; x++) {
						const float sx_ = ((x + .5f - m) * mpp / t.skala - sp.x0) * sp.ppm;
						float g[8];
						float a = sp.hamta(sx_, sy_, niva, hall, g);
						if (a < .01f) {
							continue;
						}
						a = klamp(a * 1.12f, 0.f, 1.f);
						const V3 n = norm(V3{ g[3], g[4], g[5] });
						const V3 nv = ho * n.x + V3{ 0, n.y, 0 } + fr * -n.z;
						const RGB alb = RGB{ g[0], g[1], g[2] } * so.ton * t.ton;
						const float nl = dot(n, sl_), wr = klamp((nl + .45f) / 1.45f, 0.f, 1.f);
						const float djupt = mjuk(0.f, 5.f, hy - t.y) * .45f + .55f; // mörkare nere mellan stammarna
						const RGB lj = himmelsljus(nv) * (g[6] * djupt * 1.05f) + sol * (g[7] * (wr * .85f + motljus * .55f));
						const RGB genomlyst = alb * RGB{ 1.25f, 1.1f, .55f } * sol * (g[7] * motljus * .8f);
						RGB c = alb * lj + genomlyst;
						c = c * (1 - d) + f * d;
						RGB &q = buf[(size_t)y * REMSA + x];
						q = q * (1 - a) + c * a;
					}
				}
			}
		}
		// strandkanten på andra sidan: ljus vass och en tunn slöja av dis
		for (int x = 0; x < REMSA; x++) {
			const float az = ((bx + x + .5f) / PB - .5f) * 2 * PI;
			if (std::cos(az) < -.05f) {
				continue;
			}
			const float rs = 86.f + brus1(az * 5.f) * 7.f - 1.f;
			const float hv = 1.25f + .5f * brus1(az * 90.f) + .45f * hashf((uint32_t)(bx + x) * 13u) + .5f * brus1(az * 17.f);
			const float e0 = std::atan2(VATTEN_Y - .05f - OGA, rs), e1 = std::atan2(VATTEN_Y + hv - OGA, rs);
			const int ya = (int)(HH / 2 - e1 * 180 / PI / GR), yb = std::min(PH - 1, (int)(HH / 2 - e0 * 180 / PI / GR) + 1);
			const float ex = std::sin(az) * rs, ez = -std::cos(az) * rs;
			if (strand_z(ex) - ez < 4.f) {
				continue;
			}
			const RGB f = dimfarg(az);
			for (int y = std::max(0, ya); y <= yb; y++) {
				const float u = (float)(yb - y) / std::max(1, yb - ya), st = hashf((uint32_t)((bx + x) * 7 + (y / 5) * 131071));
				const float a = klamp((1.15f - u) * 2.4f, 0.f, 1.f) * (.75f + .25f * st);
				const RGB alb = RGB{ M.mark.r * 1.7f, M.mark.g * 1.45f, M.mark.b * 1.25f } * (.55f + .6f * u + .35f * st);
				const RGB lj = himmelsljus({ 0, .6f, .8f }) * (.35f + .5f * u) + sol * (.25f + .5f * std::max(0.f, S.y)) * (.3f + .5f * u);
				const float d = dimma(rs, OGA + std::tan((HH / 2 - y) * GR * PI / 180) * rs);
				const RGB c = (alb * lj) * (1 - d) + f * d;
				RGB &q = buf[(size_t)y * REMSA + x];
				q = q * (1 - a) + c * a;
			}
		}
		for (int y = 0; y < PH; y++) {
			for (int x = 0; x < REMSA; x++) {
				const RGB c = buf[(size_t)y * REMSA + x] * M.expo;
				u8 *q = &uf.p[((size_t)y * PB + bx + x) * 3];
				const float br = (hashf((uint32_t)(y * 8191 + bx + x)) - .5f) * .8f; // bryter ränder i mjuka tonövergångar
				q[0] = (u8)klamp(srgb(ton(c.r)) * 255.f + .5f + br, 0.f, 255.f);
				q[1] = (u8)klamp(srgb(ton(c.g)) * 255.f + .5f + br, 0.f, 255.f);
				q[2] = (u8)klamp(srgb(ton(c.b)) * 255.f + .5f + br, 0.f, 255.f);
				const int ry = (int)((float)y / PH * PH * (RH / 180.f) * GR), rx = (bx + x) / (PB / RB);
				if (ry < RH / 2) {
					const float l = std::max(c.r, std::max(c.g, c.b)), sk = l > 60.f ? 60.f / l : 1.f;
					RGB &s = spegel[(size_t)ry * RB + rx];
					s = s + c * (sk / 256.f);
				}
			}
		}
	}
	// --- blank spegelbild av omgivningen, med mjukare kopior för matta ytor ---
	for (int y = RH / 2; y < RH; y++) {
		for (int x = 0; x < RB; x++) {
			const float el = -(y + .5f - RH / 2) / (RH / 2) * PI / 2, az = ((x + .5f) / RB - .5f) * 2 * PI;
			const RGB up = spegel[(size_t)(RH - 1 - y) * RB + x];
			const float fre = .02f + .98f * std::pow(1.f - std::sin(-el), 5.f), vat = mjuk(-.2f, .4f, std::cos(az));
			const RGB gr = E * M.mark * M.expo * .8f;
			spegel[(size_t)y * RB + x] = gr * (1 - vat * .7f) + up * (fre * vat);
		}
	}
	std::ofstream fs(ut + ".spegel", std::ios::binary);
	std::vector<RGB> forra = spegel;
	int fb = RB, fh = RH;
	auto skriv = [&](const std::vector<RGB> &v) {
		std::vector<float> t(v.size() * 4);
		for (size_t i = 0; i < v.size(); i++) {
			t[i * 4] = v[i].r, t[i * 4 + 1] = v[i].g, t[i * 4 + 2] = v[i].b, t[i * 4 + 3] = 1;
		}
		fs.write((const char *)t.data(), (std::streamsize)(t.size() * 4));
	};
	skriv(spegel);
	for (int niva = 1; fb > 1 || fh > 1; niva++) {
		const int nb = std::max(1, fb / 2), nh = std::max(1, fh / 2);
		std::vector<RGB> v((size_t)nb * nh);
		// källan: 64 x 32 räcker för de mjuka
		const float rough = std::min(1.f, niva / 6.f), e = 2.f / std::pow(std::max(.05f, rough), 4.f) - 1.f;
		int kb = fb, kh = fh;
		std::vector<RGB> k = forra;
		if (niva == 1) {
			for (int y = 0; y < nh; y++) {
				for (int x = 0; x < nb; x++) {
					v[(size_t)y * nb + x] = (k[(size_t)y * 2 * kb + x * 2] + k[(size_t)y * 2 * kb + x * 2 + 1] + k[(size_t)(y * 2 + 1) * kb + x * 2] + k[(size_t)(y * 2 + 1) * kb + x * 2 + 1]) * .25f;
				}
			}
		} else {
			static std::vector<RGB> bas;
			static int bb = 0, bh = 0;
			if (niva == 2) {
				bas = forra, bb = fb, bh = fh; // 256 x 128
				while (bb > 96) {
					std::vector<RGB> n((size_t)(bb / 2) * (bh / 2));
					for (int y = 0; y < bh / 2; y++) {
						for (int x = 0; x < bb / 2; x++) {
							n[(size_t)y * (bb / 2) + x] = (bas[(size_t)y * 2 * bb + x * 2] + bas[(size_t)y * 2 * bb + x * 2 + 1] + bas[(size_t)(y * 2 + 1) * bb + x * 2] + bas[(size_t)(y * 2 + 1) * bb + x * 2 + 1]) * .25f;
						}
					}
					bas = n, bb /= 2, bh /= 2;
				}
			}
			const bool grov = nb <= 64;
			const std::vector<RGB> &src = grov ? bas : k;
			const int qb = grov ? bb : kb, qh = grov ? bh : kh;
			for (int y = 0; y < nh; y++) {
				const float el = (.5f - (y + .5f) / nh) * PI;
				for (int x = 0; x < nb; x++) {
					const float az = ((x + .5f) / nb - .5f) * 2 * PI;
					const V3 d{ std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el) };
					RGB c;
					float w = 0;
					const int ry = grov ? qh : 5;
					const int my = (int)((float)(y + .5f) / nh * qh);
					for (int j = std::max(0, my - ry); j < std::min(qh, my + ry + 1); j++) {
						const float e2 = (.5f - (j + .5f) / qh) * PI, ce = std::cos(e2);
						const int rx = grov ? qb / 2 : std::min(qb / 2, (int)(5 / std::max(.1f, std::cos(el))));
						const int mx = (int)((float)(x + .5f) / nb * qb);
						for (int i = -rx; i < rx; i++) {
							const int ii = (mx + i + 2 * qb) % qb;
							const float a2 = ((ii + .5f) / qb - .5f) * 2 * PI;
							const float co = std::sin(a2) * ce * d.x + std::sin(e2) * d.y - std::cos(a2) * ce * d.z;
							if (co > 0) {
								const float g = std::exp((co - 1) * e * .5f) * ce;
								c = c + src[(size_t)j * qb + ii] * g;
								w += g;
							}
						}
					}
					v[(size_t)y * nb + x] = w > 0 ? c * (1 / w) : RGB{};
				}
			}
		}
		skriv(v);
		forra = v;
		fb = nb, fh = nh;
	}
	// --- växterna nära: färdigt ljussatta bilder ---
	{
		std::ofstream fa(ut + ".atlas", std::ios::binary);
		for (Sort &s : M.atlas) {
			s.s.nivaer(std::max(solel, .08f));
			const float az = s.az * PI / 180;
			const V3 fr{ std::sin(az), 0, -std::cos(az) }, ho{ std::cos(az), 0, std::sin(az) };
			const V3 sl_{ dot(S, ho), S.y, -dot(S, fr) };
			const float hall = std::atan2(sl_.x, sl_.z), motljus = std::pow(klamp(-sl_.z, 0.f, 1.f), 1.5f);
			std::vector<u8> v((size_t)s.s.b * s.s.h * 4);
			for (int y = 0; y < s.s.h; y++) {
				for (int x = 0; x < s.s.b; x++) {
					float g[8];
					const float a = s.s.hamta(x + .5f, y + .5f, 0, hall, g);
					u8 *q = &v[((size_t)y * s.s.b + x) * 4];
					if (a < .004f) {
						continue;
					}
					const V3 n = norm(V3{ g[3], g[4], g[5] });
					const RGB alb = RGB{ g[0], g[1], g[2] } * s.ton;
					const float wr = klamp((dot(n, sl_) + .5f) / 1.5f, 0.f, 1.f);
					const RGB lj = himmelsljus(ho * n.x + V3{ 0, n.y, 0 } + fr * -n.z) * (g[6] * 1.05f + .05f) + sol * (g[7] * (wr * .8f + motljus * .45f));
					const RGB c = (alb * lj + alb * RGB{ 1.3f, 1.15f, .5f } * sol * (g[7] * motljus * .8f)) * M.expo;
					q[0] = (u8)(srgb(ton(c.r)) * 255.f + .5f);
					q[1] = (u8)(srgb(ton(c.g)) * 255.f + .5f);
					q[2] = (u8)(srgb(ton(c.b)) * 255.f + .5f);
					q[3] = (u8)(a * 255.f + .5f);
				}
			}
			int32_t m[2] = { s.s.b, s.s.h };
			float p[3] = { s.s.ppm, s.s.x0, s.s.y1 };
			fa.write((const char *)m, 8);
			fa.write((const char *)p, 12);
			fa.write((const char *)v.data(), (std::streamsize)v.size());
		}
	}
	std::ofstream fj(ut + ".json");
	auto far = [&](const RGB &c) {
		std::ostringstream s;
		s << "[" << c.r * M.expo << "," << c.g * M.expo << "," << c.b * M.expo << "]";
		return s.str();
	};
	fj << "{\"sol\":[" << S.x << "," << S.y << "," << S.z << "],\"solfarg\":" << far(sol) << ",\"himmel\":[";
	for (int k = 0; k < 6; k++) {
		fj << (k ? "," : "") << far({ (float)amb[k][0], (float)amb[k][1], (float)amb[k][2] });
	}
	fj << "],\"dimma\":" << M.dim << ",\"dis\":" << M.dis << ",\"dis_h\":" << M.dis_h << ",\"ring\":[";
	for (size_t i = 0; i < ring.size(); i += 4) {
		fj << (i ? "," : "") << far(ring[i]);
	}
	fj << "],\"trad\":" << skog.size() << "}";
	std::printf("  sol %.1f grader upp, styrka %.2f %.2f %.2f, himmel %.2f %.2f %.2f, %zu träd\n", solel * 180 / PI, sol.r * M.expo, sol.g * M.expo, sol.b * M.expo, amb[2][0] * M.expo,
			amb[2][1] * M.expo, amb[2][2] * M.expo, skog.size());
	return 0;
}

int main(int n, char **a) {
	for (int i = 0; i < 256; i++) {
		const float x = i / 255.f;
		slin[i] = x <= .04045f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f);
	}
	if (n == 4 && !std::strcmp(a[1], "bild")) {
		return bild(a[2], a[3]);
	}
	if (n == 5 && !std::strcmp(a[1], "miljo")) {
		return miljo(a[2], a[3], a[4]);
	}
	std::printf("se filens början\n");
	return 1;
}
