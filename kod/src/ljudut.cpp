#include "ljudut.h"

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <time.h>
#endif

namespace jakt {

#if defined(__ANDROID__) || defined(PROV_AAUDIO) // prov/prov_utgang.cpp har en låtsad ljudkrets

struct LjudUtKrok {
	static aaudio_data_callback_result_t data(AAudioStream *s, void *u, void *ut, int32_t ramar) {
		LjudUt &o = *(LjudUt *)u;
		static thread_local bool klar = false;
		if (!klar) {
			tysta_denormaler();
			klar = true;
		}
		// Mät verklig fördröjning: när hörs den ram vi skriver just nu?
		int64_t nu = nu_ns();
		if (nu > o.nasta_matning) {
			int64_t ram = 0, ns = 0;
			if (AAudioStream_getTimestamp(s, CLOCK_MONOTONIC, &ram, &ns) == AAUDIO_OK && ns > 0) {
				int64_t skriver = AAudioStream_getFramesWritten(s);
				int64_t hors = ns + (int64_t)((skriver - ram) * (1e9 / HZ));
				float ms = (float)((hors - nu) * 1e-6);
				if (ms > -5 && ms < 400) {
					const float g = o.matt_ms.load(std::memory_order_relaxed);
					ms = g < 0 ? ms : g + (ms - g) * .15f;
					o.matt_ms.store(ms, std::memory_order_relaxed);
					Klocka k;
					k.ram = o.ljud.ram_nu();
					k.ns = nu + (int64_t)(ms * 1e6f);
					k.matt = 1;
					// Den första riktiga mätningen gäller direkt. Sedan jämnas små variationer ut, så att allt delar samma lugna klocka.
					int64_t vantad = o.ljud.ns_vid(k.ram);
					int64_t diff = k.ns - vantad;
					if (g >= 0 && std::llabs(diff) < 12 * MS) {
						k.ns = vantad + diff / 12;
					}
					o.ljud.klocka(k);
				}
				o.nasta_matning = nu + 60 * MS;
			} else { // inga tidsstämplar än: räkna med bufferten
				Klocka k;
				k.ram = o.ljud.ram_nu();
				k.ns = nu + (int64_t)(AAudioStream_getBufferSizeInFrames(s) * (1e9 / HZ)) + 6 * MS;
				if (o.matt_ms.load(std::memory_order_relaxed) < 0) {
					o.ljud.klocka(k);
				}
				o.nasta_matning = nu + 20 * MS;
			}
			// Hackar det? Då växer bufferten ett steg. Efter en lugn stund provas en kortare igen, så att ett hack under
			// laddningen inte gör ljudet långsammare resten av kvällen. Höll den kortare inte provas den aldrig mer.
			const int avb = AAudioStream_getXRunCount(s);
			const int forut = o.bursts;
			if (avb > o.forra_avbrott) {
				o.forra_avbrott = avb;
				o.bursts = std::min(6, o.bursts + 1);
				if (o.krympt && nu - o.krympt < 5000 * MS) {
					o.golv = o.bursts;
				}
				o.krympt = 0;
				o.lugnt_sedan = nu;
			} else if (o.bursts > o.golv && nu - o.lugnt_sedan > 15000 * MS) {
				o.bursts--;
				o.krympt = o.lugnt_sedan = nu;
			}
			if (o.bursts != forut) {
				AAudioStream_setBufferSizeInFrames(s, o.bursts * AAudioStream_getFramesPerBurst(s));
			}
		}
		o.ljud.rendera((float *)ut, ramar);
		return AAUDIO_CALLBACK_RESULT_CONTINUE;
	}
	static void fel(AAudioStream *, void *u, aaudio_result_t kod) {
		LjudUt &o = *(LjudUt *)u;
		o.senaste_fel = kod;
		o.trasig.store(true);
	}
};

bool LjudUt::oppna(bool exklusiv) {
	AAudioStreamBuilder *b = nullptr;
	if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) {
		return false;
	}
	AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
	AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
	AAudioStreamBuilder_setSharingMode(b, exklusiv ? AAUDIO_SHARING_MODE_EXCLUSIVE : AAUDIO_SHARING_MODE_SHARED);
	AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
	AAudioStreamBuilder_setChannelCount(b, 2);
	AAudioStreamBuilder_setSampleRate(b, HZ);
	AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
	AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC);
	AAudioStreamBuilder_setDataCallback(b, LjudUtKrok::data, this);
	AAudioStreamBuilder_setErrorCallback(b, LjudUtKrok::fel, this);
	AAudioStream *s = nullptr;
	aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s);
	AAudioStreamBuilder_delete(b);
	if (r != AAUDIO_OK) {
		senaste_fel = r;
		return false;
	}
	if (AAudioStream_getSampleRate(s) != HZ || AAudioStream_getChannelCount(s) != 2 ||
			AAudioStream_getFormat(s) != AAUDIO_FORMAT_PCM_FLOAT) {
		AAudioStream_close(s);
		senaste_fel = -1;
		return false;
	}
	bursts = golv = snabbast ? 1 : 2;
	forra_avbrott = 0;
	krympt = 0;
	lugnt_sedan = nu_ns();
	matt_ms.store(-1);
	nasta_matning = 0;
	AAudioStream_setBufferSizeInFrames(s, bursts * AAudioStream_getFramesPerBurst(s));
	r = AAudioStream_requestStart(s);
	if (r != AAUDIO_OK) {
		AAudioStream_close(s);
		senaste_fel = r;
		return false;
	}
	strom = s;
	logga("Ljud: %s, burst %d, buffert %d", AAudioStream_getSharingMode(s) == AAUDIO_SHARING_MODE_EXCLUSIVE ? "exklusiv" : "delad",
			AAudioStream_getFramesPerBurst(s), AAudioStream_getBufferSizeInFrames(s));
	return true;
}

bool LjudUt::starta(bool s) {
	stoppa();
	snabbast = s;
	trasig.store(false);
	return oppna(true) || oppna(false);
}

void LjudUt::stoppa() {
	if (strom) {
		AAudioStream *s = (AAudioStream *)strom;
		strom = nullptr;
		AAudioStream_requestStop(s);
		AAudioStream_close(s);
	}
}

void LjudUt::vaka() {
	if (trasig.load()) { // hörlurar i eller ur, eller systemet tog ljudet
		omstarter++;
		starta(snabbast);
	}
}

LjudStatus LjudUt::status() const {
	LjudStatus r;
	r.fel = senaste_fel;
	r.omstarter = omstarter;
	r.last = ljud.last.load();
	r.last_max = ljud.last_max.load();
	if (AAudioStream *s = (AAudioStream *)strom) {
		r.igang = true;
		r.exklusiv = AAudioStream_getSharingMode(s) == AAUDIO_SHARING_MODE_EXCLUSIVE;
		r.hz = AAudioStream_getSampleRate(s);
		r.burst = AAudioStream_getFramesPerBurst(s);
		r.buffert = AAudioStream_getBufferSizeInFrames(s);
		r.avbrott = AAudioStream_getXRunCount(s);
		r.fordrojning_ms = matt_ms.load();
	}
	return r;
}

#else // på datorn spelas ljudet genom Godot, se Jaktkarna::hamta_ljud

bool LjudUt::oppna(bool) { return false; }
bool LjudUt::starta(bool) { return false; }
void LjudUt::stoppa() {}
void LjudUt::vaka() {}
LjudStatus LjudUt::status() const {
	LjudStatus r;
	r.last = ljud.last.load();
	r.last_max = ljud.last_max.load();
	return r;
}

#endif

} // namespace jakt
