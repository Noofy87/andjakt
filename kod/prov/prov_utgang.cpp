// Prov: ljudutgången mot en låtsad ljudkrets. AAudio finns bara på Android. Här byts den mot en krets där vi på förhand vet
// när varje ram hörs, så att appens egen mätning från avtryckare till ljud kan jämföras med facit. Tiden är påhittad.
#include "../src/karna.h"
#include "prov.h"
#include <functional>
#include <time.h>

using namespace jakt;

// ---------------------------------------------------------------- kretsen, med samma namn som i Android

typedef int32_t aaudio_result_t, aaudio_data_callback_result_t;
enum { AAUDIO_OK = 0, AAUDIO_ERROR_DISCONNECTED = -899, AAUDIO_ERROR_INVALID_STATE = -895, AAUDIO_ERROR_UNAVAILABLE = -889 };
enum { AAUDIO_DIRECTION_OUTPUT = 0, AAUDIO_FORMAT_PCM_FLOAT = 2, AAUDIO_SHARING_MODE_EXCLUSIVE = 0, AAUDIO_SHARING_MODE_SHARED = 1 };
enum { AAUDIO_PERFORMANCE_MODE_LOW_LATENCY = 12, AAUDIO_USAGE_GAME = 14, AAUDIO_CONTENT_TYPE_MUSIC = 2, AAUDIO_CALLBACK_RESULT_CONTINUE = 0 };
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif

struct AAudioStream;
typedef aaudio_data_callback_result_t (*DataFn)(AAudioStream *, void *, void *, int32_t);
typedef void (*FelFn)(AAudioStream *, void *, aaudio_result_t);
struct AAudioStreamBuilder {
	int riktning = 0, lage = 0, delning = AAUDIO_SHARING_MODE_SHARED, format = 0, kanaler = 0, hz = 0, bruk = 0, sort = 0;
	DataFn data = nullptr;
	FelFn fel = nullptr;
	void *mitt = nullptr;
};
struct AAudioStream : AAudioStreamBuilder {
	bool igang = false;
	int64_t noll = 0; // när ram 0 lämnade bufferten
	int64_t skrivna = 0;
	int buffert = 0, avbrott = 0;
};

static struct Krets {
	bool nekar_exklusiv = false, nekar_allt = false;
	int hz = HZ, burst = 96;
	double drift = 0; // så mycket fel går kretsens klocka
	int64_t kedja = 11 * MS; // från bufferten till örat
	int64_t darr = 0; // så mycket darrar tidsstämplarna
	int64_t stilla_till = 0; // ljudtråden får inte räkna förrän då: datorn hackar
	int64_t trog = 0; // så sent vaknar ljudtråden ibland, alltid
	AAudioStream *s = nullptr;
	int oppna = 0; // antal öppna strömmar
	int olovligt = 0; // stopp eller stängning inifrån ett återanrop
	bool i_aterrop = false;
	Slump sl;
	std::function<void(const float *, int, int64_t)> hors; // ramarna och när den första hörs
	double takt() const { return HZ * (1 + drift); }
	int64_t hors_vid(const AAudioStream *q, int64_t ram) const { return q->noll + (int64_t)(ram / takt() * 1e9) + kedja; }
} kr;
static int64_t s_nu = 5000 * MS;

static aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **b) { return *b = new AAudioStreamBuilder, AAUDIO_OK; }
static void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *b, int v) { b->riktning = v; }
static void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder *b, int v) { b->lage = v; }
static void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder *b, int v) { b->delning = v; }
static void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *b, int v) { b->format = v; }
static void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *b, int v) { b->kanaler = v; }
static void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *b, int v) { b->hz = v; }
static void AAudioStreamBuilder_setUsage(AAudioStreamBuilder *b, int v) { b->bruk = v; }
static void AAudioStreamBuilder_setContentType(AAudioStreamBuilder *b, int v) { b->sort = v; }
static void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *b, DataFn f, void *u) { b->data = f, b->mitt = u; }
static void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *b, FelFn f, void *u) { b->fel = f, b->mitt = u; }
static void AAudioStreamBuilder_delete(AAudioStreamBuilder *b) { delete b; }
static aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *b, AAudioStream **s) {
	if (kr.nekar_allt || (kr.nekar_exklusiv && b->delning == AAUDIO_SHARING_MODE_EXCLUSIVE)) {
		return AAUDIO_ERROR_UNAVAILABLE;
	}
	*s = new AAudioStream;
	(AAudioStreamBuilder &)**s = *b;
	(*s)->hz = kr.hz;
	(*s)->buffert = kr.burst * 8;
	kr.oppna++;
	return AAUDIO_OK;
}
static aaudio_result_t AAudioStream_requestStart(AAudioStream *s) {
	s->igang = true;
	s->noll = s_nu + 3 * MS;
	kr.s = s;
	return AAUDIO_OK;
}
static aaudio_result_t AAudioStream_requestStop(AAudioStream *s) {
	kr.olovligt += kr.i_aterrop;
	s->igang = false;
	return AAUDIO_OK;
}
static aaudio_result_t AAudioStream_close(AAudioStream *s) {
	kr.olovligt += kr.i_aterrop;
	kr.oppna--;
	kr.s = kr.s == s ? nullptr : kr.s;
	delete s;
	return AAUDIO_OK;
}
static int AAudioStream_getSampleRate(AAudioStream *s) { return s->hz; }
static int AAudioStream_getChannelCount(AAudioStream *s) { return s->kanaler; }
static int AAudioStream_getFormat(AAudioStream *s) { return s->format; }
static int AAudioStream_getSharingMode(AAudioStream *s) { return s->delning; }
static int AAudioStream_getFramesPerBurst(AAudioStream *) { return kr.burst; }
static int AAudioStream_getBufferSizeInFrames(AAudioStream *s) { return s->buffert; }
static int AAudioStream_setBufferSizeInFrames(AAudioStream *s, int n) { return s->buffert = std::clamp(n, kr.burst, kr.burst * 8); }
static int AAudioStream_getXRunCount(AAudioStream *s) { return s->avbrott; }
static int64_t AAudioStream_getFramesWritten(AAudioStream *s) { return s->skrivna; }
static aaudio_result_t AAudioStream_getTimestamp(AAudioStream *s, int, int64_t *ram, int64_t *ns) {
	const int64_t hort = (int64_t)((s_nu - s->noll - kr.kedja) * 1e-9 * kr.takt());
	if (!s->igang || hort < kr.burst * 30) { // tidsstämplarna kommer först en stund efter starten
		return AAUDIO_ERROR_INVALID_STATE;
	}
	*ram = hort / kr.burst * kr.burst;
	*ns = kr.hors_vid(s, *ram) + (int64_t)(kr.darr * kr.sl.pm());
	return AAUDIO_OK;
}

#define PROV_AAUDIO
#include "../src/ljudut.cpp"

// ---------------------------------------------------------------- tiden går

static void ga_till(int64_t t) {
	std::vector<float> b;
	while (s_nu < t) {
		s_nu += MS / 10;
		satt_provtid(s_nu);
		AAudioStream *s = kr.s;
		if (kr.trog && s_nu % (71300 * MS / 1000) < MS / 10) { // olika långt in i varje hämtning
			kr.stilla_till = std::max(kr.stilla_till, s_nu + kr.trog);
		}
		if (!s || !s->igang || s_nu < kr.stilla_till) {
			continue;
		}
		for (;;) {
			const int64_t hamtat = std::max<int64_t>(0, (int64_t)((s_nu - s->noll) * 1e-9 * kr.takt())) / kr.burst * kr.burst;
			if (hamtat > s->skrivna) { // bufferten tog slut: ett hack, och allt efter det hörs så mycket senare
				s->avbrott++;
				s->noll += (int64_t)((hamtat - s->skrivna) / kr.takt() * 1e9);
				continue;
			}
			if (s->skrivna - hamtat + kr.burst > s->buffert) {
				break;
			}
			b.assign((size_t)kr.burst * 2, 0.f);
			kr.i_aterrop = true;
			s->data(s, s->mitt, b.data(), kr.burst);
			kr.i_aterrop = false;
			if (kr.hors) {
				kr.hors(b.data(), kr.burst, kr.hors_vid(s, s->skrivna));
			}
			s->skrivna += kr.burst;
		}
	}
}

