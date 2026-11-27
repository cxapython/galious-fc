#pragma once

#include "fc_game.hpp"

namespace galious::fc {
// Geometry-only prediction for route authoring. Does not advance gameplay,
// trigger services, update actors, or stand in for replaying the input.
void preview_motion(const Map& map,Run& run,uint8_t input);
}
