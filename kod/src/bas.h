// Andjakt – gemensam grund: vektorer, kvaternioner, tid och låsfria köer.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace jakt {

constexpr float PI = 3.14159265358979f;
constexpr int HZ = 48000;
constexpr int64_t MS = 1000000; // nanosekunder per millisekund

inline float klamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float bland(float a, float b, float t) { return a + (b - a) * t; }
inline float mjuk(float a, float b, float v) {
	float t = klamp((v - a) / (b - a), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}
inline float db(float d) { return std::pow(10.f, d * 0.05f); }

struct V3 {
	float x = 0, y = 0, z = 0;
	V3 operator+(V3 o) const { return { x + o.x, y + o.y, z + o.z }; }
	V3 operator-(V3 o) const { return { x - o.x, y - o.y, z - o.z }; }
	V3 operator*(float k) const { return { x * k, y * k, z * k }; }
	V3 operator-() const { return { -x, -y, -z }; }
	V3 &operator+=(V3 o) { return *this = *this + o; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 kryss(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float langd(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a, V3 annars = { 0, 1, 0 }) {
	float l = langd(a);
	return l > 1e-7f ? a * (1.f / l) : annars;
}
inline V3 bland(V3 a, V3 b, float t) { return a + (b - a) * t; }

struct Kv { // kvaternion
	float x = 0, y = 0, z = 0, w = 1;
};
inline Kv konj(Kv q) { return { -q.x, -q.y, -q.z, q.w }; }
inline Kv mul(Kv a, Kv b) {
	return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
inline V3 rot(Kv q, V3 v) {
	V3 u{ q.x, q.y, q.z }, t = kryss(u, v) * 2.f;
	return v + t * q.w + kryss(u, t);
}
inline Kv axelvinkel(V3 axel, float vinkel) {
	float s = std::sin(vinkel * .5f);
	return { axel.x * s, axel.y * s, axel.z * s, std::cos(vinkel * .5f) };
}
inline Kv kvnorm(Kv q) {
	float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
	if (l < 1e-7f) {
		return {};
	}
	l = 1.f / l;
	return { q.x * l, q.y * l, q.z * l, q.w * l };
}
// Kortaste vridningen från riktning a till riktning b (båda enhetslängd).
inline Kv fran_till(V3 a, V3 b) {
	float d = dot(a, b);
	if (d < -.9999f) {
		V3 n = std::fabs(a.x) < .9f ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 };
		return axelvinkel(norm(kryss(a, n)), PI);
	}
	V3 c = kryss(a, b);
	return kvnorm({ c.x, c.y, c.z, 1.f + d });
}

struct Pose {
	V3 p;
	Kv q;
	V3 ut(V3 lokal) const { return p + rot(q, lokal); }
	V3 in(V3 v) const { return rot(konj(q), v - p); }
	V3 ut_rikt(V3 lokal) const { return rot(q, lokal); }
	V3 in_rikt(V3 v) const { return rot(konj(q), v); }
};

int64_t nu_ns(); // monoton klocka, samma som ljudets tidsstämplar
void satt_provtid(int64_t ns); // prov på datorn: kör klockan för hand (0 = den riktiga igen)
void sov_till(int64_t ns);
void hoj_tradprioritet(int niva); // 0 = hjälptråd, 1 = slagtråd, 2 = ljudtråd
void logga(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

// Kö med en skrivare och en läsare. Aldrig lås, aldrig minnesallokering.
template <class T, uint32_t N>
class Ko {
	static_assert((N & (N - 1)) == 0, "N måste vara en tvåpotens");
	static_assert(std::is_trivially_copyable<T>::value, "bara enkla typer");
	std::array<T, N> d{};
	alignas(64) std::atomic<uint32_t> skriv{ 0 };
	alignas(64) std::atomic<uint32_t> las{ 0 };

public:
	bool lagg(const T &v) {
		uint32_t s = skriv.load(std::memory_order_relaxed);
		if (s - las.load(std::memory_order_acquire) >= N) {
			return false;
		}
		d[s & (N - 1)] = v;
		skriv.store(s + 1, std::memory_order_release);
		return true;
	}
	bool ta(T &v) {
		uint32_t l = las.load(std::memory_order_relaxed);
		if (l == skriv.load(std::memory_order_acquire)) {
			return false;
		}
		v = d[l & (N - 1)];
		las.store(l + 1, std::memory_order_release);
		return true;
	}
	uint32_t antal() const { return skriv.load(std::memory_order_acquire) - las.load(std::memory_order_acquire); }
};

// Värde som en tråd skriver och andra läser utan lås (seqlock).
template <class T>
class Delad {
	static_assert(std::is_trivially_copyable<T>::value, "bara enkla typer");
	std::atomic<uint32_t> varv{ 0 };
	T v{};

public:
	void satt(const T &n) {
		uint32_t s = varv.load(std::memory_order_relaxed);
		varv.store(s + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy((void *)&v, &n, sizeof(T));
		varv.store(s + 2, std::memory_order_release);
	}
	T hamta() const {
		T ut;
		for (int i = 0; i < 1000; i++) {
			uint32_t a = varv.load(std::memory_order_acquire);
			std::memcpy((void *)&ut, (const void *)&v, sizeof(T));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (!(a & 1) && a == varv.load(std::memory_order_relaxed)) {
				break;
			}
		}
		return ut;
	}
};

struct Slump { // snabb slump för ljud (xorshift)
	uint32_t s = 0x9E3779B9u;
	uint32_t u() {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	float f() { return (u() >> 8) * (1.f / 16777216.f); } // 0..1
	float pm() { return f() * 2.f - 1.f; } // -1..1
};

} // namespace jakt
