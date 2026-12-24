// Ett låtsasheadset: en liten OpenXR-körmiljö för Windows som bara finns för proven. Den följer inte med i appen.
//
// Den riktiga appen startas som vanligt på datorn, men i stället för Metas körmiljö svarar den här. Provet (spel/prov/headset.gd)
// ser var änderna och tavlorna är och skickar order hit: håll handen så här, vrid den så här fort, tryck av. Headsetet räknar ut
// var händerna är vid varje tidpunkt appen frågar om, och för facit: exakt när avtryckaren passerade brytpunkten och åt vilket
// håll vapnet pekade just då. Efteråt jämförs facit med skotten som appen räknade.
//
// Styrs av miljövariabler: ANDJAKT_UT (mapp för logg och bilder), ANDJAKT_BREDD (bildpunkter per öga), ANDJAKT_UTAN (tillägg
// som headsetet ska låtsas sakna, till exempel "pcm,param"), ANDJAKT_SLUT (längsta tid i sekunder).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <GL/gl.h>
#include <mmsystem.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_OPENGL
#include <openxr/openxr.h>
#include <unknwn.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {
const int64_t FORSKJUT = 5'000'000'000'000; // headsetets klocka går en och en halv timme före datorns
const double BRYTPUNKT = .55; // samma som appens
const int PORT = 47731;

