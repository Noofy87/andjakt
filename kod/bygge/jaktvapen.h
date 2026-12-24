// Vingslag – de tre klassiska jaktvapnen: bockbössan, sida vid sida och halvautomaten. Läses in av modeller.cpp.
//
// Allt ligger i vapnets koordinater (se kod/src/vapen.h): origo i handen, -z framåt, siktlinjen på höjden sikt_y.
#pragma once

struct Kant { // en sida av den nätskurna rutan: en punkt på den och vinkeln in mot rutan (0 bakåt, 90 grader uppåt)
	float z, y, v;
};
// Valnöt med en ruta nätskärning. Rutans tre sidor skickas som avstånd, så att shadern kan rita kanten skarpt.
static std::function<void(Horn &)> natskuret(Kant a, Kant b, Kant c) {
	return [=](Horn &h) {
		auto d = [&](const Kant &l) { return .5f + ((h.p.z - l.z) * std::cos(l.v * PI / 180) + (h.p.y - l.y) * std::sin(l.v * PI / 180)) / .10f; };
		satt(h, { d(a), d(b), d(c) }, M_RUTIG / 255.f);
	};
}
// Kolvar och framstockar: tvärsnittet är en rundad oval vars över- och underkant och bredd följer mjuka kurvor längs vapnet.
static std::function<float(V3)> stock(Rad upp, Rad ner, Rad bredd, float n, float kam = 0) { // kam: hur mycket smalare överkanten är
	auto radie = [=](V3 p, float &gx, float &gy) { // 1 på ytan
		const float o = upp(p.z), u = ner(p.z), h = std::max(.001f, (o - u) * .5f), v = (p.y - (o + u) * .5f) / h, w = bredd(p.z) * (1 - kam * mjuk(0.f, 1.f, v));
		const float a = std::fabs(p.x) / w, b = std::fabs(v), r = std::max(.02f, std::pow(std::pow(a, n) + std::pow(b, n), 1 / n));
		gx = std::pow(a / r, n - 1) / w, gy = std::pow(b / r, n - 1) / h;
		return r;
	};
	return [=](V3 p) {
		float gx, gy, a, b;
		const float r = radie(p, gx, gy), gz = (radie(p + V3{ 0, 0, .0008f }, a, b) - radie(p - V3{ 0, 0, .0008f }, a, b)) / .0016f;
		return std::max(r - 1, -.75f) / std::sqrt(gx * gx + gy * gy + gz * gz + 1.f);
	};
}
static void bit(Form &f, float z0, float z1, float k0, float k1) { // skär av rakt vid z0 (fram) och z1 (bak)
	f.op = O_SNITT;
	f.k = k0;
	f.fn([z0](V3 p) { return z0 - p.z; }, {}, 1e6f);
	f.k = k1;
	f.fn([z1](V3 p) { return p.z - z1; }, {}, 1e6f);
}
struct Rygg { // den lutande ryggen från låsets överkant ned till kolvhalsen
	V3 a, l, n;
	Rygg(float y0, float z0, float y1, float z1) :
			a{ 0, y0, z0 }, l(norm(V3{ 0, y1 - y0, z1 - z0 })), n{ 0, l.z, -l.y } {}
	void skar(Form &f, float k) const {
		const V3 a_ = a, n_ = n;
		f.op = O_SNITT;
		f.k = k;
		f.fn([a_, n_](V3 p) { return dot(p - a_, n_); }, {}, 1e6f);
	}
	Form spak(float s0) const { // låsspaken ligger längs ryggen, s0 meter ned så att den aldrig skymmer kornet
		auto pa = [&](float s, float upp, float x) { return a + l * (s0 + s) + n * upp + V3{ x, 0, 0 }; };
		Form f;
		f.k = .005f;
		f.klot(pa(-.0050f, .0004f, 0), { .0062f, .0030f, .0085f });
		f.kon(pa(-.0020f, .0008f, 0), pa(.0250f, .0024f, 0), .0046f, .0032f);
		f.kon(pa(.0250f, .0024f, 0), pa(.0350f, .0042f, .0022f), .0032f, .0034f);
		f.kon(pa(.0365f, .0048f, -.0026f), pa(.0365f, .0048f, .0064f), .0030f, .0026f);
		return f;
	}
};
static Form bygel(float z0, float y0, float r_z, float r_y, float r, int n = 11) { // varbygeln
	Form f;
	for (int i = 0; i < n; i++) {
		auto pt = [&](float a) { return V3{ 0, y0 - r_y * std::sin(a), z0 - r_z * std::cos(a) }; };
		const float a = -.2f + (PI + .2f) * i / n, b = -.2f + (PI + .2f) * (i + 1) / n;
		f.kon(pt(a), pt(b), r, r);
	}
	return f;
}
static Form avtryckaren(float z) {
	Form f;
	f.k = .003f;
	f.kon({ 0, -.0080f, z }, { 0, -.0240f, z - .0045f }, .0032f, .0028f);
	f.kon({ 0, -.0240f, z - .0045f }, { 0, -.0375f, z }, .0028f, .0021f);
	return f;
}
static void skena(Nat &p, float y, float z0, float z1, float b, int ben_antal, float djup) { // siktskenan: z0 bak, z1 fram
	Form f;
	const float L = (z0 - z1) * .5f;
	f.k = .0012f;
	f.lada({ 0, y, (z0 + z1) * .5f }, { b, .0014f, L }, .0005f);
	for (int i = 0; i < ben_antal; i++) {
		f.lada({ 0, y - djup * .5f - .0008f, z0 - .008f - i * (2 * L - .016f) / (ben_antal - 1) }, { b * .55f, djup * .5f, .0055f }, .0006f);
	}
	p.lagg(del(f, f, .0016f, 1500, .0001f, M_STAL, { .70f, .78f, .95f }, .0005f, .012f));
}
static void parla(Nat &p, float y, float z, float r, int mat, Farg f) { // siktpärlan, med fot
	Form k;
	k.klot({ 0, y, z }, r);
	p.lagg(del(k, k, r * .17f, 220, .00004f, mat, f, .0003f, .003f));
	Form fot;
	fot.cyl({ 0, y - r * 1.1f, z }, r * .36f, r * .36f, r * .9f, .0002f);
	fot.vrid(vr(X, PI / 2));
	p.lagg(del(fot, fot, .0005f, 80, .00005f, M_MASSING, { 1, 1, 1 }, .0003f, .003f));
}

