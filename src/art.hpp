#pragma once
#include "game.hpp"
#include "fc_game.hpp"
#include "rom_assets.hpp"

namespace galious {
using Canvas = std::array<uint32_t, width * height>;
std::array<uint8_t,7> pixel_glyph(char ch);
void draw(Canvas& canvas, const State& state,const rom::Art* art=nullptr,bool legacy_label=false);
void draw_fc(Canvas& canvas,const fc::Map& map,const fc::Run& state,const rom::Art* art);
void draw_password(Canvas& canvas,std::string_view code,std::string_view error);
void draw_pixel_probe(Canvas& canvas);
}
