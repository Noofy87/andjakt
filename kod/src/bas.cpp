#include "bas.h"
#include <cstdarg>
#include <cstdio>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#endif
#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace jakt {

#ifdef _WIN32
static std::atomic<int64_t> provtid{ 0 };
void satt_provtid(int64_t ns) { provtid = ns; }
int64_t nu_ns() {
	if (int64_t p = provtid.load(std::memory_order_relaxed)) {
		return p;
	}
	static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }();
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return (int64_t)((double)t.QuadPart * 1e9 / (double)f.QuadPart);
}
void sov_till(int64_t ns) {
	int64_t kvar = ns - nu_ns();
	if (kvar > 0) {
		Sleep((DWORD)(kvar / MS));
	}
}
void hoj_tradprioritet(int niva) {
	SetThreadPriority(GetCurrentThread(), niva ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_BELOW_NORMAL);
}
#else
void satt_provtid(int64_t) {}
int64_t nu_ns() {
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000000000ll + t.tv_nsec;
}
void sov_till(int64_t ns) {
	timespec t{ (time_t)(ns / 1000000000ll), (long)(ns % 1000000000ll) };
	clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
}
void hoj_tradprioritet(int niva) {
	setpriority(PRIO_PROCESS, (id_t)gettid(), niva == 2 ? -16 : (niva == 1 ? -10 : 5));
}
#endif

void logga(const char *fmt, ...) {
	char b[512];
	va_list a;
	va_start(a, fmt);
	vsnprintf(b, sizeof b, fmt, a);
	va_end(a);
#ifdef __ANDROID__
	__android_log_write(ANDROID_LOG_INFO, "Andjakt", b);
#else
	fprintf(stderr, "[jaktkarna] %s\n", b);
#endif
}

} // namespace jakt
