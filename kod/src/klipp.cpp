// Läser in ljudklipp: WAV (16 bitar) för allt som måste höras genast, Ogg Vorbis för långa slingor.
#include "klipp.h"
#define STB_VORBIS_HEADER_ONLY
#include "../tredje/stb_vorbis.c"

namespace jakt {

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

std::unique_ptr<Klipp> las_klipp(const uint8_t *d, size_t n) {
	auto k = std::make_unique<Klipp>();
	if (n > 44 && !std::memcmp(d, "RIFF", 4)) {
		int kan = 0, bitar = 0;
		for (size_t i = 12; i + 8 <= n;) {
			const uint32_t l = u32(d + i + 4);
			const uint8_t *p = d + i + 8;
			if (!std::memcmp(d + i, "fmt ", 4) && l >= 16) {
				kan = p[2] | p[3] << 8;
				bitar = p[14] | p[15] << 8;
				if (u32(p + 4) != (uint32_t)HZ) {
					return nullptr;
				}
			} else if (!std::memcmp(d + i, "data", 4)) {
				if (bitar != 16 || (kan != 1 && kan != 2)) {
					return nullptr;
				}
				const size_t antal = std::min<size_t>(l, n - i - 8) / 2;
				k->v.resize(antal);
				for (size_t j = 0; j < antal; j++) {
					k->v[j] = (int16_t)(p[j * 2] | p[j * 2 + 1] << 8) * (1.f / 32768.f);
				}
				k->kanaler = kan;
				k->ramar = (int)(antal / kan);
				return k;
			}
			i += 8 + l + (l & 1);
		}
		return nullptr;
	}
	if (n > 4 && !std::memcmp(d, "OggS", 4)) {
		int fel = 0;
		stb_vorbis *v = stb_vorbis_open_memory(d, (int)n, &fel, nullptr);
		if (!v) {
			return nullptr;
		}
		const stb_vorbis_info i = stb_vorbis_get_info(v);
		const int ramar = (int)stb_vorbis_stream_length_in_samples(v);
		if ((int)i.sample_rate != HZ || i.channels < 1 || i.channels > 2 || ramar < 2) {
			stb_vorbis_close(v);
			return nullptr;
		}
		k->kanaler = i.channels;
		k->v.assign((size_t)ramar * i.channels, 0.f);
		int klar = 0;
		while (klar < ramar) {
			const int g = stb_vorbis_get_samples_float_interleaved(v, i.channels, k->v.data() + (size_t)klar * i.channels, (ramar - klar) * i.channels);
			if (g <= 0) {
				break;
			}
			klar += g;
		}
		stb_vorbis_close(v);
		k->ramar = klar;
		return klar > 1 ? std::move(k) : nullptr;
	}
	return nullptr;
}

} // namespace jakt
