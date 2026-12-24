#pragma once
#include "ljud.h"

namespace jakt {
std::unique_ptr<Klipp> las_klipp(const uint8_t *d, size_t n); // nullptr = okänt format
}
