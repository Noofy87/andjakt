#include "xr.h"
#include <godot_cpp/core/class_db.hpp>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#else
#include <time.h>
#include <unistd.h>
#endif

using namespace godot;

namespace jakt {

static JaktXR *s_jag = nullptr;
JaktXR *JaktXR::jag() { return s_jag; }

JaktXR::JaktXR() { s_jag = this; }
JaktXR::~JaktXR() {
	stoppa();
	if (s_jag == this) {
		s_jag = nullptr;
	}
}

// Tilläggen är önskemål. Saknas ett väljer koden en enklare väg i stället för att vägra starta.
Dictionary JaktXR::_get_requested_extensions(uint64_t) {
	Dictionary d;
#ifdef _WIN32
	d["XR_KHR_win32_convert_performance_counter_time"] = (uint64_t)&har_qpc;
#else
	d["XR_KHR_convert_timespec_time"] = (uint64_t)&har_timespec;
	d["XR_KHR_android_thread_settings"] = (uint64_t)&har_trad;
#endif
	d["XR_FB_haptic_pcm"] = (uint64_t)&har_pcm;
	d["XR_EXT_haptic_parametric"] = (uint64_t)&har_param;
	d["XR_META_touch_controller_plus"] = (uint64_t)&har_plus;
	return d;
}

void JaktXR::_on_instance_created(uint64_t p) {
	inst = (XrInstance)p;
	Ref<OpenXRAPIExtension> api = get_openxr_api();
	if (api.is_null()) {
		return;
	}
	auto ta = [&](const char *namn, auto &f) {
		f = reinterpret_cast<std::decay_t<decltype(f)>>(api->get_instance_proc_addr(namn));
		return f != nullptr;
	};
	bool ok = true;
	ok &= ta("xrLocateSpace", f_locate);
	ok &= ta("xrCreateActionSpace", f_aspace);
	ok &= ta("xrCreateReferenceSpace", f_rspace);
	ok &= ta("xrDestroySpace", f_dspace);
	ok &= ta("xrGetActionStateFloat", f_float);
	ok &= ta("xrApplyHapticFeedback", f_vib);
	ok &= ta("xrStringToPath", f_path);
	if (!ok) {
		logga("XR: grundfunktioner saknas");
		inst = XR_NULL_HANDLE;
		return;
	}
	if (har_pcm) {
		ta("xrGetDeviceSampleRateFB", f_rate);
	}
#ifdef _WIN32
	if (har_qpc) {
		ta("xrConvertWin32PerformanceCounterToTimeKHR", f_tid);
	}
#else
	if (har_timespec) {
		ta("xrConvertTimespecTimeToTimeKHR", f_tid);
	}
	if (har_trad) {
		ta("xrSetAndroidApplicationThreadKHR", f_trad);
	}
#endif
	f_path(inst, "/user/hand/left", &vag[0]);
	f_path(inst, "/user/hand/right", &vag[1]);
}

void JaktXR::_on_instance_destroyed() {
	stoppa();
	inst = XR_NULL_HANDLE;
}

void JaktXR::_on_session_created(uint64_t p) { ses = (XrSession)p; }

void JaktXR::_on_session_destroyed() {
	stoppa();
	riv_rum();
	ses = XR_NULL_HANDLE;
	lage_nu = 0;
}

void JaktXR::tillstand(int n) {
	lage_nu = n;
	if (n == 0) {
		stoppa();
	}
}

bool JaktXR::skapa_rum() {
	if (rum_klara) {
		return true;
	}
	if (!inst || !ses) {
		return false;
	}
	Ref<OpenXRAPIExtension> api = get_openxr_api();
	if (api.is_null()) {
		return false;
	}
	auto handling = [&](const char *namn) {
		RID r = api->find_action(namn, RID());
		return r.is_valid() ? (XrAction)api->action_get_handle(r) : (XrAction)XR_NULL_HANDLE;
	};
	a_grepp = handling("grip_pose");
	a_sikte = handling("aim_pose");
	a_avt = handling("trigger");
	a_kram = handling("grip");
	a_vib = handling("haptic");
	if (!a_grepp || !a_sikte) {
		logga("XR: hittar inte handkontrollernas lägen");
		return false;
	}
	XrPosef noll{ { 0, 0, 0, 1 }, { 0, 0, 0 } };
	// Eget rum för vapentråden, så att Godot fritt kan byta sitt.
	XrReferenceSpaceCreateInfo ri{ XR_TYPE_REFERENCE_SPACE_CREATE_INFO, nullptr, XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR, noll };
	XrResult r = f_rspace(ses, &ri, &bas);
	if (XR_FAILED(r)) {
		ri.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
		r = f_rspace(ses, &ri, &bas);
	}
	if (XR_FAILED(r)) {
		logga("XR: kunde inte skapa rummet (%d)", (int)r);
		return false;
	}
	for (int h = 0; h < 2; h++) {
		XrActionSpaceCreateInfo ai{ XR_TYPE_ACTION_SPACE_CREATE_INFO, nullptr, a_grepp, vag[h], noll };
		XrResult r1 = f_aspace(ses, &ai, &grepp[h]);
		ai.action = a_sikte;
		XrResult r2 = f_aspace(ses, &ai, &sikte[h]);
		if (XR_FAILED(r1) || XR_FAILED(r2)) {
			logga("XR: kunde inte följa hand %d (%d, %d)", h, (int)r1, (int)r2);
			riv_rum();
			return false;
		}
	}
	rum_klara = true;
	return true;
}

void JaktXR::riv_rum() {
	auto bort = [&](XrSpace &s) {
		if (s && f_dspace) {
			f_dspace(s);
		}
		s = XR_NULL_HANDLE;
	};
	for (int h = 0; h < 2; h++) {
		bort(grepp[h]);
		bort(sikte[h]);
	}
	bort(bas);
	rum_klara = false;
}

void JaktXR::koppla(Karna *k) {
	stoppa();
	karna.store(k);
	if (k) {
		k->satt_haptik(vibb, this);
	}
}

void JaktXR::starta() {
	if (kor.load() || !karna.load() || !skapa_rum()) {
		return;
	}
	kor.store(true);
	trad = std::thread(&JaktXR::vapentrad, this);
	logga("XR: vapentråden startad");
}

void JaktXR::stoppa() {
	kor.store(false);
	vack.notify_all();
	if (trad.joinable()) {
		trad.join();
	}
}

int64_t JaktXR::visningstid() {
	Ref<OpenXRAPIExtension> api = get_openxr_api();
	return api.is_valid() ? api->get_predicted_display_time() : 0;
}

void JaktXR::_on_process() {
	if (!ses) {
		return;
	}
	int64_t nu = nu_ns();
	if (f_tid && nu > nasta_tid) { // knyt ihop headsetets klocka med vår
		XrTime xt = 0;
		XrResult r;
#ifdef _WIN32
		LARGE_INTEGER q;
		QueryPerformanceCounter(&q);
		nu = nu_ns();
		r = f_tid(inst, &q, &xt);
#else
		timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts);
		nu = (int64_t)ts.tv_sec * 1000000000ll + ts.tv_nsec;
		r = f_tid(inst, &ts, &xt);
#endif
		if (XR_SUCCEEDED(r)) {
			tidsskillnad.store(xt - nu);
			har_tid.store(true);
		}
		nasta_tid = nu + (har_tid.load() ? 1000 : 50) * MS;
	} else if (!f_tid && lage_nu > 0) { // utan tillägget: räkna från bildens visningstid
		int64_t vt = visningstid();
		if (vt > 0) {
			tidsskillnad.store(vt - nu - 25 * MS);
			har_tid.store(true);
		}
	}
	if (lage_nu > 0 && !kor.load() && har_tid.load()) {
		starta();
	}
	if (f_rate && a_vib && rum_klara && nu > nasta_rate) {
		for (int h = 0; h < 2; h++) {
			XrHapticActionInfo hi{ XR_TYPE_HAPTIC_ACTION_INFO, nullptr, a_vib, vag[h] };
			XrDevicePcmSampleRateGetInfoFB gi{ XR_TYPE_DEVICE_PCM_SAMPLE_RATE_GET_INFO_FB, nullptr, 0 };
			pcm_hz[h].store(XR_SUCCEEDED(f_rate(ses, &hi, &gi)) ? gi.sampleRate : 0.f);
		}
		nasta_rate = nu + 3000 * MS;
	}
}

