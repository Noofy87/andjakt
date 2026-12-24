// Prov: ASTC-packaren. Packar slumpade och mjuka block, läser dem igen och mäter felet.
#include "../src/tex.h"
#include "prov.h"

using namespace jakt;

int main() {
	Slump s;
	for (int sort = 0; sort < 4; sort++) {
		double fel = 0;
		int varst = 0, n = 0;
		for (int i = 0; i < 20000; i++) {
			uint8_t px[64], blk[16], ut[64];
			float a[4], b[4];
			for (int c = 0; c < 4; c++) {
				a[c] = s.f() * 255, b[c] = sort == 0 ? klamp(a[c] + s.pm() * 14, 0.f, 255.f) : s.f() * 255;
			}
			const float vx = s.pm(), vy = s.pm();
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					const float t = klamp(.5f + vx * (x - 1.5f) / 3 + vy * (y - 1.5f) / 3, 0.f, 1.f);
					for (int c = 0; c < 4; c++) {
						px[(y * 4 + x) * 4 + c] = (uint8_t)klamp(bland(a[c], b[c], t) + .5f, 0.f, 255.f);
					}
					if (sort == 1 || sort == 0) {
						px[(y * 4 + x) * 4 + 3] = 255;
					}
					if (sort == 3) {
						px[(y * 4 + x) * 4 + 3] = x + y > 3 ? 255 : 0;
					}
				}
			}
			astc_block(px, blk);
			astc_las(blk, ut);
			for (int k = 0; k < 64; k++) {
				const int d = std::abs(px[k] - ut[k]);
				fel += d * d;
				varst = std::max(varst, d);
				n++;
			}
		}
		const char *N[] = { "mjuk himmel", "skarpa kanter", "alfa", "alfa med kant" };
		const double psnr = 10 * std::log10(255. * 255. / (fel / n + 1e-9));
		krav(psnr > (sort == 0 ? 42 : (sort == 3 ? 15 : 28)), N[sort], "%.1f dB, största fel %.0f", psnr, varst);
	}
	uint8_t px[64], blk[16], ut[64];
	for (int i = 0; i < 64; i++) {
		px[i] = (uint8_t)(i % 4 * 60 + 10);
	}
	astc_block(px, blk);
	astc_las(blk, ut);
	krav(!std::memcmp(px, ut, 64), "enfärgat block är exakt");
	std::vector<uint8_t> bild(1024 * 1024 * 4), pack(1024 * 1024);
	for (size_t i = 0; i < bild.size(); i++) {
		bild[i] = (i & 3) == 3 ? 255 : (uint8_t)((i / 4096) / 4 + (s.u() & 7));
	}
	const int64_t t = nu_ns();
	astc_packa(bild.data(), 1024, 1024, pack.data(), 2);
	std::printf("       1024 x 1024 packas på %.0f ms\n", (nu_ns() - t) * 1e-6);
	std::printf(s_fel ? "\n%d FEL\n" : "\nallt ok\n", s_fel);
	return s_fel ? 1 : 0;
}
