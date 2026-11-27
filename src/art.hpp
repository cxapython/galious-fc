#pragma once
#include "game.hpp"

namespace galious {
using Canvas = std::array<uint32_t, width * height>;
void draw(Canvas& canvas, const State& state);
void draw_password(Canvas& canvas,std::string_view code,std::string_view error);
void draw_pixel_probe(Canvas& canvas);
}