// Avtryckaren. Headsetet säger själv när värdet ändrades, så tiden stämmer även om bilden är sen.
void JaktXR::_on_sync_actions() {
	Karna *k = karna.load();
	if (!rum_klara || !k) {
		return;
	}
	const int64_t nu = nu_ns();
	const int vh = k->vapen.installning().hand & 1;
	for (int h = 0; h < 2; h++) {
		XrActionStateGetInfo gi{ XR_TYPE_ACTION_STATE_GET_INFO, nullptr, a_avt, vag[h] };
		XrActionStateFloat st{ XR_TYPE_ACTION_STATE_FLOAT };
		float v = 0;
		int64_t t = nu;
		if (a_avt && XR_SUCCEEDED(f_float(ses, &gi, &st)) && st.isActive) {
			v = st.currentState;
			const int64_t andrad = st.lastChangeTime - tidsskillnad.load();
			if (st.changedSinceLastSync && andrad > forra_prov && andrad <= nu + 2 * MS && nu - andrad < 40 * MS) {
				t = andrad;
			}
		}
		avt[h].store(v);
		if (h == vh) {
			ko_avt.lagg({ t, v, h });
			forra_prov = t;
		}
		gi.action = a_kram;
		st = { XR_TYPE_ACTION_STATE_FLOAT };
		kram[h].store(a_kram && XR_SUCCEEDED(f_float(ses, &gi, &st)) && st.isActive ? st.currentState : 0.f);
	}
	vack.notify_one();
}