static void jaktvapnen(std::ofstream &ut, std::function<void(int)> klar) {
	const Farg BLA{ .70f, .78f, .95f }, ETT{ 1, 1, 1 }, VAL{ .92f, .74f, .60f }, GUMMI{ .13f, .11f, .10f }, SVART{ .16f, .16f, .17f };

	std::printf("bockbössan\n");
	{ // ---------------- två pipor över varandra, blankt lås med gravyr
		const VapenMatt &v = vapenmatt(V_BOCK);
		Form f; // låset: högt och smalt
		f.k = .008f;
		f.lada({ 0, .0190f, -.0640f }, { .0205f, .0368f, .0205f }, .0062f);
		f.lada({ 0, -.0010f, -.1120f }, { .0202f, .0170f, .0370f }, .0060f);
		f.klot({ 0, -.0010f, -.1400f }, { .0200f, .0165f, .0150f });
		f.k = .014f;
		f.lada({ 0, .0170f, -.0400f }, { .0172f, .0345f, .0300f }, .0120f);
		const Rygg rygg(.0552f, -.0560f, .0200f, -.0120f);
		rygg.skar(f, .010f);
		f.op = O_MINUS;
		f.k = .0012f;
		f.lada({ 0, .0400f, -.1450f }, { .0152f, .0395f, .0596f }, .0010f); // piporna ligger mellan sidorna
		f.lada({ 0, .0660f, -.1450f }, { .0500f, .0420f, .0596f }, .0030f);
		const auto kolv = stock({ { { -.040f, .0250f }, { -.020f, .0205f }, { .008f, .0110f }, { .040f, .0005f }, { .065f, -.0035f }, { .090f, -.0046f }, { .140f, -.0080f }, { .220f, -.0130f }, { .312f, -.0180f } } },
				{ { { -.040f, -.0170f }, { -.018f, -.0215f }, { -.004f, -.0360f }, { .010f, -.0590f }, { .024f, -.0735f }, { .040f, -.0790f }, { .056f, -.0765f }, { .073f, -.0706f }, { .092f, -.0702f }, { .145f, -.0860f }, { .235f, -.1075f }, { .312f, -.1200f } } },
				{ { { -.040f, .0168f }, { .000f, .0162f }, { .040f, .0165f }, { .080f, .0172f }, { .150f, .0188f }, { .230f, .0202f }, { .312f, .0208f } } }, 2.5f, .26f);
		Form ko; // kolv med pistolgrepp
		ko.fn(kolv, { 0, -.040f, .140f }, .200f);
		bit(ko, -.0400f, .3100f, 0, .0010f);
		Form kp; // bakkappan
		kp.fn(kolv, { 0, -.069f, .317f }, .058f);
		bit(kp, .3104f, .3250f, .0008f, .0070f);
		Form by = bygel(-.0430f, -.0225f, .0310f, .0225f, .0029f);
		Form allt;
		allt.d = f.d;
		allt.d.insert(allt.d.end(), by.d.begin(), by.d.end());
		Nat m;
		m.lagg(del(f, allt, .0021f, 3400, .00014f, M_SILVER));
		m.lagg(gor(ko, ko, .0034f, 3200, .00025f, .0012f, .04f, natskuret({ -.0060f, -.0200f, 28 }, { .0660f, -.0300f, 205 }, { .0300f, -.0270f, -78 })));
		m.lagg(del(kp, kp, .0024f, 500, .0002f, M_GUMMI, GUMMI));
		m.lagg(del(by, allt, .0018f, 700, .00014f, M_STAL, BLA));
		const Form sp = rygg.spak(.0090f);
		m.lagg(del(sp, sp, .0014f, 700, .0001f, M_STAL, BLA));
		Form skr; // tappar och skruvar
		for (int s = -1; s < 2; s += 2) {
			skr.cyl({ s * .0201f, .0000f, -.1380f }, .0080f, .0080f, .0018f, .0005f);
			skr.vrid(vr(Y, PI / 2));
			skr.cyl({ s * .0204f, .0080f, -.0640f }, .0034f, .0034f, .0010f, .0004f);
			skr.vrid(vr(Y, PI / 2));
		}
		m.lagg(del(skr, skr, .0010f, 600, .00007f, M_STAL, BLA, .0004f));
		fast(m, 0);
		skriv(ut, "bock_stomme", m);

		Nat p;
		for (int i = 0; i < 2; i++) {
			p.lagg(pipa(v.pipa[i], v.mynning_z, v.bak_z, .0132f, .0110f, .0092f, M_STAL, BLA));
		}
		Form band;
		band.k = .005f;
		band.lada({ 0, .0265f, -.1130f }, { .0148f, .0270f, .0275f }, .0040f); // stycket som håller ihop piporna baktill
		band.lada({ 0, .0262f, -.4400f }, { .0030f, .0060f, .3450f }, .0008f); // sidoskenorna
		band.k = .004f;
		band.lada({ 0, .0262f, -.7900f }, { .0100f, .0130f, .0060f }, .0030f);
		band.k = .006f;
		band.klot({ 0, .0020f, -.1380f }, { .0110f, .0110f, .0120f });
		Form ihal = band;
		ihal.op = O_MINUS;
		ihal.k = 0;
		for (int i = 0; i < 2; i++) {
			ihal.cyl({ 0, v.pipa[i].y, -.44f }, .0106f, .0106f, .38f, 0);
		}
		p.lagg(del(ihal, ihal, .0025f, 2600, .00016f, M_BLANK, { .8f, .8f, .8f }));
		skena(p, .0566f, -.0900f, -.7960f, .0040f, 14, .0036f);
		parla(p, v.sikt_y, v.korn_z, .0030f, M_PARLA, { .95f, .92f, .84f });
		parla(p, v.sikt_y, -.4300f, .0016f, M_MASSING, ETT);
		Form fr; // framstocken når upp mellan piporna och slutar i en läpp
		fr.fn(stock({ { { -.400f, .0265f }, { -.140f, .0265f } } }, { { { -.392f, -.0060f }, { -.384f, -.0118f }, { -.372f, -.0104f }, { -.350f, -.0098f }, { -.300f, -.0122f }, { -.220f, -.0145f }, { -.150f, -.0150f } } },
					  { { { -.392f, .0150f }, { -.384f, .0192f }, { -.372f, .0180f }, { -.350f, .0178f }, { -.300f, .0198f }, { -.200f, .0216f }, { -.150f, .0212f } } }, 2.8f),
				{ 0, .006f, -.270f }, .126f);
		bit(fr, -.3900f, -.1505f, .0040f, .0015f);
		fr.op = O_MINUS;
		fr.k = .0015f;
		fr.cyl({ 0, v.pipa[0].y, -.32f }, .0128f, .0128f, .22f, 0);
		fr.lada({ 0, .0430f, -.2800f }, { .0126f, .0320f, .1500f }, 0);
		p.lagg(gor(fr, fr, .0030f, 2600, .0002f, .0010f, .03f, natskuret({ -.1720f, .0000f, 205 }, { -.3560f, .0000f, 28 }, { -.2600f, .0205f, -90 })));
		fast(p, 1);
		skriv(ut, "bock_pipor", p);
		Form av = avtryckaren(-.0400f);
		Nat a = del(av, av, .0010f, 420, .00007f, M_MASSING, ETT, .0004f, .01f);
		fast(a, 2);
		skriv(ut, "bock_avtryckare", a);
	}
	klar(0);

	std::printf("sida vid sida\n");
	{ // ---------------- två pipor bredvid varandra, färghärdat lås, två avtryckare
		const VapenMatt &v = vapenmatt(V_SIDA);
		Form f; // låset: brett och lågt, med kullar bakom piporna
		f.k = .010f;
		f.lada({ 0, .0090f, -.0600f }, { .0232f, .0215f, .0205f }, .0075f);
		f.lada({ 0, -.0045f, -.1070f }, { .0225f, .0105f, .0360f }, .0048f);
		f.klot({ 0, -.0055f, -.1360f }, { .0205f, .0108f, .0130f });
		f.k = .007f;
		for (int s = -1; s < 2; s += 2) {
			f.klot({ s * .0136f, .0225f, -.0715f }, { .0128f, .0128f, .0110f });
		}
		f.k = .014f;
		f.lada({ 0, .0060f, -.0380f }, { .0166f, .0235f, .0300f }, .0110f);
		const Rygg rygg(.0318f, -.0500f, .0150f, -.0080f);
		rygg.skar(f, .008f);
		f.op = O_MINUS;
		f.k = .0012f;
		f.lada({ 0, .0360f, -.1450f }, { .0600f, .0350f, .0646f }, .0010f);
		const auto kolv = stock({ { { -.040f, .0200f }, { -.008f, .0140f }, { .020f, .0055f }, { .060f, -.0040f }, { .085f, -.0060f }, { .150f, -.0100f }, { .220f, -.0145f }, { .314f, -.0200f } } },
				{ { { -.040f, -.0150f }, { -.015f, -.0195f }, { .002f, -.0380f }, { .016f, -.0560f }, { .032f, -.0625f }, { .048f, -.0605f }, { .066f, -.0556f }, { .086f, -.0585f }, { .135f, -.0790f }, { .230f, -.1050f }, { .314f, -.1220f } } },
				{ { { -.040f, .0160f }, { .000f, .0156f }, { .040f, .0160f }, { .090f, .0168f }, { .160f, .0182f }, { .240f, .0196f }, { .314f, .0202f } } }, 2.4f, .26f);
		Form ko; // slank kolv med halvt pistolgrepp
		ko.fn(kolv, { 0, -.040f, .140f }, .200f);
		bit(ko, -.0400f, .3120f, 0, .0010f);
		Form kp; // bakplåten
		kp.fn(kolv, { 0, -.071f, .315f }, .056f);
		bit(kp, .3123f, .3170f, .0005f, .0026f);
		Form by = bygel(-.0400f, -.0215f, .0350f, .0215f, .0026f, 12);
		Form allt;
		allt.d = f.d;
		allt.d.insert(allt.d.end(), by.d.begin(), by.d.end());
		Nat m;
		m.lagg(del(f, allt, .0021f, 3400, .00014f, M_HARDAD));
		m.lagg(gor(ko, ko, .0034f, 3200, .00025f, .0012f, .04f, natskuret({ -.0040f, -.0180f, 28 }, { .0600f, -.0260f, 205 }, { .0300f, -.0230f, -78 })));
		m.lagg(del(kp, kp, .0022f, 400, .0002f, M_SVART));
		m.lagg(del(by, allt, .0017f, 800, .00014f, M_STAL, BLA));
		const Form sp = rygg.spak(.0020f);
		m.lagg(del(sp, sp, .0014f, 700, .0001f, M_STAL, BLA));
		Form a2 = avtryckaren(-.0200f); // den bakre avtryckaren
		m.lagg(del(a2, a2, .0010f, 420, .00007f, M_BLANK, { .8f, .8f, .8f }, .0004f, .01f));
		Form skr;
		for (int s = -1; s < 2; s += 2) {
			skr.cyl({ s * .0208f, -.0055f, -.1350f }, .0070f, .0070f, .0018f, .0005f);
			skr.vrid(vr(Y, PI / 2));
			skr.cyl({ s * .0230f, .0020f, -.0600f }, .0032f, .0032f, .0010f, .0004f);
			skr.vrid(vr(Y, PI / 2));
		}
		m.lagg(del(skr, skr, .0010f, 600, .00007f, M_STAL, BLA, .0004f));
		fast(m, 0);
		skriv(ut, "sida_stomme", m);

		Nat p;
		for (int i = 0; i < 2; i++) {
			p.lagg(pipa(v.pipa[i], v.mynning_z, v.bak_z, .0140f, .0109f, .0092f, M_STAL, BLA));
		}
		Form band;
		band.k = .005f;
		band.lada({ 0, .0215f, -.1080f }, { .0200f, .0105f, .0275f }, .0050f);
		band.lada({ 0, .0200f, -.4400f }, { .0034f, .0070f, .3480f }, .0010f); // undre skenan
		band.k = .004f;
		band.lada({ 0, .0230f, -.7830f }, { .0140f, .0085f, .0060f }, .0040f);
		band.k = .006f;
		band.klot({ 0, -.0030f, -.1350f }, { .0100f, .0100f, .0120f });
		Form ihal = band;
		ihal.op = O_MINUS;
		ihal.k = 0;
		for (int i = 0; i < 2; i++) {
			ihal.cyl({ v.pipa[i].x, v.pipa[i].y, -.44f }, .0106f, .0106f, .38f, 0);
		}
		p.lagg(del(ihal, ihal, .0025f, 2600, .00016f, M_STAL, BLA));
		Form sk; // den övre skenan är urgröpt, så att blicken leds fram till kornet
		sk.k = .002f;
		sk.lada({ 0, .0322f, -.4380f }, { .0058f, .0036f, .3500f }, .0010f);
		sk.op = O_MINUS;
		sk.k = .0008f;
		sk.cyl({ 0, .0415f, -.4400f }, .0072f, .0072f, .40f, 0);
		p.lagg(del(sk, sk, .0017f, 1200, .00009f, M_STAL, BLA, .0005f, .012f));
		parla(p, v.sikt_y, v.korn_z, .0030f, M_MASSING, ETT);
		parla(p, v.sikt_y, -.4200f, .0015f, M_MASSING, ETT);
		Form fr; // liten framstock som bara skyddar handen
		fr.fn(stock({ { { -.330f, .0155f }, { -.130f, .0155f } } }, { { { -.326f, .0010f }, { -.314f, -.0045f }, { -.290f, -.0076f }, { -.220f, -.0098f }, { -.140f, -.0098f } } },
					  { { { -.326f, .0080f }, { -.312f, .0125f }, { -.285f, .0158f }, { -.220f, .0188f }, { -.140f, .0198f } } }, 2.6f),
				{ 0, .003f, -.232f }, .098f);
		bit(fr, -.3240f, -.1415f, .0050f, .0015f);
		fr.op = O_MINUS;
		fr.k = .0015f;
		for (int i = 0; i < 2; i++) {
			fr.cyl({ v.pipa[i].x, v.pipa[i].y, -.24f }, .0132f, .0132f, .14f, 0);
		}
		p.lagg(gor(fr, fr, .0026f, 2000, .0002f, .0010f, .03f, natskuret({ -.1560f, .0000f, 205 }, { -.2900f, .0000f, 28 }, { -.2200f, .0100f, -90 })));
		fast(p, 1);
		skriv(ut, "sida_pipor", p);
		Form av = avtryckaren(-.0430f);
		Nat a = del(av, av, .0010f, 420, .00007f, M_BLANK, { .8f, .8f, .8f }, .0004f, .01f);
		fast(a, 2);
		skriv(ut, "sida_avtryckare", a);
	}
	klar(1);

	std::printf("halvautomaten\n");
	{ // ---------------- en pipa, rörmagasin, slutstycket är den rörliga delen
		const VapenMatt &v = vapenmatt(V_AUTO);
		const float py = v.pipa[0].y;
		Form f; // lådan: svart aluminium
		f.k = .010f;
		f.lada({ 0, .0225f, -.0980f }, { .0168f, .0325f, .1060f }, .0085f);
		f.lada({ 0, .0100f, .0000f }, { .0172f, .0196f, .0240f }, .0080f);
		const Rygg rygg(.0550f, -.0430f, .0270f, .0120f);
		rygg.skar(f, .012f);
		bit(f, -1.f, .0120f, 0, .0016f); // rak skarv mot kolven
		f.op = O_MINUS;
		f.k = .0008f;
		f.fn([py, rygg](V3 p) { // slutstyckets bana, med ett par millimeter gods kvar mot ryggen
			return std::max(std::max(std::hypot(p.x, p.y - py) - .0122f, dot(p - rygg.a, rygg.n) + .0052f), std::max(-.2050f - p.z, p.z + .0150f));
		}, { 0, py, -.1100f }, .0960f);
		f.lada({ .0160f, py + .0010f, -.1142f }, { .0110f, .0098f, .0343f }, .0040f); // utkastaröppningen
		f.lada({ 0, -.0130f, -.1420f }, { .0104f, .0120f, .0420f }, .0040f); // laddöppningen
		Form in; // botten i laddöppningen: patronföraren
		in.lada({ 0, .0035f, -.1400f }, { .0098f, .0016f, .0410f }, .0008f);
		Form by = bygel(-.0430f, -.0150f, .0330f, .0290f, .0036f, 12);
		by.k = .004f;
		by.lada({ 0, -.0120f, -.0420f }, { .0085f, .0045f, .0400f }, .0030f);
		const auto kolv = stock({ { { -.012f, .0275f }, { .010f, .0205f }, { .030f, .0110f }, { .060f, -.0010f }, { .085f, -.0040f }, { .120f, -.0056f }, { .200f, -.0085f }, { .310f, -.0125f } } },
				{ { { -.012f, -.0080f }, { -.006f, -.0200f }, { .004f, -.0480f }, { .016f, -.0720f }, { .030f, -.0825f }, { .044f, -.0845f }, { .058f, -.0820f }, { .077f, -.0713f }, { .096f, -.0692f }, { .135f, -.0790f }, { .235f, -.1030f }, { .310f, -.1155f } } },
				{ { { -.012f, .0162f }, { .000f, .0166f }, { .040f, .0168f }, { .090f, .0172f }, { .150f, .0188f }, { .230f, .0202f }, { .310f, .0208f } } }, 2.7f, .22f);
		Form ko; // syntetkolv
		ko.fn(kolv, { 0, -.044f, .150f }, .195f);
		bit(ko, -.0110f, .3080f, .0020f, .0010f);
		Form kp;
		kp.fn(kolv, { 0, -.064f, .319f }, .060f);
		bit(kp, .3084f, .3310f, .0008f, .0090f);
		Form allt;
		allt.d = f.d;
		allt.d.insert(allt.d.end(), by.d.begin(), by.d.end());
		Nat m;
		m.lagg(del(f, allt, .0021f, 3600, .00014f, M_SVART));
		m.lagg(del(in, allt, .0012f, 200, .0001f, M_BLANK, { .7f, .7f, .7f }));
		m.lagg(del(by, allt, .0019f, 900, .00014f, M_SVART));
		m.lagg(del(ko, ko, .0034f, 3000, .00025f, M_KAMO, ETT, .0012f, .04f));
		m.lagg(del(kp, kp, .0026f, 600, .0002f, M_GUMMI, GUMMI));
		Form gr; // gummerade fält i greppet: samma yta, en halv millimeter utanför
		gr.fn([kolv](V3 p) { return kolv(p) - .0006f; }, { 0, -.048f, .030f }, .040f);
		gr.op = O_SNITT;
		gr.k = .0006f;
		gr.lada({ 0, -.0480f, .0320f }, { .0500f, .0225f, .0150f }, .0090f);
		gr.vrid(vr(X, -.30f));
		m.lagg(del(gr, gr, .0014f, 700, .0001f, M_GUMMI, SVART, .0005f, .01f));
		Form kn; // säkring, slutstycksknapp och tappar
		kn.cyl({ .0172f, -.0010f, -.1050f }, .0052f, .0052f, .0016f, .0006f);
		kn.vrid(vr(Y, PI / 2));
		for (int s = -1; s < 2; s += 2) {
			kn.cyl({ s * .0168f, .0030f, -.0700f }, .0028f, .0028f, .0008f, .0003f);
			kn.vrid(vr(Y, PI / 2));
			kn.cyl({ s * .0168f, .0030f, -.0300f }, .0028f, .0028f, .0008f, .0003f);
			kn.vrid(vr(Y, PI / 2));
			kn.cyl({ s * .0092f, -.0140f, -.0660f }, .0036f, .0036f, .0022f, .0006f);
			kn.vrid(vr(Y, PI / 2));
		}
		m.lagg(del(kn, kn, .0009f, 900, .00006f, M_BLANK, { .8f, .8f, .8f }, .0004f));
		m.lagg(pipa(v.pipa[0], v.mynning_z, -.1500f, .0124f, .0106f, .0092f, M_SVART, ETT));
		Form ma; // magasinsröret, dess kapsyl och ringen runt pipan
		ma.cyl({ 0, .0115f, -.4460f }, .0138f, .0150f, .0140f, .0030f);
		ma.cyl({ 0, .0115f, -.4620f }, .0085f, .0110f, .0050f, .0020f);
		ma.k = .004f;
		ma.lada({ 0, .0230f, -.4400f }, { .0050f, .0120f, .0070f }, .0020f);
		m.lagg(del(ma, ma, .0018f, 700, .00012f, M_SVART));
		const auto fram = stock({ { { -.440f, .0350f }, { -.190f, .0350f } } }, { { { -.436f, -.0050f }, { -.422f, -.0092f }, { -.320f, -.0102f }, { -.215f, -.0100f }, { -.200f, -.0088f } } },
				{ { { -.436f, .0172f }, { -.420f, .0202f }, { -.320f, .0216f }, { -.200f, .0210f } } }, 3.0f);
		Form fr; // framstocken
		fr.fn(fram, { 0, .012f, -.316f }, .122f);
		bit(fr, -.4310f, -.1995f, .0060f, .0020f);
		fr.op = O_MINUS;
		fr.k = .0015f;
		fr.cyl({ 0, py, -.32f }, .0120f, .0120f, .14f, 0);
		fr.lada({ 0, py + .0200f, -.32f }, { .0118f, .0200f, .14f }, 0);
		m.lagg(del(fr, fr, .0030f, 2200, .0002f, M_KAMO, ETT, .0010f, .03f));
		Form gf; // räfflat gummi för fingrarna
		gf.fn([fram](V3 p) { return fram(p) - .0002f - .0010f * mjuk(.25f, .75f, .5f + .5f * std::cos(p.z * 2 * PI / .0110f)); }, { 0, .010f, -.315f }, .080f);
		gf.op = O_SNITT;
		gf.k = .0006f;
		gf.lada({ 0, .0100f, -.3150f }, { .0500f, .0090f, .0700f }, .0088f);
		gf.op = O_MINUS;
		gf.k = 0;
		gf.lada({ 0, .0100f, -.3150f }, { .0160f, .0300f, .1f }, 0);
		m.lagg(del(gf, gf, .0014f, 2200, .00010f, M_GUMMI, SVART, .0006f, .01f));
		skena(m, .0555f, -.1960f, v.mynning_z + .004f, .0042f, 13, .0062f);
		parla(m, v.sikt_y, v.korn_z, .0030f, M_PARLA, { 1, .16f, .06f });
		parla(m, v.sikt_y, -.5200f, .0016f, M_BLANK, { .8f, .8f, .8f });
		fast(m, 0);
		skriv(ut, "auto_stomme", m);

		Form sl; // slutstycket med spännhandtag
		sl.cyl({ 0, py, -.1125f }, .0114f, .0114f, .0345f, .0008f);
		sl.op = O_SNITT;
		sl.fn([rygg](V3 p) { return dot(p + V3{ 0, 0, .054f } - rygg.a, rygg.n) + .0058f; }, {}, 1e6f); // går fritt under ryggen när det är bakåt
		sl.op = O_MINUS;
		sl.lada({ .0110f, py + .0065f, -.1300f }, { .0040f, .0022f, .0110f }, .0010f); // utdragaren
		sl.op = O_PLUS;
		sl.k = .003f;
		sl.kon({ .0080f, py - .0022f, -.1400f }, { .0265f, py - .0015f, -.1386f }, .0034f, .0030f);
		sl.klot({ .0280f, py - .0014f, -.1383f }, { .0066f, .0050f, .0054f });
		Nat p = del(sl, sl, .0013f, 1500, .00008f, M_BLANK, { .85f, .85f, .85f }, .0005f, .02f);
		fast(p, 1);
		skriv(ut, "auto_pipor", p);
		Form av = avtryckaren(-.0400f);
		Nat a = del(av, av, .0010f, 420, .00007f, M_SVART, ETT, .0004f, .01f);
		fast(a, 2);
		skriv(ut, "auto_avtryckare", a);
	}
	klar(2);
}
