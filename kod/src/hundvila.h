// Skvätts skelett i vila. Rörelserna (hund.cpp) och modellbygget (kod/bygge/hund.cpp) använder samma siffror.
// Origo ligger på marken mitt under kroppen, nosen pekar mot -z. Måtten är en springer spaniels: 48 cm hög.
#pragma once
#include "bas.h"

namespace jakt {
namespace vila {
const V3 backen{ 0, .400f, .200f }, rygg{ 0, .425f, .030f }, brost{ 0, .400f, -.140f }, hals{ 0, .455f, -.225f }, huvud{ 0, .615f, -.312f }, kake{ 0, .604f, -.352f };
const V3 ora{ .057f, .682f, -.318f }, ora2{ .069f, .612f, -.306f };
const V3 svans1{ 0, .440f, .285f }, svans2{ 0, .505f, .375f }, svans3{ 0, .580f, .425f };
const V3 bryn{ .031f, .682f, -.418f }, oga{ .0315f, .6520f, -.4055f };
const V3 bog{ .072f, .365f, -.165f }, armbage{ .080f, .232f, -.130f }, handled{ .080f, .092f, -.150f }, framtass{ .080f, 0, -.176f };
const V3 hoft{ .066f, .372f, .212f }, kna{ .084f, .250f, .152f }, has{ .080f, .118f, .262f }, baktass{ .080f, 0, .230f };
const V3 tunga{ 0, .5585f, -.425f }, mun{ 0, .5580f, -.468f };
constexpr float OGA_R = .0124f;
} // namespace vila
} // namespace jakt
