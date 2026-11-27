#include "art.hpp"

#include <algorithm>
#include <string_view>

namespace galious {
namespace {
using Color = uint32_t;
constexpr Color rgb(uint32_t value) { return 0xff000000u | value; }
constexpr Color ink = rgb(0x101525), deep = rgb(0x151e30), shadow = rgb(0x222e46),
                rock = rgb(0x334462), edge = rgb(0x526390), pearl = rgb(0xe6e8e9),
                muted = rgb(0xa0adc9), gold = rgb(0xf4bd68), amber = rgb(0xc26e54),
                sea = rgb(0x78e2d2), violet = rgb(0xf19bb7);

void fill(Canvas& c, Rect r, Color color) {
    const int x1 = std::clamp(r.x, 0, width), x2 = std::clamp(r.x + r.w, 0, width);
    if (x1 >= x2) return;
    for (int y = std::max(0, r.y); y < std::min(height, r.y + r.h); ++y)
        std::fill(c.begin() + y * width + x1, c.begin() + y * width + x2, color);
}

// Original 5x7 lettering, rows packed as five-bit masks.
const std::array<std::array<uint8_t, 7>, 41> alphabet{{
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,4,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
    {0,0,0,31,0,0,0},{1,1,2,4,8,16,16},{0,0,0,0,0,12,12},
    {1,2,4,8,4,2,1},{16,8,4,2,4,8,16}
}};

void text(Canvas& c, int x, int y, std::string_view label, Color color, int size = 1) {
    for (char ch : label) {
        const int n = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= '0' && ch <= '9' ? ch - '0' + 26
                      : ch == '-' ? 36 : ch == '/' ? 37 : ch == '.' ? 38 : ch == '<' ? 39 : ch == '>' ? 40 : -1;
        if (n >= 0) {
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (alphabet[n][row] & (16 >> col))
                        fill(c, {x + col * size, y + row * size, size, size}, color);
        }
        x += 6 * size;
    }
}

void center(Canvas& c, int y, std::string_view label, Color color, int size = 1) {
    text(c, (width + size - static_cast<int>(label.size()) * 6 * size) / 2, y, label, color, size);
}

void box(Canvas& c, Rect r, Color color) {
    fill(c, r, color);
    fill(c, {r.x + 1, r.y + 1, r.w - 2, r.h - 2}, ink);
}

void hero(Canvas& c, int x, int feet, Hero who, int face, int stride, int swing) {
    const auto cloth = who == Hero::Popolon ? sea : violet;
    const auto dark = who == Hero::Popolon ? rgb(0x327c7b) : rgb(0x9d526f);
    const int y = feet - player_height;
    fill(c, {x - 5, y + 1, 10, 6}, cloth);
    fill(c, {x - 4, y + 4, 9, 3}, edge);
    fill(c, {x + (face > 0 ? 2 : -3), y + 4, 2, 2}, pearl);
    fill(c, {x - 5, y + 8, 11, 8}, dark);
    fill(c, {x - 4, y + 8, 9, 5}, cloth);
    fill(c, {x - 5, y + 15, 11, 2}, gold);
    fill(c, {x - 5 - stride, y + 17, 4, 5}, cloth);
    fill(c, {x + 2 + stride, y + 17, 4, 5}, dark);
    if (swing) {
        fill(c, {x + (face > 0 ? 5 : -18), y + 11, 13, 2}, pearl);
        fill(c, {x + (face > 0 ? 6 : -8), y + 9, 2, 6}, gold);
        fill(c, {x + (face > 0 ? 18 : -19), y + 10, 1, 3}, gold);
    }
}

void backdrop(Canvas& c, const State& s) {
    // Towers and stone windows are drawn procedurally, not lifted from the game.
    c.fill(deep);
    fill(c, {0,113,width,127}, shadow);
    for (int i = 0; i < 11; ++i) {
        const int x = i * 80 - s.camera / 2;
        fill(c, {x,39,3,154}, shadow);
        fill(c, {x+24,49,28,47}, shadow);
        fill(c, {x+28,56,20,40}, ink);
        fill(c, {x+32,52,12,37}, rock);
        fill(c, {x+34,54,8,17}, edge);
        fill(c, {x+24,87,28,3}, edge);
        fill(c, {x+37,53,2,33}, shadow);
        fill(c, {x+30,63,16,2}, shadow);
    }
    for (int y = 128; y < 240; y += 13)
        for (int x = ((y / 13) % 2) * 11 - s.camera % 22; x < width; x += 22)
            fill(c, {x,y,20,1}, rgb(0x2a3650));
}

void level(Canvas& c, const State& s) {
    backdrop(c, s);
    const int off = s.camera;
    for (const auto& wall : stones) {
        const auto [x,y,w,h] = wall;
        fill(c, {x-off,y,w,h}, rock);
        fill(c, {x-off,y,w,2}, edge);
        fill(c, {x-off,y+h-2,w,2}, ink);
        for (int t = x + 1; t < x + w; t += 16) {
            fill(c, {t-off,y+3,1,h-5}, shadow);
            fill(c, {t+3-off,y+4,5,1}, edge);
        }
    }
    for (const auto& hazard : hazards)
        for (int x = hazard.x; x < hazard.x + hazard.w; x += 4)
            for (int y = 0; y < 5; ++y)
                fill(c, {x+1-off-y/2,hazard.y+y,1+y,1}, y < 2 ? gold : amber);
    for (size_t i=0; i<targets.size(); ++i) if (s.durability[i]) {
        const auto [tx,y,w,h] = targets[i];
        const int x = tx-off;
        fill(c, {x,y+4,w,h-4}, amber);
        fill(c, {x+2,y,w-4,4}, gold);
        fill(c, {x+2,y+5,w-4,h-8}, shadow);
        fill(c, {x,y+h-3,w,3}, gold);
        for (int hp=0; hp<s.durability[i]; ++hp) fill(c, {x+3+hp*3,y+8,1,4}, gold);
    }
    const int px = s.x / unit;
    if (!s.hurt || (s.hurt / 4) % 2 == 0)
        hero(c, px-off, s.y/unit, s.hero, s.face, s.grounded && (s.previous & (Left|Right)) ? (px/5)%2 : 0, s.swing);

    fill(c, {0,0,width,30}, ink);
    fill(c, {0,30,width,1}, edge);
    text(c, 12, 6, "POPOLON", s.hero == Hero::Popolon ? sea : muted);
    text(c, 81, 6, "APHRODITE", s.hero == Hero::Aphrodite ? violet : muted);
    for (int i = 0; i < 5; ++i) {
        fill(c, {12+i*8,18,6,4}, i < s.hp[0] ? sea : rock);
        fill(c, {81+i*8,18,6,4}, i < s.hp[1] ? violet : rock);
    }
    text(c, 168, 6, "CASTLE", pearl);
    const std::array<std::string_view,3> labels{{"D-5","E-5","F-5"}};
    for (int i = 0; i < 3; ++i)
        text(c, 168 + i*25, 18, labels[i], static_cast<int>(s.room) == i ? gold : muted);
    fill(c, {0,225,width,15}, ink);
    text(c, 12, 229, "Z JUMP   X SWORD   ENTER HERO", muted);
}

}  // namespace

void draw(Canvas& c, const State& s) {
    if (s.mode == Mode::Entering) { c.fill(rgb(0)); return; }
    if (s.mode == Mode::Title) {
        backdrop(c, s);
        box(c, {20,43,216,150}, edge);
        center(c, 56, "CASTLE FIELD NOTES", gold);
        center(c, 79, "GALIOUS FC", pearl, 3);
        center(c, 111, "MACOS / M1 SLICE", muted);
        hero(c, 110, 151, Hero::Popolon, 1, 0, 0);
        hero(c, 145, 151, Hero::Aphrodite, -1, 0, 0);
        center(c, 171, "PRESS ENTER OR A", sea);
        center(c, 215, "ORIGINAL PROTOTYPE ART", muted);
        return;
    }
    level(c, s);
    if (s.mode == Mode::Castle) return;
    const int panel_w = s.mode == Mode::SelectOpening ? 180 * (menu_ticks-s.timer)/menu_ticks
                      : s.mode == Mode::SelectClosing ? 180 * s.timer/switch_ticks : 180;
    if (panel_w > 0) box(c, {(width-panel_w)/2,132,panel_w,73}, gold);
    if (s.mode != Mode::Select) return;
    center(c, 143, "SELECT HERO", gold);
    text(c, 50, 162, s.selected == Hero::Popolon ? "> POPOLON" : "  POPOLON", sea);
    text(c, 130, 162, s.selected == Hero::Aphrodite ? "> APHRODITE" : "  APHRODITE", violet);
    center(c, 184, "Z CONFIRM / X CANCEL", muted);
}

void draw_pixel_probe(Canvas& c) {
    constexpr Color colors[]{rgb(0xff0000),rgb(0x00ff00),rgb(0x0000ff),rgb(0xffffff)};
    for (int y=0; y<height; ++y)
        for (int x=0; x<width; ++x)
            c[y*width+x] = colors[(x/64 + ((x^y)&1)) % 4];
    fill(c, {0,0,width,1}, rgb(0xffff00));
    fill(c, {width-1,0,1,height}, rgb(0x00ffff));
    fill(c, {0,height-1,width,1}, rgb(0xff00ff));
}
}
