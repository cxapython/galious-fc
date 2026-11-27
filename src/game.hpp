#pragma once

#include <array>
#include <cstdint>
#include <tuple>

namespace galious {

constexpr int width = 256, height = 240, hz = 60, unit = 256;
constexpr int castle_width = 3 * width;
constexpr int player_half = 6, player_height = 22;
constexpr int spawn_x = 384, spawn_y = 96;
constexpr int attack_ticks = 9, menu_ticks = 16, switch_ticks = 14;

enum Button : uint8_t { Left = 1, Right = 2, Jump = 4, Attack = 8, Start = 16 };
enum class Mode { Title, Entering, Castle, SelectOpening, Select, SelectClosing };
enum class Hero { Popolon, Aphrodite };
enum class Room { D5, E5, F5 };

struct Rect { int x, y, w, h; };

// Completely original practice layout; only the three room labels and topology
// come from the reference index. Coordinates are world pixels.
inline constexpr std::array<Rect, 10> stones{{
    {0,96,548,16}, {578,96,190,16}, {0,114,768,18},
    {0,163,768,10}, {0,212,768,28}, {0,132,16,80}, {752,132,16,80},
    {90,139,64,7}, {355,142,46,7}, {662,136,60,7}
}};
inline constexpr std::array<Rect, 3> targets{{{85,77,13,19}, {302,77,13,19}, {617,77,13,19}}};
inline constexpr std::array<Rect, 2> hazards{{{192,90,17,6}, {711,90,16,6}}};
inline constexpr std::array<int, 3> pristine_targets{{3, 1, 3}};

struct State {
    uint32_t tick = 0;
    Mode mode = Mode::Title;
    Hero hero = Hero::Popolon;
    Hero selected = Hero::Popolon;
    Room room = Room::E5;
    int x = spawn_x * unit, y = spawn_y * unit; // centre horizontally, feet vertically
    int vy = 0, air_direction = 0, face = 1;
    bool grounded = true;
    bool short_cut = false;
    int camera = width;                        // world pixels, intentionally integral
    int timer = 0;
    int swing = 0, struck = 0;
    int hurt = 0, hurt_walk = 0, hurt_direction = 0;
    std::array<int, 2> hp{{5, 5}};
    std::array<int, 3> durability = pristine_targets;
    uint8_t previous = 0;

    auto fields() const {
        return std::tie(tick, mode, hero, selected, room, x, y, vy, air_direction, face,
                        grounded, short_cut, camera, timer, swing, struck, hurt, hurt_walk,
                        hurt_direction, hp, durability, previous);
    }
};

void step(State& state, uint8_t buttons);

struct Viewport { int x, y, w, h, scale; };
Viewport integer_viewport(int pixels_w, int pixels_h);

}  // namespace galious