// ---------------------------------------------------------------- händernas läge

static inline V3 till(const XrVector3f &v) { return { v.x, v.y, v.z }; }
static inline Kv till(const XrQuaternionf &q) { return { q.x, q.y, q.z, q.w }; }

bool JaktXR::las_hand(int h, XrTime t, HandIn &ut) const {
	XrSpaceVelocity vel{ XR_TYPE_SPACE_VELOCITY };
	XrSpaceLocation g{ XR_TYPE_SPACE_LOCATION, &vel }, s{ XR_TYPE_SPACE_LOCATION };
	const XrSpaceLocationFlags kravs = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
	ut.ok = false;
	if (XR_FAILED(f_locate(grepp[h], bas, t, &g)) || (g.locationFlags & kravs) != kravs) {
		return false;
	}
	if (XR_FAILED(f_locate(sikte[h], bas, t, &s)) || (s.locationFlags & kravs) != kravs) {
		return false;
	}
	ut.p = till(g.pose.position);
	ut.q = till(s.pose.orientation);
	ut.v = vel.velocityFlags & XR_SPACE_VELOCITY_LINEAR_VALID_BIT ? till(vel.linearVelocity) : V3{};
	ut.w = vel.velocityFlags & XR_SPACE_VELOCITY_ANGULAR_VALID_BIT ? till(vel.angularVelocity) : V3{};
	ut.kram = kram[h].load(std::memory_order_relaxed);
	ut.ok = true;
	return true;
}

bool JaktXR::hander(int64_t t, HandIn ut[2]) {
	ut[0].ok = ut[1].ok = false;
	if (!rum_klara || t <= 0) {
		return false;
	}
	las_hand(0, t, ut[0]);
	las_hand(1, t, ut[1]);
	return ut[0].ok || ut[1].ok;
}

void JaktXR::las(int64_t lokal_tid, HandIn ut[2]) const {
	const XrTime xt = lokal_tid + tidsskillnad.load(std::memory_order_relaxed);
	las_hand(0, xt, ut[0]);
	las_hand(1, xt, ut[1]);
}

