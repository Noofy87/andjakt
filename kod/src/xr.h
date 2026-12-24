// Vingslag – vapentråden mot headsetet.
//
// Bilden ritas 90 gånger i sekunden, men händerna läses av 500 gånger i sekunden i en egen tråd. Avtryckaren läses en gång
// per bild (så fungerar OpenXR), men tråden räknar ut exakt när brytpunkten passerades och frågar headsetet var vapnet var
// just då. Skottet, ljudet och vibrationen väntar därför aldrig på nästa bild, och snabba svep ger rätt träffpunkt.
#pragma once
#include "karna.h"
#include <condition_variable>
#include <godot_cpp/classes/open_xr_extension_wrapper.hpp>
#include <godot_cpp/classes/open_xrapi_extension.hpp>
#include <mutex>
#include <openxr/openxr.h>
#include <thread>

namespace jakt {

struct XrMatt { // mätvärden från vapentråden
	float hz = 0, varst_ms = 0, steg_us = 0;
	int32_t haptik = 0; // 0 ingen, 1 enkel, 2 parametrisk, 3 vågform
	float haptik_hz = 0;
	int32_t lage[2] = { 0, 0 }; // 0 = syns inte, 1 = följs
	int32_t session = 0;
};

class JaktXR : public godot::OpenXRExtensionWrapper {
	GDCLASS(JaktXR, godot::OpenXRExtensionWrapper)

public:
	JaktXR();
	~JaktXR();
	static JaktXR *jag();

	// Från spelets tråd
	void koppla(Karna *k); // nullptr = koppla ur
	void satt_haptik(float niva) { haptik_niva.store(niva); }
	bool hander(int64_t xr_tid, HandIn ut[2]); // var händerna är vid en viss tidpunkt
	int64_t visningstid(); // när nästa bild visas, headsetets klocka
	int64_t lokal(int64_t xr_tid) const { return xr_tid - tidsskillnad.load(); }
	XrMatt matt() const { return mv.hamta(); }
	bool igang() const { return kor.load(); }
	float avtryckare(int h) const { return avt[h & 1].load(); }
	void vibrera(int hand, int typ, float kraft);

	// Från Godot
	godot::Dictionary _get_requested_extensions(uint64_t p_xr_version) override;
	void _on_instance_created(uint64_t p_instance) override;
	void _on_instance_destroyed() override;
	void _on_session_created(uint64_t p_session) override;
	void _on_session_destroyed() override;
	void _on_process() override;
	void _on_sync_actions() override;
	void _on_state_synchronized() override { tillstand(1); }
	void _on_state_visible() override { tillstand(2); }
	void _on_state_focused() override { tillstand(3); }
	void _on_state_stopping() override { tillstand(0); }
	void _on_state_loss_pending() override { tillstand(0); }
	void _on_state_exiting() override { tillstand(0); }

protected:
	static void _bind_methods() {}

private:
	bool har_timespec = false, har_qpc = false, har_pcm = false, har_param = false, har_trad = false, har_plus = false;

	XrInstance inst = XR_NULL_HANDLE;
	XrSession ses = XR_NULL_HANDLE;
	XrPath vag[2] = {};
	XrSpace bas = XR_NULL_HANDLE, grepp[2] = {}, sikte[2] = {};
	XrAction a_grepp = XR_NULL_HANDLE, a_sikte = XR_NULL_HANDLE, a_avt = XR_NULL_HANDLE, a_kram = XR_NULL_HANDLE, a_vib = XR_NULL_HANDLE;

	PFN_xrLocateSpace f_locate = nullptr;
	PFN_xrCreateActionSpace f_aspace = nullptr;
	PFN_xrCreateReferenceSpace f_rspace = nullptr;
	PFN_xrDestroySpace f_dspace = nullptr;
	PFN_xrGetActionStateFloat f_float = nullptr;
	PFN_xrApplyHapticFeedback f_vib = nullptr;
	PFN_xrStringToPath f_path = nullptr;
	PFN_xrGetDeviceSampleRateFB f_rate = nullptr;
	XrResult(XRAPI_PTR *f_tid)(XrInstance, const void *, XrTime *) = nullptr;
	XrResult(XRAPI_PTR *f_trad)(XrSession, int32_t, uint32_t) = nullptr;

	std::atomic<int64_t> tidsskillnad{ 0 }; // XrTime minus vår klocka
	std::atomic<bool> har_tid{ false };
	int64_t nasta_tid = 0;

	std::atomic<Karna *> karna{ nullptr };
	std::atomic<bool> kor{ false };
	std::thread trad;
	int lage_nu = 0;
	bool rum_klara = false;

	Delad<XrMatt> mv;
	std::atomic<float> haptik_niva{ 1.f }, avt[2] = { { 0 }, { 0 } }, kram[2] = { { 0 }, { 0 } };
	std::atomic<float> pcm_hz[2] = { { 0 }, { 0 } };
	int64_t nasta_rate = 0;

	struct Prov { // en avläsning av avtryckaren
		int64_t t;
		float v;
		int32_t hand;
	};
	Ko<Prov, 64> ko_avt;
	int64_t forra_prov = 0;
	std::mutex vantlas;
	std::condition_variable vack;
	struct Hist { // händerna de senaste 250 ms, bara för handtråden
		int64_t t = 0;
		HandIn in[2];
	};
	static constexpr int HISTORIK = 128;
	Hist hist[HISTORIK];
	uint32_t hist_n = 0;

	void tillstand(int n);
	bool skapa_rum();
	void riv_rum();
	void starta();
	void stoppa();
	void vapentrad();
	void las_da(int64_t tid, int64_t nu, HandIn ut[2]) const;
	bool las_hand(int h, XrTime t, HandIn &ut) const;
	void las(int64_t lokal_tid, HandIn ut[2]) const;
	static void vibb(void *d, int hand, int typ, float kraft);
};

} // namespace jakt