struct V {
	double x = 0, y = 0, z = 0;
};
V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V operator*(V a, double s) { return { a.x * s, a.y * s, a.z * s }; }
double skal(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V norm(V a) { return a * (1 / std::sqrt(std::max(1e-18, skal(a, a)))); }
struct Q {
	double x = 0, y = 0, z = 0, w = 1;
};
Q operator*(Q a, Q b) {
	return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
Q inv(Q q) { return { -q.x, -q.y, -q.z, q.w }; }
Q axel(V a, double v) {
	a = norm(a) * std::sin(v / 2);
	return { a.x, a.y, a.z, std::cos(v / 2) };
}
V rot(Q q, V v) {
	Q r = q * Q{ v.x, v.y, v.z, 0 } * inv(q);
	return { r.x, r.y, r.z };
}
struct P {
	Q q;
	V p;
};
P operator*(P a, P b) { return { a.q * b.q, a.p + rot(a.q, b.p) }; }
P inv(P a) { return { inv(a.q), rot(inv(a.q), a.p * -1) }; }
XrPosef till(P a) {
	return { { (float)a.q.x, (float)a.q.y, (float)a.q.z, (float)a.q.w }, { (float)a.p.x, (float)a.p.y, (float)a.p.z } };
}
P fran(const XrPosef &a) {
	return { { a.orientation.x, a.orientation.y, a.orientation.z, a.orientation.w }, { a.position.x, a.position.y, a.position.z } };
}

int64_t qpc() {
	LARGE_INTEGER q;
	QueryPerformanceCounter(&q);
	return q.QuadPart;
}
int64_t qpc_ns(int64_t q) {
	static int64_t f = [] { LARGE_INTEGER l; QueryPerformanceFrequency(&l); return (int64_t)l.QuadPart; }();
	return q / f * 1000000000 + q % f * 1000000000 / f;
}
XrTime nu() { return qpc_ns(qpc()) + FORSKJUT; }

std::mutex las;
FILE *logg = nullptr;
std::string utmapp;
std::atomic<int64_t> start{ 0 }, fokus{ 0 }; // när appen visade sin första bild och när den fick fokus

double sek(XrTime t) { return start ? (t - start) * 1e-9 : -1; }
void skriv(const char *f, ...) {
	if (!logg) {
		return;
	}
	va_list a;
	va_start(a, f);
	fprintf(logg, "%8.3f  ", sek(nu()));
	vfprintf(logg, f, a);
	fputc('\n', logg);
	fflush(logg);
	va_end(a);
}

// ---------------------------------------------------------------- vad händerna gör

struct Led { // från t0 hålls handen så här och vrids w rad/s
	int64_t t0;
	P pose;
	V w;
	double bl; // så lång tid tar det att komma dit
};
const double RAMP = .16, HALL = .05, SLAPP = .08; // avtryckaren: in, kvar, ut
struct Hand {
	std::deque<Led> led;
	std::vector<int64_t> tryck; // när trycken börjar
	std::map<std::string, int64_t> knapp; // hålls nedtryckt till
	double kram = 0;
	float avlast = 0; // det appen fick vid senaste synken
	int64_t avlast_tid = 0;
	bool andrad = false;
	bool fast = false; // hålls i den andra handens vapen, på platsen fp
	P fp;
} hd[2];
std::deque<std::array<double, 3>> synkar; // när appen läste av knapparna, och vad den såg

P vriden(const Led &l, int64_t t) {
	double w = std::sqrt(skal(l.w, l.w)), s = (t - l.t0) * 1e-9;
	return w < 1e-6 ? l.pose : P{ axel(l.w, w * s) * l.pose.q, l.pose.p };
}
P handen_(const std::deque<Led> &l, int i, int64_t t) {
	P a = vriden(l[i], t);
	double u = (t - l[i].t0) * 1e-9 / std::max(1e-3, l[i].bl);
	if (u >= 1 || i == 0) {
		return a;
	}
	u = std::max(0., u);
	u = u * u * (3 - 2 * u);
	P b = handen_(l, i - 1, t);
	double s = (a.q.x * b.q.x + a.q.y * b.q.y + a.q.z * b.q.z + a.q.w * b.q.w < 0 ? -1 : 1) * u;
	Q q{ b.q.x * (1 - u) + a.q.x * s, b.q.y * (1 - u) + a.q.y * s, b.q.z * (1 - u) + a.q.z * s, b.q.w * (1 - u) + a.q.w * s };
	double n = 1 / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
	return { { q.x * n, q.y * n, q.z * n, q.w * n }, b.p * (1 - u) + a.p * u };
}
P sikte(int h, int64_t t) { // handkontrollens riktning, med låset taget
	if (hd[h].fast) {
		P b = sikte(1 - h, t);
		return { b.q * hd[h].fp.q, b.p + rot(b.q, hd[h].fp.p) };
	}
	const auto &l = hd[h].led;
	if (l.empty()) {
		return { axel({ 1, 0, 0 }, -.3), { h ? .2 : -.2, .95, -.25 } };
	}
	int i = (int)l.size() - 1;
	while (i > 0 && l[i].t0 > t) {
		i--;
	}
	return handen_(l, i, t);
}
P grepp(int h, int64_t t) {
	P p = sikte(h, t);
	return { p.q * axel({ 1, 0, 0 }, -.7), p.p };
}
double avtryckare(int h, int64_t t) {
	double v = 0;
	for (int64_t s : hd[h].tryck) {
		double u = (t - s) * 1e-9;
		if (u > 0 && u < RAMP + HALL + SLAPP) {
			v = std::max(v, u < RAMP ? u / RAMP : (u < RAMP + HALL ? 1 : 1 - (u - RAMP - HALL) / SLAPP));
		}
	}
	return v;
}
bool bara_hander(double) { return false; }
double SLUT = 200;
int nasta_facit = 0;
std::recursive_mutex handlas;

P huvud(double t) { return { axel({ 0, 1, 0 }, .02 * std::sin(t)) * axel({ 1, 0, 0 }, .06), { .004 * std::sin(t * .7), 1.62, 0 } }; }

// ---------------------------------------------------------------- körmiljöns tillstånd

struct Handling {
	std::string namn;
	XrActionType typ;
	std::map<std::string, std::vector<std::string>> bind; // profil -> vägar
};
struct Rum {
	bool referens;
	XrReferenceSpaceType typ;
	Handling *a;
	int hand;
	P pose;
};
struct Kedja {
	GLuint tex[3];
	int w, h, lager;
	int nasta = 0, senast = 0;
	bool tagen = false;
};

std::vector<std::string> vagar;
std::vector<std::string> tillagg;
std::deque<XrEventDataBuffer> handelser;
HDC dc = nullptr;
XrSession const SES = (XrSession)0x5e5;
XrSessionState lage = XR_SESSION_STATE_UNKNOWN;
bool kor = false;
int bredd = 1032, hojd = 1080;
int64_t nasta_bild = 0, hopp_ns = 0;
// Ett riktigt headset visar bilden ungefär tre bilder senare. Datorn är långsam, så det räknas i appens egen takt.
const double FRAM = 3.2;
double bildtakt = 0;
int hopp_bilder = 0; // så länge är bildernas visningstid fel
int bilder = 0, med_lager = 0, tomma = 0, genomsikt_bilder = 0, vantade = 0;
bool genomsikt_igang = false;
XrBoundaryVisibilityMETA grans = XR_BOUNDARY_VISIBILITY_NOT_SUPPRESSED_META;
int64_t avtagen = 0, meny_till = 0; // headsetet av, systemmenyn öppen
bool slutat = false, sluta_nu = false;
std::deque<std::string> foton;
int foto = 0;
std::map<int, int> blandningar;
float hz = 72;

struct Vibb {
	int64_t tn; // lokal klocka
	double t;
	int hand, typ;
	float styrka, langd;
};
std::vector<Vibb> vibbar;

std::string text(XrPath p) { return p && p <= vagar.size() ? vagar[p - 1] : std::string(); }
bool vill(const char *namn) {
	const char *u = getenv("ANDJAKT_UTAN");
	return !u || !std::string(u).size() || std::string(std::string(",") + u + ",").find(std::string(",") + namn + ",") == std::string::npos;
}

template <class T>
void posta(const T &e) {
	XrEventDataBuffer b{ XR_TYPE_EVENT_DATA_BUFFER };
	memcpy(&b, &e, sizeof(T));
	handelser.push_back(b);
}
void byt(XrSessionState s) {
	static const char *N[] = { "UNKNOWN", "IDLE", "READY", "SYNCHRONIZED", "VISIBLE", "FOCUSED", "STOPPING", "LOSS_PENDING", "EXITING" };
	lage = s;
	XrEventDataSessionStateChanged e{ XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED, nullptr, SES, s, nu() };
	posta(e);
	skriv("läge: %s", N[s]);
}

// ---------------------------------------------------------------- bilder

typedef void(APIENTRY *PFN_texStorage3D)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei);
#define GL_TEXTURE_2D_ARRAY 0x8C1A
#define GL_SRGB8_ALPHA8 0x8C43
#define GL_TEXTURE_BINDING_2D_ARRAY 0x8C1D

/// Sparar båda ögonen bredvid varandra. Genomskinliga delar visar ett ljust låtsasrum, så att skuggor syns.
void fotografera(const Kedja &k, const XrRect2Di &r, bool genom, const std::string &vad) { // bara den del som visas
	std::vector<uint8_t> px((size_t)k.w * k.h * k.lager * 4);
	auto skapa = (void(APIENTRY *)(GLsizei, GLuint *))wglGetProcAddress("glGenFramebuffers");
	auto bind = (void(APIENTRY *)(GLenum, GLuint))wglGetProcAddress("glBindFramebuffer");
	auto fast = (void(APIENTRY *)(GLenum, GLenum, GLuint, GLint, GLint))wglGetProcAddress("glFramebufferTextureLayer");
	auto platt = (void(APIENTRY *)(GLenum, GLenum, GLenum, GLuint, GLint))wglGetProcAddress("glFramebufferTexture2D");
	auto bort = (void(APIENTRY *)(GLsizei, const GLuint *))wglGetProcAddress("glDeleteFramebuffers");
	GLint forut = 0;
	GLuint fbo = 0;
	glGetIntegerv(0x8CAA, &forut); // GL_READ_FRAMEBUFFER_BINDING
	skapa(1, &fbo);
	bind(0x8CA8, fbo); // GL_READ_FRAMEBUFFER
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	for (int l = 0; l < k.lager; l++) {
		if (k.lager > 1) {
			fast(0x8CA8, 0x8CE0, k.tex[k.senast], 0, l);
		} else {
			platt(0x8CA8, 0x8CE0, GL_TEXTURE_2D, k.tex[k.senast], 0);
		}
		glReadPixels(0, 0, k.w, k.h, GL_RGBA, GL_UNSIGNED_BYTE, px.data() + (size_t)l * k.w * k.h * 4);
	}
	bind(0x8CA8, (GLuint)forut);
	bort(1, &fbo);
	const int bw = std::min(r.extent.width, k.w - r.offset.x), bh = std::min(r.extent.height, k.h - r.offset.y);
	int w = bw * k.lager, rad = (w * 3 + 3) & ~3;
	std::vector<uint8_t> ut(54 + (size_t)rad * bh);
	uint32_t storlek = (uint32_t)ut.size(), hv[] = { 54, 40, (uint32_t)w, (uint32_t)bh };
	ut[0] = 'B', ut[1] = 'M';
	memcpy(&ut[2], &storlek, 4);
	memcpy(&ut[10], hv, 16);
	ut[26] = 1, ut[28] = 24;
	double tackt[2] = {};
	for (int l = 0; l < k.lager; l++) {
		for (int y = 0; y < bh; y++) {
			for (int x = 0; x < bw; x++) {
				const uint8_t *p = &px[((size_t)l * k.h + y + r.offset.y) * k.w * 4 + (x + r.offset.x) * 4];
				uint8_t *q = &ut[54 + (size_t)y * rad + (l * bw + x) * 3];
				double a = genom ? p[3] / 255. : 1, bak = y < bh * .52 ? ((x / 60 + y / 60) & 1 ? 150 : 162) : 196;
				tackt[l & 1] += p[3] / 255. / ((double)bw * bh);
				for (int c = 0; c < 3; c++) {
					q[c] = (uint8_t)std::min(255., p[2 - c] + (1 - a) * bak);
				}
			}
		}
	}
	if (FILE *f = fopen((utmapp + "/headset-" + vad + ".bmp").c_str(), "wb")) {
		fwrite(ut.data(), 1, ut.size(), f);
		fclose(f);
	}
	foto++;
	skriv("bild %s sparad, täckning vänster öga %.2f, höger %.2f, GL-fel %u", vad.c_str(), tackt[0], tackt[1], (unsigned)glGetError());
}

// ---------------------------------------------------------------- funktionerna

#define X(ret, namn, ...) ret XRAPI_CALL namn(__VA_ARGS__)

template <class T, class S>
XrResult lista(const S &fran_, uint32_t kap, uint32_t *antal, T *ut) {
	*antal = (uint32_t)fran_.size();
	if (kap == 0) {
		return XR_SUCCESS;
	}
	if (kap < fran_.size()) {
		return XR_ERROR_SIZE_INSUFFICIENT;
	}
	std::copy(fran_.begin(), fran_.end(), ut);
	return XR_SUCCESS;
}

X(XrResult, enumerateInstanceExtensionProperties, const char *, uint32_t kap, uint32_t *antal, XrExtensionProperties *ut) {
	std::vector<std::string> v = { "XR_KHR_opengl_enable", "XR_KHR_win32_convert_performance_counter_time", "XR_EXT_local_floor", "XR_META_touch_controller_plus" };
	auto kanske = [&](const char *n, const char *kort) {
		if (vill(kort)) {
			v.push_back(n);
		}
	};
	kanske("XR_EXT_hand_tracking", "hander");
	kanske("XR_EXT_hand_interaction", "hander");
	kanske("XR_FB_haptic_pcm", "pcm");
	kanske("XR_EXT_haptic_parametric", "param");
	kanske("XR_FB_display_refresh_rate", "hz");
	kanske("XR_FB_passthrough", "genomsikt");
	kanske("XR_META_boundary_visibility", "grans");
	*antal = (uint32_t)v.size();
	if (!kap) {
		return XR_SUCCESS;
	}
	for (uint32_t i = 0; i < std::min(kap, *antal); i++) {
		ut[i].extensionVersion = 1;
		snprintf(ut[i].extensionName, sizeof ut[i].extensionName, "%s", v[i].c_str());
	}
	return XR_SUCCESS;
}

X(XrResult, createInstance, const XrInstanceCreateInfo *in, XrInstance *ut) {
	const char *m = getenv("ANDJAKT_UT");
	utmapp = m ? m : ".";
	logg = fopen((utmapp + "/headset.log").c_str(), "w");
	if (const char *b = getenv("ANDJAKT_BREDD")) {
		bredd = atoi(b);
		hojd = bredd * 1760 / 1680;
	}
	if (const char *s = getenv("ANDJAKT_SLUT")) {
		SLUT = atof(s);
	}
	timeBeginPeriod(1);
	for (uint32_t i = 0; i < in->enabledExtensionCount; i++) {
		tillagg.push_back(in->enabledExtensionNames[i]);
		skriv("tillägg: %s", in->enabledExtensionNames[i]);
	}
	skriv("app: %s, OpenXR %d.%d", in->applicationInfo.applicationName, (int)XR_VERSION_MAJOR(in->applicationInfo.apiVersion), (int)XR_VERSION_MINOR(in->applicationInfo.apiVersion));
	*ut = (XrInstance)0x1757;
	return XR_SUCCESS;
}
X(XrResult, destroyInstance, XrInstance) {
	skriv("instansen stängd");
	return XR_SUCCESS;
}
X(XrResult, getInstanceProperties, XrInstance, XrInstanceProperties *p) {
	p->runtimeVersion = XR_MAKE_VERSION(1, 0, 0);
	snprintf(p->runtimeName, sizeof p->runtimeName, "Andjakts låtsasheadset");
	return XR_SUCCESS;
}
X(XrResult, resultToString, XrInstance, XrResult r, char b[XR_MAX_RESULT_STRING_SIZE]) {
	snprintf(b, XR_MAX_RESULT_STRING_SIZE, "XrResult %d", (int)r);
	return XR_SUCCESS;
}
X(XrResult, structureTypeToString, XrInstance, XrStructureType r, char b[XR_MAX_STRUCTURE_NAME_SIZE]) {
	snprintf(b, XR_MAX_STRUCTURE_NAME_SIZE, "XrStructureType %d", (int)r);
	return XR_SUCCESS;
}
X(XrResult, pollEvent, XrInstance, XrEventDataBuffer *e) {
	std::lock_guard<std::mutex> l(las);
	if (handelser.empty()) {
		return XR_EVENT_UNAVAILABLE;
	}
	*e = handelser.front();
	handelser.pop_front();
	return XR_SUCCESS;
}
X(XrResult, getSystem, XrInstance, const XrSystemGetInfo *, XrSystemId *id) {
	*id = 1;
	return XR_SUCCESS;
}
X(XrResult, getSystemProperties, XrInstance, XrSystemId, XrSystemProperties *p) {
	p->vendorId = 0x2833;
	snprintf(p->systemName, sizeof p->systemName, "Låtsas-Quest 3");
	p->graphicsProperties = { 4128, 4128, 16 };
	p->trackingProperties = { XR_TRUE, XR_TRUE };
	for (auto *n = (XrBaseOutStructure *)p->next; n; n = n->next) {
		switch (n->type) {
			case XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT: ((XrSystemHandTrackingPropertiesEXT *)n)->supportsHandTracking = XR_TRUE; break;
			case XR_TYPE_SYSTEM_PASSTHROUGH_PROPERTIES_FB: ((XrSystemPassthroughPropertiesFB *)n)->supportsPassthrough = XR_TRUE; break;
			case XR_TYPE_SYSTEM_PASSTHROUGH_PROPERTIES2_FB:
				((XrSystemPassthroughProperties2FB *)n)->capabilities = XR_PASSTHROUGH_CAPABILITY_BIT_FB | XR_PASSTHROUGH_CAPABILITY_COLOR_BIT_FB;
				break;
			case XR_TYPE_SYSTEM_BOUNDARY_VISIBILITY_PROPERTIES_META:
				((XrSystemBoundaryVisibilityPropertiesMETA *)n)->supportsBoundaryVisibility = XR_TRUE;
				break;
			default: break;
		}
	}
	return XR_SUCCESS;
}
X(XrResult, enumerateViewConfigurations, XrInstance, XrSystemId, uint32_t kap, uint32_t *n, XrViewConfigurationType *ut) {
	return lista(std::vector<XrViewConfigurationType>{ XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO }, kap, n, ut);
}
X(XrResult, getViewConfigurationProperties, XrInstance, XrSystemId, XrViewConfigurationType t, XrViewConfigurationProperties *p) {
	p->viewConfigurationType = t;
	p->fovMutable = XR_FALSE;
	return XR_SUCCESS;
}
X(XrResult, enumerateViewConfigurationViews, XrInstance, XrSystemId, XrViewConfigurationType, uint32_t kap, uint32_t *n, XrViewConfigurationView *ut) {
	*n = 2;
	for (uint32_t i = 0; i < std::min(kap, 2u); i++) {
		ut[i].recommendedImageRectWidth = bredd;
		ut[i].recommendedImageRectHeight = hojd;
		ut[i].maxImageRectWidth = ut[i].maxImageRectHeight = 4128;
		ut[i].recommendedSwapchainSampleCount = 1;
		ut[i].maxSwapchainSampleCount = 4;
	}
	return XR_SUCCESS;
}
X(XrResult, enumerateEnvironmentBlendModes, XrInstance, XrSystemId, XrViewConfigurationType, uint32_t kap, uint32_t *n, XrEnvironmentBlendMode *ut) {
	return lista(std::vector<XrEnvironmentBlendMode>{ XR_ENVIRONMENT_BLEND_MODE_OPAQUE }, kap, n, ut); // som Quest: genomsikten är ett eget lager
}
X(XrResult, getOpenGLGraphicsRequirementsKHR, XrInstance, XrSystemId, XrGraphicsRequirementsOpenGLKHR *r) {
	r->minApiVersionSupported = XR_MAKE_VERSION(3, 3, 0);
	r->maxApiVersionSupported = XR_MAKE_VERSION(4, 6, 0);
	return XR_SUCCESS;
}
X(XrResult, createSession, XrInstance, const XrSessionCreateInfo *in, XrSession *ut) {
	for (auto *n = (const XrBaseInStructure *)in->next; n; n = n->next) {
		if (n->type == XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR) {
			dc = ((const XrGraphicsBindingOpenGLWin32KHR *)n)->hDC;
		}
	}
	*ut = SES;
	std::lock_guard<std::mutex> l(las);
	skriv("session skapad, bildkort: %s", glGetString(GL_RENDERER) ? (const char *)glGetString(GL_RENDERER) : "?");
	auto en = (const GLubyte *(APIENTRY *)(GLenum, GLuint))wglGetProcAddress("glGetStringi");
	GLint antal = 0;
	bool tva_ogon = false;
	glGetIntegerv(0x821D, &antal); // GL_NUM_EXTENSIONS
	for (GLint i = 0; en && i < antal; i++) {
		const char *s = (const char *)en(GL_EXTENSIONS, (GLuint)i);
		tva_ogon |= s && strstr(s, "GL_OVR_multiview");
	}
	skriv("grafiktillägg: %d, båda ögonen ritas %s", antal, tva_ogon ? "i ett svep" : "ett i taget");
	byt(XR_SESSION_STATE_IDLE);
	byt(XR_SESSION_STATE_READY);
	return XR_SUCCESS;
}
void rapport();
X(XrResult, destroySession, XrSession) {
	skriv("sessionen stängd");
	rapport();
	return XR_SUCCESS;
}
X(XrResult, beginSession, XrSession, const XrSessionBeginInfo *) {
	std::lock_guard<std::mutex> l(las);
	kor = true;
	nasta_bild = 0;
	byt(XR_SESSION_STATE_SYNCHRONIZED);
	byt(XR_SESSION_STATE_VISIBLE);
	byt(XR_SESSION_STATE_FOCUSED);
	if (!fokus) {
		fokus = nu();
	}
	return XR_SUCCESS;
}
X(XrResult, endSession, XrSession) {
	std::lock_guard<std::mutex> l(las);
	kor = false;
	byt(XR_SESSION_STATE_IDLE);
	return XR_SUCCESS;
}
X(XrResult, requestExitSession, XrSession) {
	std::lock_guard<std::mutex> l(las);
	byt(XR_SESSION_STATE_STOPPING);
	return XR_SUCCESS;
}
X(XrResult, enumerateReferenceSpaces, XrSession, uint32_t kap, uint32_t *n, XrReferenceSpaceType *ut) {
	return lista(std::vector<XrReferenceSpaceType>{ XR_REFERENCE_SPACE_TYPE_VIEW, XR_REFERENCE_SPACE_TYPE_LOCAL, XR_REFERENCE_SPACE_TYPE_STAGE, XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR }, kap, n, ut);
}
X(XrResult, createReferenceSpace, XrSession, const XrReferenceSpaceCreateInfo *in, XrSpace *ut) {
	*ut = (XrSpace) new Rum{ true, in->referenceSpaceType, nullptr, 0, fran(in->poseInReferenceSpace) };
	return XR_SUCCESS;
}
X(XrResult, getReferenceSpaceBoundsRect, XrSession, XrReferenceSpaceType, XrExtent2Df *b) {
	*b = { 2, 2 };
	return XR_SUCCESS;
}
X(XrResult, createActionSpace, XrSession, const XrActionSpaceCreateInfo *in, XrSpace *ut) {
	std::lock_guard<std::mutex> l(las);
	*ut = (XrSpace) new Rum{ false, XR_REFERENCE_SPACE_TYPE_MAX_ENUM, (Handling *)in->action, text(in->subactionPath) == "/user/hand/right" ? 1 : 0, fran(in->poseInActionSpace) };
	return XR_SUCCESS;
}
X(XrResult, destroySpace, XrSpace s) {
	delete (Rum *)s;
	return XR_SUCCESS;
}

const char *PLUS = "/interaction_profiles/meta/touch_controller_plus", *TOUCH = "/interaction_profiles/oculus/touch_controller";
bool har_plus = false; // appar som inte anmält Quest 3:s egna handkontroller får den vanliga Touch-profilen, som på riktigt
const char *profil(double t) { return bara_hander(t) ? "/interaction_profiles/ext/hand_interaction_ext" : har_plus ? PLUS : TOUCH; }

std::string bindning(const Handling *a, int hand, double t) { // vilken knapp handlingen hör ihop med just nu
	auto i = a->bind.find(profil(t));
	if (i == a->bind.end()) {
		return "";
	}
	const char *for_ = hand ? "/user/hand/right" : "/user/hand/left";
	for (const std::string &v : i->second) {
		if (v.compare(0, strlen(for_), for_) == 0) {
			return v.substr(strlen(for_));
		}
	}
	return "";
}

bool var(const Rum *r, double t, P &ut) {
	if (r->referens) {
		switch (r->typ) {
			case XR_REFERENCE_SPACE_TYPE_VIEW: ut = huvud(t); break;
			case XR_REFERENCE_SPACE_TYPE_LOCAL: ut = { {}, { 0, 1.62, 0 } }; break;
			default: ut = {}; break;
		}
	} else {
		std::string b = bindning(r->a, r->hand, t);
		if (b.empty()) {
			return false;
		}
		const int64_t tn = start ? (int64_t)std::llround(t * 1e9) + start : nu();
		std::lock_guard<std::recursive_mutex> l(handlas);
		ut = b.find("grip") != std::string::npos ? grepp(r->hand, tn) : sikte(r->hand, tn);
	}
	ut = ut * r->pose;
	return true;
}
X(XrResult, locateSpace, XrSpace a_, XrSpace b_, XrTime tid, XrSpaceLocation *ut) {
	double t = sek(tid);
	P a, b;
	ut->locationFlags = 0;
	auto *vel = (XrSpaceVelocity *)ut->next;
	while (vel && vel->type != XR_TYPE_SPACE_VELOCITY) {
		vel = (XrSpaceVelocity *)vel->next;
	}
	if (vel) {
		vel->velocityFlags = 0;
	}
	if (!var((Rum *)a_, t, a) || !var((Rum *)b_, t, b)) {
		ut->pose = till({});
		return XR_SUCCESS;
	}
	P l = inv(b) * a;
	ut->pose = till(l);
	ut->locationFlags = 15;
	if (vel) {
		P a0, a1, c0, c1;
		const double e = .001;
		var((Rum *)a_, t - e, a0), var((Rum *)a_, t + e, a1), var((Rum *)b_, t - e, c0), var((Rum *)b_, t + e, c1);
		a0 = inv(c0) * a0, a1 = inv(c1) * a1;
		V v = (a1.p - a0.p) * (1 / (2 * e));
		Q d = a1.q * inv(a0.q);
		double s = d.w < 0 ? -1 : 1;
		V w = V{ d.x, d.y, d.z } * (s * 2 / (2 * e));
		vel->linearVelocity = { (float)v.x, (float)v.y, (float)v.z };
		vel->angularVelocity = { (float)w.x, (float)w.y, (float)w.z };
		vel->velocityFlags = XR_SPACE_VELOCITY_LINEAR_VALID_BIT | XR_SPACE_VELOCITY_ANGULAR_VALID_BIT;
	}
	return XR_SUCCESS;
}
X(XrResult, locateSpaces, XrSession, const XrSpacesLocateInfo *in, XrSpaceLocations *ut) {
	for (uint32_t i = 0; i < in->spaceCount; i++) {
		XrSpaceLocation l{ XR_TYPE_SPACE_LOCATION };
		locateSpace(in->spaces[i], in->baseSpace, in->time, &l);
		ut->locations[i] = { l.locationFlags, l.pose };
	}
	return XR_SUCCESS;
}
X(XrResult, locateViews, XrSession, const XrViewLocateInfo *in, XrViewState *s, uint32_t kap, uint32_t *n, XrView *v) {
	*n = 2;
	double t = sek(in->displayTime);
	P b;
	var((Rum *)in->space, t, b);
	for (uint32_t i = 0; i < std::min(kap, 2u); i++) {
		v[i].pose = till(inv(b) * huvud(t) * P{ {}, { i ? .032 : -.032, 0, 0 } });
		float yt = .94f, inn = .70f;
		v[i].fov = { i ? -inn : -yt, i ? yt : inn, .77f, -.96f };
	}
	s->viewStateFlags = 15;
	return XR_SUCCESS;
}

// ---------------------------------------------------------------- bildkedjor

X(XrResult, enumerateSwapchainFormats, XrSession, uint32_t kap, uint32_t *n, int64_t *ut) {
	return lista(std::vector<int64_t>{ GL_SRGB8_ALPHA8, GL_RGBA8, 0x81A6, 0x88F0 }, kap, n, ut);
}
X(XrResult, createSwapchain, XrSession, const XrSwapchainCreateInfo *in, XrSwapchain *ut) {
	auto lagra = (PFN_texStorage3D)wglGetProcAddress("glTexStorage3D");
	typedef void(APIENTRY * T2)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
	auto lagra2 = (T2)wglGetProcAddress("glTexStorage2D");
	if (!lagra || !lagra2) {
		return XR_ERROR_RUNTIME_FAILURE;
	}
	Kedja *k = new Kedja;
	k->w = in->width, k->h = in->height, k->lager = in->arraySize;
	glGenTextures(3, k->tex);
	GLenum typ = k->lager > 1 ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
	for (GLuint t : k->tex) {
		glBindTexture(typ, t);
		if (k->lager > 1) {
			lagra(typ, 1, (GLenum)in->format, k->w, k->h, k->lager);
		} else {
			lagra2(typ, 1, (GLenum)in->format, k->w, k->h);
		}
		glTexParameteri(typ, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(typ, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}
	glBindTexture(typ, 0);
	skriv("bildkedja %dx%d, %d lager, format 0x%x, GL-fel %u", k->w, k->h, k->lager, (unsigned)in->format, (unsigned)glGetError());
	*ut = (XrSwapchain)k;
	return XR_SUCCESS;
}
X(XrResult, destroySwapchain, XrSwapchain s) {
	Kedja *k = (Kedja *)s;
	glDeleteTextures(3, k->tex);
	delete k;
	return XR_SUCCESS;
}
X(XrResult, enumerateSwapchainImages, XrSwapchain s, uint32_t kap, uint32_t *n, XrSwapchainImageBaseHeader *ut) {
	*n = 3;
	auto *b = (XrSwapchainImageOpenGLKHR *)ut;
	for (uint32_t i = 0; i < std::min(kap, 3u); i++) {
		b[i].image = ((Kedja *)s)->tex[i];
	}
	return XR_SUCCESS;
}
X(XrResult, acquireSwapchainImage, XrSwapchain s, const XrSwapchainImageAcquireInfo *, uint32_t *i) {
	Kedja *k = (Kedja *)s;
	if (k->tagen) {
		skriv("FEL: bilden var redan tagen");
	}
	k->tagen = true;
	*i = k->nasta;
	return XR_SUCCESS;
}
X(XrResult, waitSwapchainImage, XrSwapchain, const XrSwapchainImageWaitInfo *) { return XR_SUCCESS; }
X(XrResult, releaseSwapchainImage, XrSwapchain s, const XrSwapchainImageReleaseInfo *) {
	Kedja *k = (Kedja *)s;
	k->senast = k->nasta;
	k->nasta = (k->nasta + 1) % 3;
	k->tagen = false;
	return XR_SUCCESS;
}

// ---------------------------------------------------------------- bilder och manus

void order(const std::string &s) { // en rad från provet
	char ord[32] = "", vad[64] = "";
	int h = 0, n = 0;
	sscanf(s.c_str(), "%31s%n", ord, &n);
	const char *r = s.c_str() + n;
	const std::string o = ord;
	const int64_t tn = nu();
	std::lock_guard<std::recursive_mutex> l(handlas);
	if (o == "hand") { // hand h  p q w  blandning  tid (lokal klocka, ns)
		Led x{};
		double t0 = 0;
		if (sscanf(r, "%d %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf", &h, &x.pose.p.x, &x.pose.p.y, &x.pose.p.z, &x.pose.q.x, &x.pose.q.y, &x.pose.q.z, &x.pose.q.w,
					&x.w.x, &x.w.y, &x.w.z, &x.bl, &t0) == 13) {
			// Läget gäller vid tiden t0. Rörelsen dit börjar strax, så att inget som appen redan frågat om ändras.
			const int64_t gal = (int64_t)t0 + FORSKJUT, borjan = tn + 12'000'000;
			x.t0 = gal;
			x.pose = vriden(x, borjan);
			x.t0 = borjan;
			auto &led = hd[h & 1].led;
			if (led.empty()) {
				led.push_back({ 0, sikte(h & 1, tn), {}, 0 });
			}
			led.push_back(x);
			while (led.size() > 24) {
				led.pop_front();
			}
		}
	} else if (o == "fast") { // håll i den andra handens vapen: fast h  p q  (h = -1 släpper)
		P q;
		sscanf(r, "%d %lf %lf %lf %lf %lf %lf %lf", &h, &q.p.x, &q.p.y, &q.p.z, &q.q.x, &q.q.y, &q.q.z, &q.q.w);
		hd[0].fast = hd[1].fast = false;
		if (h >= 0) {
			hd[h & 1].fast = true;
			hd[h & 1].fp = q;
		}
	} else if (o == "tryck") {
		double om = 0;
		sscanf(r, "%d %lf", &h, &om);
		hd[h & 1].tryck.push_back(tn + (int64_t)(om * 1e9));
	} else if (o == "knapp") {
		sscanf(r, "%d %63s", &h, vad);
		hd[h & 1].knapp[vad] = tn + 150'000'000;
	} else if (o == "kram") {
		sscanf(r, "%d %lf", &h, &hd[h & 1].kram);
	} else if (o == "foto") {
		sscanf(r, "%63s", vad);
		foton.push_back(vad);
	} else if (o == "omcentrera") {
		for (XrReferenceSpaceType q : { XR_REFERENCE_SPACE_TYPE_LOCAL, XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR }) {
			XrEventDataReferenceSpaceChangePending e{ XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING, nullptr, SES, q, tn, XR_TRUE, till({}) };
			posta(e);
		}
		skriv("rummet centreras om");
	} else if (o == "meny") {
		skriv("systemmenyn öppnas");
		meny_till = tn + 900'000'000;
		byt(XR_SESSION_STATE_VISIBLE);
	} else if (o == "av") {
		skriv("headsetet tas av");
		avtagen = tn + 1'500'000'000;
		byt(XR_SESSION_STATE_VISIBLE);
		byt(XR_SESSION_STATE_SYNCHRONIZED);
		byt(XR_SESSION_STATE_STOPPING);
	} else if (o == "hopp") { // några bilder får fel visningstid, sedan rättas klockan
		double sek = 0;
		sscanf(r, "%lf", &sek);
		hopp_ns = (int64_t)(sek * 1e9);
		hopp_bilder = 5;
		skriv("klockan hoppar %.1f s", sek);
	} else if (o == "slut") {
		sluta_nu = true;
	} else if (o == "logg") {
		skriv("provet:%s", r);
	}
}

void facit() { // var vapnet pekade när avtryckaren passerade brytpunkten
	std::lock_guard<std::recursive_mutex> l(handlas);
	for (int h = 0; h < 2; h++) {
		auto &tr = hd[h].tryck;
		while (!tr.empty() && nu() - tr.front() > 700'000'000) {
			const int64_t tb = tr.front() + (int64_t)(BRYTPUNKT * RAMP * 1e9);
			P p = sikte(h, tb);
			V d = rot(p.q, { 0, 0, -1 });
			double fore = 0, efter = 0, vf = 0, ve = 0; // avläsningarna på var sida om brytpunkten
			for (auto &s : synkar) {
				if (s[0] <= tb) {
					fore = s[0], vf = s[1 + h];
				} else if (!efter) {
					efter = s[0], ve = s[1 + h];
				}
			}
			fprintf(logg, "FACIT %d %d %lld %.6f %.6f %.6f %.7f %.7f %.7f %.3f %.3f %.3f\n", nasta_facit++, h, (long long)(tb - FORSKJUT), p.p.x, p.p.y, p.p.z, d.x, d.y, d.z,
					(efter - fore) * 1e-6, vf, ve);
			tr.erase(tr.begin());
		}
	}
}

void manus() { // körs en gång per bild, med låset taget
	static SOCKET s = [] {
		WSADATA w;
		WSAStartup(MAKEWORD(2, 2), &w);
		SOCKET q = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		sockaddr_in a{};
		a.sin_family = AF_INET;
		a.sin_port = htons(PORT);
		a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		u_long pa = 1;
		ioctlsocket(q, FIONBIO, &pa);
		if (bind(q, (sockaddr *)&a, sizeof a)) {
			skriv("FEL: kunde inte lyssna på port %d", PORT);
		}
		return q;
	}();
	char b[2048];
	int n;
	while ((n = recv(s, b, sizeof b - 1, 0)) > 0) {
		b[n] = 0;
		std::string alla = b;
		for (size_t i = 0, e; i < alla.size(); i = e + 1) {
			e = std::min(alla.find('\n', i), alla.size());
			order(alla.substr(i, e - i));
		}
	}
	facit();
	if (meny_till && nu() > meny_till) {
		meny_till = 0;
		byt(XR_SESSION_STATE_FOCUSED);
	}
}

X(XrResult, waitFrame, XrSession, const XrFrameWaitInfo *, XrFrameState *ut) {
	const int64_t per = (int64_t)(1e9 / hz);
	int64_t n = nu();
	if (!nasta_bild || n > nasta_bild + 10 * per) {
		nasta_bild = n;
	}
	nasta_bild += per;
	while (nasta_bild < n) { // hann inte: vänta in nästa
		nasta_bild += per;
		vantade++;
	}
	while ((n = nu()) < nasta_bild) {
		Sleep((DWORD)std::max<int64_t>(0, (nasta_bild - n) / 1000000));
	}
	static int64_t forra_bild = nasta_bild - per; // första bilden: ingen takt att mäta än
	const double langd = std::min(4e8, (double)(nasta_bild - forra_bild));
	bildtakt += (langd - bildtakt) * (bildtakt ? .08 : 1.);
	forra_bild = nasta_bild;
	ut->predictedDisplayTime = nasta_bild + std::max(2 * per, (int64_t)(FRAM * bildtakt)) + (hopp_bilder > 0 ? hopp_ns : 0);
	hopp_bilder--;
	ut->predictedDisplayPeriod = per;
	ut->shouldRender = lage == XR_SESSION_STATE_VISIBLE || lage == XR_SESSION_STATE_FOCUSED;
	std::lock_guard<std::mutex> l(las);
	manus();
	return XR_SUCCESS;
}
X(XrResult, beginFrame, XrSession, const XrFrameBeginInfo *) { return XR_SUCCESS; }
X(XrResult, endFrame, XrSession, const XrFrameEndInfo *in) {
	bilder++;
	blandningar[in->environmentBlendMode]++;
	const XrCompositionLayerProjection *proj = nullptr;
	bool genom = false, blandar = false;
	std::string ordning;
	for (uint32_t i = 0; i < in->layerCount; i++) {
		const XrCompositionLayerBaseHeader *b = in->layers[i];
		if (b->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
			proj = (const XrCompositionLayerProjection *)b;
			blandar = b->layerFlags & XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
			ordning += blandar ? " bild(genomskinlig)" : " bild";
		} else if (b->type == XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB) {
			genom = genomsikt_igang;
			ordning += " genomsikt";
		} else {
			ordning += " lager" + std::to_string(b->type);
		}
	}
	static std::string forra;
	if (ordning != forra) {
		skriv("lager:%s", ordning.empty() ? " inga" : ordning.c_str());
		forra = ordning;
	}
	if (!proj) {
		tomma++;
		return XR_SUCCESS;
	}
	if (!start) {
		skriv("första bilden efter %.1f s", (nu() - fokus) * 1e-9);
		start = nu();
	}
	med_lager++;
	static XrRect2Di forra_yta{};
	const XrRect2Di yta = proj->views[0].subImage.imageRect;
	if (memcmp(&yta, &forra_yta, sizeof yta)) {
		skriv("bilden som visas: %d x %d", yta.extent.width, yta.extent.height);
		forra_yta = yta;
	}
	genomsikt_bilder += genom && blandar;
	if (!foton.empty()) {
		fotografera(*(Kedja *)proj->views[0].subImage.swapchain, proj->views[0].subImage.imageRect, genom && blandar, foton.front());
		foton.pop_front();
	}
	return XR_SUCCESS;
}

// ---------------------------------------------------------------- handlingar

X(XrResult, stringToPath, XrInstance, const char *s, XrPath *ut) {
	std::lock_guard<std::mutex> l(las);
	auto i = std::find(vagar.begin(), vagar.end(), s);
	if (i == vagar.end()) {
		vagar.push_back(s);
		*ut = vagar.size();
	} else {
		*ut = i - vagar.begin() + 1;
	}
	return XR_SUCCESS;
}
X(XrResult, pathToString, XrInstance, XrPath p, uint32_t kap, uint32_t *n, char *ut) {
	std::lock_guard<std::mutex> l(las);
	std::string s = text(p);
	*n = (uint32_t)s.size() + 1;
	if (kap) {
		snprintf(ut, kap, "%s", s.c_str());
	}
	return s.empty() ? XR_ERROR_PATH_INVALID : XR_SUCCESS;
}
X(XrResult, createActionSet, XrInstance, const XrActionSetCreateInfo *in, XrActionSet *ut) {
	*ut = (XrActionSet) new std::string(in->actionSetName);
	return XR_SUCCESS;
}
X(XrResult, destroyActionSet, XrActionSet) { return XR_SUCCESS; }
X(XrResult, createAction, XrActionSet, const XrActionCreateInfo *in, XrAction *ut) {
	*ut = (XrAction) new Handling{ in->actionName, in->actionType, {} };
	return XR_SUCCESS;
}
X(XrResult, destroyAction, XrAction) { return XR_SUCCESS; }
X(XrResult, suggestInteractionProfileBindings, XrInstance, const XrInteractionProfileSuggestedBinding *in) {
	std::lock_guard<std::mutex> l(las);
	std::string p = text(in->interactionProfile);
	for (uint32_t i = 0; i < in->countSuggestedBindings; i++) {
		((Handling *)in->suggestedBindings[i].action)->bind[p].push_back(text(in->suggestedBindings[i].binding));
	}
	har_plus |= p == PLUS;
	skriv("knappar för %s: %u", p.c_str(), in->countSuggestedBindings);
	return XR_SUCCESS;
}
X(XrResult, attachSessionActionSets, XrSession, const XrSessionActionSetsAttachInfo *) { return XR_SUCCESS; }
X(XrResult, getCurrentInteractionProfile, XrSession, XrPath topp, XrInteractionProfileState *ut) {
	std::string h = text(topp);
	if (h.find("/user/hand/") != 0) {
		ut->interactionProfile = XR_NULL_PATH;
		return XR_SUCCESS;
	}
	return stringToPath((XrInstance)1, profil(sek(nu())), &ut->interactionProfile);
}
X(XrResult, syncActions, XrSession, const XrActionsSyncInfo *) {
	std::lock_guard<std::recursive_mutex> l(handlas);
	const int64_t t = nu() - 2'000'000;
	synkar.push_back({ (double)t, avtryckare(0, t), avtryckare(1, t) });
	if (synkar.size() > 400) {
		synkar.pop_front();
	}
	for (int h = 0; h < 2; h++) { // knapparna mäts av strax innan appen frågar
		const float v = (float)avtryckare(h, t);
		hd[h].andrad = v != hd[h].avlast;
		if (hd[h].andrad) {
			hd[h].avlast_tid = t;
		}
		hd[h].avlast = v;
	}
	return lage == XR_SESSION_STATE_FOCUSED ? XR_SUCCESS : XR_SESSION_NOT_FOCUSED;
}

float knapp(const XrActionStateGetInfo *in, XrBool32 &aktiv) {
	double t = sek(nu());
	std::lock_guard<std::mutex> l(las);
	int h = text(in->subactionPath) == "/user/hand/right";
	std::string b = bindning((Handling *)in->action, h, t);
	aktiv = lage == XR_SESSION_STATE_FOCUSED && !b.empty();
	if (!aktiv) {
		return 0;
	}
	if (b.find("/input/trigger") == 0 || b.find("/input/pinch") == 0) {
		return b.find("touch") != std::string::npos ? 0 : hd[h].avlast;
	}
	std::lock_guard<std::recursive_mutex> l2(handlas);
	if (b.find("/input/squeeze") == 0) {
		return (float)hd[h].kram;
	}
	for (auto &k : hd[h].knapp) {
		if (b == "/input/" + k.first + "/click" && k.second > nu()) {
			return 1;
		}
	}
	return 0;
}
X(XrResult, getActionStateBoolean, XrSession, const XrActionStateGetInfo *in, XrActionStateBoolean *ut) {
	ut->currentState = knapp(in, ut->isActive) > .5f;
	ut->changedSinceLastSync = XR_FALSE;
	return XR_SUCCESS;
}
X(XrResult, getActionStateFloat, XrSession, const XrActionStateGetInfo *in, XrActionStateFloat *ut) {
	ut->currentState = knapp(in, ut->isActive);
	std::lock_guard<std::recursive_mutex> l(handlas);
	const Hand &h = hd[text(in->subactionPath) == "/user/hand/right"];
	ut->changedSinceLastSync = h.andrad;
	ut->lastChangeTime = h.avlast_tid;
	return XR_SUCCESS;
}
X(XrResult, getActionStateVector2f, XrSession, const XrActionStateGetInfo *in, XrActionStateVector2f *ut) {
	knapp(in, ut->isActive);
	ut->currentState = { 0, 0 };
	return XR_SUCCESS;
}
X(XrResult, getActionStatePose, XrSession, const XrActionStateGetInfo *in, XrActionStatePose *ut) {
	knapp(in, ut->isActive);
	return XR_SUCCESS;
}
X(XrResult, enumerateBoundSourcesForAction, XrSession, const XrBoundSourcesForActionEnumerateInfo *, uint32_t, uint32_t *n, XrPath *) {
	*n = 0;
	return XR_SUCCESS;
}
X(XrResult, getInputSourceLocalizedName, XrSession, const XrInputSourceLocalizedNameGetInfo *, uint32_t, uint32_t *n, char *) {
	*n = 0;
	return XR_SUCCESS;
}
X(XrResult, applyHapticFeedback, XrSession, const XrHapticActionInfo *in, const XrHapticBaseHeader *v) {
	double t = sek(nu());
	std::lock_guard<std::mutex> l(las);
	Vibb q{ nu() - FORSKJUT, t, text(in->subactionPath) == "/user/hand/right", 1, 0, 0 };
	switch (v->type) {
		case XR_TYPE_HAPTIC_PCM_VIBRATION_FB: {
			auto *p = (const XrHapticPcmVibrationFB *)v;
			q.typ = 3;
			for (uint32_t i = 0; i < p->bufferSize; i++) {
				q.styrka = std::max(q.styrka, std::fabs(p->buffer[i]));
			}
			q.langd = p->bufferSize / p->sampleRate;
			if (p->samplesConsumed) {
				*p->samplesConsumed = p->bufferSize;
			}
		} break;
		case XR_TYPE_HAPTIC_PARAMETRIC_VIBRATION_EXT: {
			auto *p = (const XrHapticParametricVibrationEXT *)v;
			q.typ = 2;
			for (uint32_t i = 0; i < p->amplitudePointCount; i++) {
				q.styrka = std::max(q.styrka, p->amplitudePoints[i].value);
				q.langd = p->amplitudePoints[i].time * 1e-9f;
			}
		} break;
		default: {
			auto *p = (const XrHapticVibration *)v;
			q.styrka = p->amplitude;
			q.langd = p->duration * 1e-9f;
		}
	}
	vibbar.push_back(q);
	return XR_SUCCESS;
}
X(XrResult, stopHapticFeedback, XrSession, const XrHapticActionInfo *) { return XR_SUCCESS; }

// ---------------------------------------------------------------- tillägg

X(XrResult, convertQpc, XrInstance, const LARGE_INTEGER *q, XrTime *t) {
	*t = qpc_ns(q->QuadPart) + FORSKJUT;
	return XR_SUCCESS;
}
X(XrResult, convertTimeQpc, XrInstance, XrTime, LARGE_INTEGER *q) {
	QueryPerformanceCounter(q);
	return XR_SUCCESS;
}
X(XrResult, enumerateRates, XrSession, uint32_t kap, uint32_t *n, float *ut) { return lista(std::vector<float>{ 72, 80, 90, 120 }, kap, n, ut); }
X(XrResult, getRate, XrSession, float *ut) {
	*ut = hz;
	return XR_SUCCESS;
}
X(XrResult, requestRate, XrSession, float v) {
	std::lock_guard<std::mutex> l(las);
	if (v > 0) {
		XrEventDataDisplayRefreshRateChangedFB e{ XR_TYPE_EVENT_DATA_DISPLAY_REFRESH_RATE_CHANGED_FB, nullptr, hz, v };
		posta(e);
		hz = v;
	}
	skriv("appen vill ha %.0f bilder/s", v);
	return XR_SUCCESS;
}
X(XrResult, pcmRate, XrSession, const XrHapticActionInfo *, XrDevicePcmSampleRateGetInfoFB *ut) {
	ut->sampleRate = 2000;
	return XR_SUCCESS;
}
X(XrResult, createHandTracker, XrSession, const XrHandTrackerCreateInfoEXT *in, XrHandTrackerEXT *ut) {
	*ut = (XrHandTrackerEXT)(uintptr_t)(in->hand == XR_HAND_RIGHT_EXT ? 0x101 : 0x100);
	return XR_SUCCESS;
}
X(XrResult, destroyHandTracker, XrHandTrackerEXT) { return XR_SUCCESS; }
X(XrResult, locateHandJoints, XrHandTrackerEXT, const XrHandJointsLocateInfoEXT *, XrHandJointLocationsEXT *ut) {
	ut->isActive = XR_FALSE;
	for (uint32_t i = 0; i < ut->jointCount; i++) {
		ut->jointLocations[i].locationFlags = 0;
	}
	return XR_SUCCESS;
}
X(XrResult, createPassthrough, XrSession, const XrPassthroughCreateInfoFB *in, XrPassthroughFB *ut) {
	*ut = (XrPassthroughFB)0x9a55;
	genomsikt_igang = in->flags & XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB;
	skriv("genomsikt skapad");
	return XR_SUCCESS;
}
X(XrResult, passthroughOk, XrPassthroughFB) { return XR_SUCCESS; }
X(XrResult, passthroughStart, XrPassthroughFB) {
	genomsikt_igang = true;
	skriv("genomsikt på");
	return XR_SUCCESS;
}
X(XrResult, passthroughPause, XrPassthroughFB) {
	genomsikt_igang = false;
	skriv("genomsikt av");
	return XR_SUCCESS;
}
X(XrResult, createLayer, XrSession, const XrPassthroughLayerCreateInfoFB *in, XrPassthroughLayerFB *ut) {
	*ut = (XrPassthroughLayerFB)0x1a9e5;
	skriv("genomsiktslager skapat, typ %d", (int)in->purpose);
	return XR_SUCCESS;
}
X(XrResult, layerOk, XrPassthroughLayerFB) { return XR_SUCCESS; }
X(XrResult, layerStyle, XrPassthroughLayerFB, const XrPassthroughStyleFB *) { return XR_SUCCESS; }
X(XrResult, geometry, XrSession, const XrGeometryInstanceCreateInfoFB *, XrGeometryInstanceFB *) { return XR_ERROR_FEATURE_UNSUPPORTED; }
X(XrResult, geometryBort, XrGeometryInstanceFB) { return XR_SUCCESS; }
X(XrResult, geometryLage, XrGeometryInstanceFB, const XrGeometryInstanceTransformFB *) { return XR_SUCCESS; }
X(XrResult, requestBoundary, XrSession, XrBoundaryVisibilityMETA v) {
	std::lock_guard<std::mutex> l(las);
	grans = v;
	skriv("spelgränsen: %s", v == XR_BOUNDARY_VISIBILITY_SUPPRESSED_META ? "dold" : "synlig");
	XrEventDataBoundaryVisibilityChangedMETA e{ XR_TYPE_EVENT_DATA_BOUNDARY_VISIBILITY_CHANGED_META, nullptr, v };
	posta(e);
	return XR_SUCCESS;
}

// ---------------------------------------------------------------- facit

void rapport() {
	static bool klar = false;
	if (klar || !logg) {
		return;
	}
	klar = true;
	fprintf(logg, "\nRAPPORT\n");
	fprintf(logg, "bilder=%d med_bild=%d utan=%d genomsikt=%d missade_bildbyten=%d hz=%.0f\n", bilder, med_lager, tomma, genomsikt_bilder, vantade, hz);
	for (const Vibb &v : vibbar) {
		fprintf(logg, "VIBB %lld %d %d %.2f %.3f\n", (long long)v.tn, v.hand, v.typ, v.styrka, v.langd);
	}
	fprintf(logg, "vibrationer=%d grans_dold=%d bilder_sparade=%d\n", (int)vibbar.size(), grans == XR_BOUNDARY_VISIBILITY_SUPPRESSED_META, foto);
	fflush(logg);
}

DWORD WINAPI vaktmastare(void *) { // det som händer när ingen bild ritas: headsetet tas på igen, och till sist stängs appen
	XrTime forra = nu();
	while (!slutat) {
		Sleep(20);
		XrTime n = nu();
		std::lock_guard<std::mutex> l(las);
		if (n - forra > 1'500'000'000) { // datorn pausade provet: låt manuset fortsätta där det var
			skriv("provet pausades %.1f s", (n - forra) * 1e-9);
			for (std::atomic<int64_t> *k : { &start, &fokus }) {
				if (*k) {
					*k += n - forra;
				}
			}
		}
		forra = n;
		double t = sek(n);
		if (avtagen && n > avtagen && !kor) {
			avtagen = 0;
			skriv("headsetet tas på igen");
			byt(XR_SESSION_STATE_READY);
		}
		bool fast = !start && fokus && nu() - fokus > 90'000'000'000;
		if (t > SLUT || fast || sluta_nu) {
			slutat = true;
			skriv(fast ? "FEL: ingen bild på 90 sekunder" : "slut, fönstret stängs");
			if (HWND w = WindowFromDC(dc)) {
				PostMessageW(w, WM_CLOSE, 0, 0);
			}
		}
	}
	return 0;
}

struct Funk {
	const char *namn;
	void *f;
};
XrResult XRAPI_CALL getInstanceProcAddr(XrInstance, const char *namn, PFN_xrVoidFunction *ut) {
	static const Funk F[] = {
		{ "xrGetInstanceProcAddr", (void *)getInstanceProcAddr },
		{ "xrEnumerateInstanceExtensionProperties", (void *)enumerateInstanceExtensionProperties },
		{ "xrCreateInstance", (void *)createInstance },
		{ "xrDestroyInstance", (void *)destroyInstance },
		{ "xrGetInstanceProperties", (void *)getInstanceProperties },
		{ "xrResultToString", (void *)resultToString },
		{ "xrStructureTypeToString", (void *)structureTypeToString },
		{ "xrPollEvent", (void *)pollEvent },
		{ "xrGetSystem", (void *)getSystem },
		{ "xrGetSystemProperties", (void *)getSystemProperties },
		{ "xrEnumerateViewConfigurations", (void *)enumerateViewConfigurations },
		{ "xrGetViewConfigurationProperties", (void *)getViewConfigurationProperties },
		{ "xrEnumerateViewConfigurationViews", (void *)enumerateViewConfigurationViews },
		{ "xrEnumerateEnvironmentBlendModes", (void *)enumerateEnvironmentBlendModes },
		{ "xrGetOpenGLGraphicsRequirementsKHR", (void *)getOpenGLGraphicsRequirementsKHR },
		{ "xrCreateSession", (void *)createSession },
		{ "xrDestroySession", (void *)destroySession },
		{ "xrBeginSession", (void *)beginSession },
		{ "xrEndSession", (void *)endSession },
		{ "xrRequestExitSession", (void *)requestExitSession },
		{ "xrEnumerateReferenceSpaces", (void *)enumerateReferenceSpaces },
		{ "xrCreateReferenceSpace", (void *)createReferenceSpace },
		{ "xrGetReferenceSpaceBoundsRect", (void *)getReferenceSpaceBoundsRect },
		{ "xrCreateActionSpace", (void *)createActionSpace },
		{ "xrDestroySpace", (void *)destroySpace },
		{ "xrLocateSpace", (void *)locateSpace },
		{ "xrLocateSpaces", (void *)locateSpaces },
		{ "xrLocateViews", (void *)locateViews },
		{ "xrEnumerateSwapchainFormats", (void *)enumerateSwapchainFormats },
		{ "xrCreateSwapchain", (void *)createSwapchain },
		{ "xrDestroySwapchain", (void *)destroySwapchain },
		{ "xrEnumerateSwapchainImages", (void *)enumerateSwapchainImages },
		{ "xrAcquireSwapchainImage", (void *)acquireSwapchainImage },
		{ "xrWaitSwapchainImage", (void *)waitSwapchainImage },
		{ "xrReleaseSwapchainImage", (void *)releaseSwapchainImage },
		{ "xrWaitFrame", (void *)waitFrame },
		{ "xrBeginFrame", (void *)beginFrame },
		{ "xrEndFrame", (void *)endFrame },
		{ "xrStringToPath", (void *)stringToPath },
		{ "xrPathToString", (void *)pathToString },
		{ "xrCreateActionSet", (void *)createActionSet },
		{ "xrDestroyActionSet", (void *)destroyActionSet },
		{ "xrCreateAction", (void *)createAction },
		{ "xrDestroyAction", (void *)destroyAction },
		{ "xrSuggestInteractionProfileBindings", (void *)suggestInteractionProfileBindings },
		{ "xrAttachSessionActionSets", (void *)attachSessionActionSets },
		{ "xrGetCurrentInteractionProfile", (void *)getCurrentInteractionProfile },
		{ "xrSyncActions", (void *)syncActions },
		{ "xrGetActionStateBoolean", (void *)getActionStateBoolean },
		{ "xrGetActionStateFloat", (void *)getActionStateFloat },
		{ "xrGetActionStateVector2f", (void *)getActionStateVector2f },
		{ "xrGetActionStatePose", (void *)getActionStatePose },
		{ "xrEnumerateBoundSourcesForAction", (void *)enumerateBoundSourcesForAction },
		{ "xrGetInputSourceLocalizedName", (void *)getInputSourceLocalizedName },
		{ "xrApplyHapticFeedback", (void *)applyHapticFeedback },
		{ "xrStopHapticFeedback", (void *)stopHapticFeedback },
		{ "xrConvertWin32PerformanceCounterToTimeKHR", (void *)convertQpc },
		{ "xrConvertTimeToWin32PerformanceCounterKHR", (void *)convertTimeQpc },
		{ "xrEnumerateDisplayRefreshRatesFB", (void *)enumerateRates },
		{ "xrGetDisplayRefreshRateFB", (void *)getRate },
		{ "xrRequestDisplayRefreshRateFB", (void *)requestRate },
		{ "xrGetDeviceSampleRateFB", (void *)pcmRate },
		{ "xrCreateHandTrackerEXT", (void *)createHandTracker },
		{ "xrDestroyHandTrackerEXT", (void *)destroyHandTracker },
		{ "xrLocateHandJointsEXT", (void *)locateHandJoints },
		{ "xrCreatePassthroughFB", (void *)createPassthrough },
		{ "xrDestroyPassthroughFB", (void *)passthroughOk },
		{ "xrPassthroughStartFB", (void *)passthroughStart },
		{ "xrPassthroughPauseFB", (void *)passthroughPause },
		{ "xrCreatePassthroughLayerFB", (void *)createLayer },
		{ "xrDestroyPassthroughLayerFB", (void *)layerOk },
		{ "xrPassthroughLayerPauseFB", (void *)layerOk },
		{ "xrPassthroughLayerResumeFB", (void *)layerOk },
		{ "xrPassthroughLayerSetStyleFB", (void *)layerStyle },
		{ "xrCreateGeometryInstanceFB", (void *)geometry },
		{ "xrDestroyGeometryInstanceFB", (void *)geometryBort },
		{ "xrGeometryInstanceSetTransformFB", (void *)geometryLage },
		{ "xrRequestBoundaryVisibilityMETA", (void *)requestBoundary },
	};
	for (const Funk &f : F) {
		if (!strcmp(f.namn, namn)) {
			*ut = (PFN_xrVoidFunction)f.f;
			return XR_SUCCESS;
		}
	}
	*ut = nullptr;
	return XR_ERROR_FUNCTION_UNSUPPORTED;
}
} // namespace

extern "C" __declspec(dllexport) XrResult XRAPI_CALL xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo *in, XrNegotiateRuntimeRequest *ut) {
	(void)in;
	ut->runtimeInterfaceVersion = XR_CURRENT_LOADER_RUNTIME_VERSION;
	ut->runtimeApiVersion = XR_CURRENT_API_VERSION;
	ut->getInstanceProcAddr = getInstanceProcAddr;
	static bool startad = false;
	if (!startad) {
		startad = true;
		CloseHandle(CreateThread(nullptr, 0, vaktmastare, nullptr, 0, nullptr));
	}
	return XR_SUCCESS;
}