// Handen vid en tidpunkt som redan passerat. Headsetet lovar bara 50 ms bakåt. Har bilden hackat längre än så används
// de lägen som handtråden själv sparat.
void JaktXR::las_da(int64_t tid, int64_t nu, HandIn ut[2]) const {
	if (nu - tid > 45 * MS) {
		for (int i = 1; i < HISTORIK; i++) {
			const Hist &b = hist[(hist_n - i) & (HISTORIK - 1)], &a = hist[(hist_n - i - 1) & (HISTORIK - 1)];
			if (!a.t || a.t > b.t) {
				break;
			}
			if (a.t <= tid && tid <= b.t) {
				const float u = (float)(tid - a.t) / (float)std::max<int64_t>(1, b.t - a.t);
				for (int h = 0; h < 2; h++) {
					ut[h] = b.in[h];
					if (a.in[h].ok && b.in[h].ok) {
						ut[h].p = bland(a.in[h].p, b.in[h].p, u);
						const Kv p = a.in[h].q, q = b.in[h].q; // två millisekunder isär, så en rak blandning räcker
						const float s = p.x * q.x + p.y * q.y + p.z * q.z + p.w * q.w < 0 ? -u : u;
						ut[h].q = kvnorm({ p.x * (1 - u) + q.x * s, p.y * (1 - u) + q.y * s, p.z * (1 - u) + q.z * s, p.w * (1 - u) + q.w * s });
					}
				}
				return;
			}
		}
	}
	las(tid, ut);
}

void JaktXR::vapentrad() {
	hist_n = 0;
	for (Hist &h : hist) {
		h.t = 0;
	}
	hoj_tradprioritet(1);
#ifndef _WIN32
	if (f_trad) {
		f_trad(ses, 2 /* XR_ANDROID_THREAD_TYPE_APPLICATION_WORKER_KHR */, (uint32_t)gettid());
	}
#else
	timeBeginPeriod(1);
#endif
	const int64_t period = 2 * MS;
	int64_t t0 = nu_ns(), forra = t0, varst = 0, upptagen = 0;
	int varv = 0;
	XrMatt m;
	Karna *k = karna.load();
	while (kor.load(std::memory_order_relaxed)) {
		{ // sov tills nästa avläsning, eller tills avtryckaren har lästs
			std::unique_lock<std::mutex> l(vantlas);
			if (!ko_avt.antal()) {
				vack.wait_for(l, std::chrono::nanoseconds(std::max<int64_t>(200000, forra + period - nu_ns())));
			}
		}
		int64_t nu = nu_ns();
		const float dt = klamp((nu - forra) * 1e-9f, 0.f, .05f);
		varst = std::max(varst, nu - forra);
		forra = nu;
		HandIn in[2];
		Prov q;
		while (ko_avt.ta(q)) {
			int64_t tid;
			if (k->vapen.avt.prov(q.t, q.v, tid)) {
				las_da(tid, nu_ns(), in);
				k->avfyra(in, tid, nu_ns(), false);
			}
			if (k->vapen.avt.ta_vagg() && k->vapen.lage().kvar > 0 && !k->vapen.installning().sakrad) {
				vibrera(q.hand, H_VAGG, 1.f);
			}
		}
		int64_t tid;
		if (k->vapen.avt.vanta(nu, tid)) {
			las(tid, in);
			k->avfyra(in, tid, nu_ns(), true);
		}
		las(nu, in);
		hist[hist_n & (HISTORIK - 1)] = { nu, { in[0], in[1] } };
		hist_n++;
		m.lage[0] = in[0].ok;
		m.lage[1] = in[1].ok;
		k->vapen.steg(in, nu, dt);
		upptagen += nu_ns() - nu;
		if (++varv >= 250) {
			const float sek = (nu - t0) * 1e-9f;
			m.hz = varv / std::max(sek, 1e-3f);
			m.varst_ms = varst * 1e-6f;
			m.steg_us = upptagen * 1e-3f / varv;
			m.haptik = pcm_hz[0].load() > 0 || pcm_hz[1].load() > 0 ? 3 : (har_param ? 2 : 1);
			m.haptik_hz = std::max(pcm_hz[0].load(), pcm_hz[1].load());
			m.session = lage_nu;
			t0 = nu;
			varst = upptagen = 0;
			varv = 0;
		}
		mv.satt(m);
	}
#ifdef _WIN32
	timeEndPeriod(1);
#endif
}

// ---------------------------------------------------------------- vibration

void JaktXR::vibb(void *d, int hand, int typ, float kraft) { ((JaktXR *)d)->vibrera(hand, typ, kraft); }