struct Spel { // en kärna med ett enda ljud: en smäll som börjar på första ramen
	std::unique_ptr<Karna> k = std::make_unique<Karna>();
	HandIn in[2];
	double summa = 0;
	int skott = 0;
	Slump sl;
	Spel() {
		auto c = std::make_unique<Klipp>();
		c->v.assign(2400, 0.f);
		for (int i = 0; i < 2400; i++) {
			c->v[(size_t)i] = .8f * std::exp(-i / 500.f) * (i & 1 ? -1.f : 1.f);
		}
		c->ramar = 2400;
		k->ljud.satt_klipp(0, std::move(c));
		k->skottljud_antal[V_PISTOL] = 1;
		in[1].p = { .2f, 1.3f, -.4f };
		in[1].ok = true;
		k->vapen.fyll(3);
		k->vapen.steg(in, s_nu, .002f);
	}
	// Skjuter ett skott och ger skillnaden mellan appens siffra och facit, i millisekunder.
	float skjut(float &facit) {
		ga_till(s_nu + (int64_t)((300 + 600 * sl.f()) * MS));
		k->vapen.fyll(3);
		k->vapen.steg(in, s_nu, .002f);
		const int64_t t = s_nu - (int64_t)(4 * MS * sl.f()); // avtryckaren gick av strax innan vi såg det
		int64_t hordes = 0;
		kr.hors = [&](const float *v, int n, int64_t ns) {
			for (int i = 0; i < n && !hordes; i++) {
				hordes = std::fabs(v[i * 2]) > .02f ? ns + (int64_t)(i * 1e9 / kr.takt()) : 0;
			}
		};
		k->avfyra(in, t, s_nu, false);
		ga_till(s_nu + 120 * MS);
		kr.hors = nullptr;
		facit = (hordes - t) * 1e-6f;
		Matning m;
		int n = 0;
		if (!hordes || !k->matning(m, n) || n != ++skott) {
			return 1e3f;
		}
		const double hittills = (double)m.ljud_ms * n;
		const float mitt = (float)(hittills - summa);
		summa = hittills;
		return mitt - facit;
	}
};

static void vagen() {
	std::printf("Vägen ut\n");
	auto prova = [](const char *vad, bool vantat, bool exklusiv) {
		Spel s;
		const bool ok = s.k->ut.starta(true);
		const LjudStatus l = s.k->ut.status();
		const AAudioStream *q = kr.s;
		krav(ok == vantat && l.igang == vantat && l.exklusiv == exklusiv && kr.oppna == (vantat ? 1 : 0), vad, "%.0f ström öppen, buffert %.0f ramar", kr.oppna, l.buffert);
		if (vantat) {
			krav(q->lage == AAUDIO_PERFORMANCE_MODE_LOW_LATENCY && q->bruk == AAUDIO_USAGE_GAME && q->riktning == AAUDIO_DIRECTION_OUTPUT && q->kanaler == 2 && l.buffert == kr.burst,
					"begär kortast möjliga väg", "buffert %.0f av %.0f ramar", l.buffert, kr.burst * 8);
		}
		s.k->ut.stoppa();
		krav(kr.oppna == 0 && !s.k->ut.status().igang, "stänger efter sig");
	};
	prova("egen väg förbi systemets mixer", true, true);
	kr.nekar_exklusiv = true;
	prova("upptagen: den delade vägen i stället", true, false);
	kr.nekar_allt = true;
	prova("ingen väg alls: säger nej, så att Godot får spela", false, false);
	kr = Krets();
	kr.hz = 44100;
	prova("fel takt: tackar nej", false, false);
	kr = Krets();
}

static void matningen() {
	std::printf("Appens siffra mot facit, från avtryckare till ljud\n");
	const struct {
		const char *vad;
		int burst;
		int64_t kedja, darr;
		double drift;
	} FALL[] = {
		{ "96 ramar åt gången, 11 ms kedja", 96, 11 * MS, 0, 0 },
		{ "192 ramar, 24 ms, stämplarna darrar", 192, 24 * MS, MS / 2, 0 },
		{ "240 ramar, 38 ms, klockan går 100 ppm fel", 240, 38 * MS, MS / 2, 1e-4 },
	};
	for (const auto &f : FALL) {
		kr = Krets();
		kr.burst = f.burst, kr.kedja = f.kedja, kr.darr = f.darr, kr.drift = f.drift;
		Spel s;
		s.k->ut.starta(true);
		float varst = 0, facit = 0, medel = 0;
		for (int i = 0; i < 40; i++) {
			varst = std::max(varst, std::fabs(s.skjut(facit)));
			medel += facit / 40;
		}
		krav(varst < 1.f, f.vad, "facit %.1f ms, appen som mest %.2f ms fel", medel, varst);
		s.k->ut.stoppa();
	}
}

