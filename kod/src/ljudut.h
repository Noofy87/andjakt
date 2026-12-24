// Andjakt – ljudutgången. AAudio direkt mot ljudhårdvaran (kortast möjliga väg på Quest).
#pragma once
#include "ljud.h"

namespace jakt {

struct LjudStatus {
	bool igang = false;
	bool exklusiv = false; // egen ljudväg förbi systemets mixer
	bool mmap = false; // direktminne mot ljudkretsen
	int hz = 0, burst = 0, buffert = 0, avbrott = 0, omstarter = 0;
	float fordrojning_ms = -1; // mätt: från att en ram skrivs till att den hörs
	float last = 0, last_max = 0; // ljudtrådens belastning 0..1
	int fel = 0;
};

class LjudUt {
public:
	explicit LjudUt(Ljud &l) : ljud(l) {}
	~LjudUt() { stoppa(); }
	bool starta(bool snabbast); // snabbast = börja med minsta möjliga buffert
	void stoppa();
	void vaka(); // anropas då och då från spelets tråd: startar om efter avbrott
	LjudStatus status() const;

private:
	Ljud &ljud;
	void *strom = nullptr;
	bool snabbast = false;
	std::atomic<bool> trasig{ false };
	std::atomic<float> matt_ms{ -1 };
	int omstarter = 0;
	int senaste_fel = 0;
	int64_t nasta_matning = 0;
	int forra_avbrott = 0;
	int bursts = 2, golv = 1; // buffertens längd nu, och det kortaste som visat sig hålla
	int64_t lugnt_sedan = 0, krympt = 0;

	bool oppna(bool exklusiv);
	friend struct LjudUtKrok;
};

} // namespace jakt
