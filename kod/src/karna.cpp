#include "karna.h"

namespace jakt {

bool Karna::avfyra(const HandIn in[2], int64_t t, int64_t nu, bool forutsagt) {
	Skott s;
	if (!vapen.avfyra(in, t, nu, forutsagt, s)) {
		return false;
	}
	const int typ = s.typ > 0 && s.typ < V_ANTAL ? s.typ : V_PISTOL;
	const VapenMatt &m = vapenmatt(typ);
	if (skottljud_antal[typ] > 0) {
		Kommando k;
		k.typ = K_SPELA;
		k.buss = B_VAPEN;
		k.klipp = skottljud[typ][s.nr % skottljud_antal[typ]];
		k.gain = skottniva * (.95f + .05f * sl.f());
		k.takt = 1.f + .018f * sl.pm();
		k.marke = (uint32_t)s.nr;
		ljud.fran_skott(k);
		if (ekoljud[typ] >= 0) { // skogen svarar: samma skott, men bara studsarna
			Kommando e;
			e.klipp = ekoljud[typ];
			e.buss = B_VAPEN;
			e.flaggor = KF_RUM | KF_EKO | KF_BARAEKO;
			e.gain = ekoniva;
			e.pos = s.mynning;
			e.nara = 3.f;
			ljud.fran_skott(e);
		}
	}
	const VapenPar p = vapen.installning();
	const float kraft = m.automat ? .82f : 1.f;
	vibrera(p.hand, m.tva ? H_HAGEL : H_PISTOL, kraft);
	if (m.tva && vapen.lage().framgrepp) {
		vibrera(1 - p.hand, H_HAGEL_FRAM, kraft);
	}
	ko_matt.lagg({ s.nr, s.t, nu });
	return true;
}

bool Karna::matning(Matning &medel, int &antal) {
	Vantar v;
	while (ko_matt.ta(v)) {
		vantar.push_back(v);
		if (vantar.size() > 16) {
			vantar.erase(vantar.begin());
		}
	}
	Marke m;
	while (ljud.ta_marke(m)) {
		for (size_t i = 0; i < vantar.size(); i++) {
			if ((uint32_t)vantar[i].nr == m.marke) {
				Matning q;
				q.t = vantar[i].t;
				q.upptackt_ms = (vantar[i].sedd - vantar[i].t) * 1e-6f;
				q.ljud_ms = (m.ns - vantar[i].t) * 1e-6f;
				vantar.erase(vantar.begin() + (long)i);
				if (q.ljud_ms > -50 && q.ljud_ms < 1000) {
					matta.push_back(q);
					if (matta.size() > 40) {
						matta.erase(matta.begin());
					}
				}
				break;
			}
		}
	}
	antal = (int)matta.size();
	medel = Matning();
	for (const Matning &q : matta) {
		medel.upptackt_ms += q.upptackt_ms / antal;
		medel.ljud_ms += q.ljud_ms / antal;
	}
	return antal > 0;
}

} // namespace jakt
