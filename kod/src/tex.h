// Vingslag – packar bilder till ASTC 4x4 när spelet laddas. Bilderna kan ligga som små WebP-filer i appen och ändå ta en
// fjärdedel av grafikminnet.
#pragma once
#include "bas.h"

namespace jakt {
// rgba: b*h*4 byte. ut: ((b+3)/4)*((h+3)/4)*16 byte.
void astc_packa(const uint8_t *rgba, int b, int h, uint8_t *ut, int tradar);
void astc_block(const uint8_t rgba[64], uint8_t ut[16]);
void astc_las(const uint8_t blk[16], uint8_t rgba[64]); // bara de blocktyper som astc_block skriver, för proven
} // namespace jakt