namespace {
struct Kansla { // hur det känns i handen
	float f0, f1, sek, klick, niva, fall; // tonhöjd i början och slutet, längd, anslag, styrka, hur fort det dör ut
};
const Kansla KANSLA[H_ANTAL] = {
	{ 165, 62, .085f, 1.f, 1.f, 2.4f }, // pistol: hård smäll
	{ 135, 48, .150f, 1.f, 1.f, 1.9f }, // hagelgevär: tungt och långt
	{ 120, 50, .120f, .8f, .85f, 2.1f }, // samma skott i främre handen
	{ 260, 250, .006f, .5f, .16f, 1.f }, // avtryckarens vägg
	{ 290, 260, .010f, 1.f, .45f, 2.f }, // klick: tomt
	{ 170, 110, .034f, 1.f, .70f, 2.6f }, // vapnet bryts
	{ 240, 200, .014f, .9f, .42f, 2.4f }, // patronen glider i
	{ 200, 90, .042f, 1.f, .95f, 3.0f }, // vapnet slår igen
	{ 220, 180, .030f, .4f, .35f, 1.6f }, // träff
	{ 70, 58, .060f, 0.f, .20f, .6f }, // hundens päls
	{ 250, 220, .012f, .8f, .40f, 2.f }, // knapp
};
} // namespace

void JaktXR::vibrera(int h, int typ, float kraft) {
	const float niva = haptik_niva.load(std::memory_order_relaxed);
	h &= 1;
	if (niva <= .01f || !a_vib || !ses || !f_vib || typ < 0 || typ >= H_ANTAL) {
		return;
	}
	const Kansla q = KANSLA[typ];
	const float a = klamp(q.niva * niva * kraft, 0.f, 1.f), sek = q.sek;
	XrHapticActionInfo hi{ XR_TYPE_HAPTIC_ACTION_INFO, nullptr, a_vib, vag[h] };
	const float hz = pcm_hz[h].load(std::memory_order_relaxed);
	if (har_pcm && hz >= 300) { // egen vågform direkt till motorn i handkontrollen
		float buf[640];
		uint32_t n = (uint32_t)klamp(sek * hz, 8.f, 640.f), anv = 0;
		float fas = 0;
		for (uint32_t i = 0; i < n; i++) {
			const float t = i / hz, u = (float)i / n;
			fas += bland(q.f0, q.f1, std::sqrt(u)) / hz;
			const float env = std::exp(-q.fall * u) * (1.f - u * u);
			float v = std::cos(2 * PI * fas) * env;
			v = v * 1.35f / (1.f + .35f * std::fabs(v)); // lite fylligare
			v += q.klick * std::exp(-t * 700.f) * .9f;
			buf[i] = klamp(v * a, -1.f, 1.f);
		}
		XrHapticPcmVibrationFB v{ XR_TYPE_HAPTIC_PCM_VIBRATION_FB, nullptr, n, buf, hz, XR_FALSE, &anv };
		if (XR_SUCCEEDED(f_vib(ses, &hi, (const XrHapticBaseHeader *)&v))) {
			return;
		}
	}
	if (har_param) {
		const XrDuration d = (XrDuration)(sek * 1e9f);
		XrHapticParametricPointEXT am[3] = { { 0, a }, { d / 3, a * .5f }, { d, 0.f } };
		XrHapticParametricTransientEXT tr[1] = { { 0, a, klamp((q.f0 - 100.f) / 200.f, 0.f, 1.f) } };
		XrHapticParametricVibrationEXT v{ XR_TYPE_HAPTIC_PARAMETRIC_VIBRATION_EXT };
		v.amplitudePointCount = 3;
		v.amplitudePoints = am;
		v.transientCount = q.klick > .5f ? 1 : 0;
		v.transients = tr;
		v.minFrequencyHz = XR_FREQUENCY_UNSPECIFIED;
		v.maxFrequencyHz = XR_FREQUENCY_UNSPECIFIED;
		v.streamFrameType = XR_HAPTIC_PARAMETRIC_STREAM_FRAME_TYPE_NONE_EXT;
		if (XR_SUCCEEDED(f_vib(ses, &hi, (const XrHapticBaseHeader *)&v))) {
			return;
		}
	}
	XrHapticVibration v{ XR_TYPE_HAPTIC_VIBRATION, nullptr, (XrDuration)(std::max(sek, .010f) * 1e9f), XR_FREQUENCY_UNSPECIFIED, a };
	f_vib(ses, &hi, (const XrHapticBaseHeader *)&v);
}

} // namespace jakt