static void storningar() {
	std::printf("När något stör\n");
	kr = Krets();
	kr.kedja = 14 * MS;
	Spel s;
	s.k->ut.starta(true);
	float facit = 0, varst = 0;
	ga_till(s_nu + 1000 * MS);
	int storst = 0;
	for (int i = 0; i < 12; i++) { // datorn hackar gång på gång: bufferten växer tills den räcker
		kr.stilla_till = s_nu + 9 * MS;
		ga_till(s_nu + 400 * MS);
		storst = std::max(storst, s.k->ut.status().buffert);
	}
	const LjudStatus efter = s.k->ut.status();
	krav(efter.avbrott > 0 && storst > kr.burst && storst <= kr.burst * 6, "hack: bufferten växer bara så mycket som behövs", "%.0f hack, sedan %.0f ramar", efter.avbrott, efter.buffert);
	const int hack = efter.avbrott;
	kr.stilla_till = s_nu + 9 * MS;
	ga_till(s_nu + 400 * MS);
	krav(s.k->ut.status().avbrott == hack, "nästa lika långa hack hörs inte");
	ga_till(s_nu + 1500 * MS);
	for (int i = 0; i < 10; i++) {
		varst = std::max(varst, std::fabs(s.skjut(facit)));
	}
	krav(varst < 1.f, "mätningen stämmer också efteråt", "facit %.1f ms, som mest %.2f ms fel", facit, varst);
	const float langst = facit;
	ga_till(s_nu + 120000 * MS);
	varst = std::fabs(s.skjut(facit));
	krav(s.k->ut.status().buffert == kr.burst && s.k->ut.status().avbrott == hack && varst < 1.f, "när det lugnat sig blir ljudet snabbt igen", "från %.1f till %.1f ms", langst, facit);

	// Hörlurarna dras ur: kretsen säger ifrån, och spelets tråd öppnar en ny väg.
	AAudioStream *q = kr.s;
	q->igang = false;
	kr.i_aterrop = true;
	q->fel(q, q->mitt, AAUDIO_ERROR_DISCONNECTED);
	kr.i_aterrop = false;
	kr.kedja = 29 * MS; // den nya vägen är längre
	ga_till(s_nu + 200 * MS);
	s.k->ut.vaka();
	const LjudStatus ny = s.k->ut.status();
	krav(ny.igang && ny.omstarter == 1 && kr.oppna == 1, "hörlurar i eller ur: ljudet kommer tillbaka", "%.0f omstart, %.0f ström öppen", ny.omstarter, kr.oppna);
	varst = 0;
	for (int i = 0; i < 10; i++) {
		varst = std::max(varst, std::fabs(s.skjut(facit)));
	}
	krav(varst < 1.f, "mätningen följer med till den nya vägen", "facit %.1f ms, som mest %.2f ms fel", facit, varst);
	s.k->ut.vaka();
	krav(s.k->ut.status().omstarter == 1, "vakar utan att starta om i onödan");
	s.k->ut.stoppa();
	krav(kr.olovligt == 0 && kr.oppna == 0, "stoppar och stänger aldrig inifrån ljudtråden");

	// En krets som inte klarar den kortaste bufferten: några få hack, sedan ska den hitta sin längd och stanna där.
	kr = Krets();
	kr.trog = 3 * MS;
	Spel t;
	t.k->ut.starta(true);
	ga_till(s_nu + 60000 * MS);
	const LjudStatus a = t.k->ut.status();
	ga_till(s_nu + 600000 * MS);
	const LjudStatus b = t.k->ut.status();
	krav(b.avbrott == a.avbrott && b.avbrott > 0 && b.avbrott <= 4 && b.buffert > kr.burst && b.buffert <= kr.burst * 3, "en trög krets: hittar kortaste längd som håller", "%.0f hack på elva minuter, sedan %.0f ramar", b.avbrott, b.buffert);
	t.k->ut.stoppa();
}

int main() {
	satt_provtid(s_nu);
	vagen();
	matningen();
	storningar();
	std::printf("\n%s\n", s_fel ? "FEL FINNS" : "allt ok");
	return s_fel ? 1 : 0;
}
