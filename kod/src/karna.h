// Vingslag – kärnan: knyter ihop ljud, vapen och värld. Vet inget om Godot eller OpenXR.
#pragma once
#include "ljud.h"
#include "ljudut.h"
#include "varld.h"
#include <memory>

namespace jakt {

enum HTyp : int32_t { H_PISTOL, H_HAGEL, H_HAGEL_FRAM, H_VAGG, H_KLICK, H_OPPEN, H_PATRON, H_STANGD, H_TRAFF, H_PALS, H_KNACK, H_ANTAL };
typedef void (*HaptikFn)(void *data, int hand, int typ, float kraft);

struct Matning { // från avtryckaren till ljudet, uppmätt för varje skott
	int64_t t = 0; // brytpunkten
	float upptackt_ms = 0; // tills vi såg det
	float ljud_ms = 0; // tills första ramen hördes
};

class Karna {
public:
	Ljud ljud;
	LjudUt ut{ ljud };
	Vapen vapen;
	Varld varld;

	int16_t skottljud[V_ANTAL][4] = {};
	int16_t ekoljud[V_ANTAL] = { -1, -1, -1, -1, -1 }; // -1 = inget
	int skottljud_antal[V_ANTAL] = {}; // 0 = inga än
	float skottniva = 1.f, ekoniva = 1.f;

	void satt_haptik(HaptikFn f, void *d) {
		haptik_d = d;
		haptik = f;
	}
	void vibrera(int hand, int typ, float kraft) {
		if (haptik) {
			haptik(haptik_d, hand, typ, kraft);
		}
	}

	// Vapentråden: allt som ska ske i samma ögonblick som skottet.
	bool avfyra(const HandIn in[2], int64_t t, int64_t nu, bool forutsagt);
	// Spelets tråd: räkna ihop mätningarna. Ger medel över de senaste skotten.
	bool matning(Matning &medel, int &antal);

private:
	HaptikFn haptik = nullptr;
	void *haptik_d = nullptr;
	Slump sl;
	struct Vantar {
		int32_t nr;
		int64_t t, sedd;
	};
	Ko<Vantar, 64> ko_matt;
	std::vector<Vantar> vantar;
	std::vector<Matning> matta;
};

} // namespace jakt
