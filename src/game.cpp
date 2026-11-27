#include "game.hpp"

#include <algorithm>

namespace galious {
namespace {

constexpr int enter_ticks = 28;
constexpr int invulnerability = 120;  // Placeholder; reference measured flicker, not hurt immunity.
constexpr int max_fall_speed = 4 * unit;

Rect body_at(int x, int y) {
    return {x - player_half * unit, y - player_height * unit,
            2 * player_half * unit, player_height * unit};
}

bool overlaps(const Rect& body, Rect box) {
    box = {box.x * unit, box.y * unit, box.w * unit, box.h * unit};
    return body.x < box.x + box.w && body.x + body.w > box.x &&
           body.y < box.y + box.h && body.y + body.h > box.y;
}

template <typename Clip>
void solids(const State& s, Clip clip) {
    for (const auto& stone : stones) clip(stone);
    for (size_t i = 0; i < targets.size(); ++i) {
        if (s.durability[i] != 0) clip(targets[i]);
    }
}

void move_x(State& s, int delta) {
    if (delta == 0) return;
    int next = std::clamp(s.x + delta, player_half * unit, (castle_width - player_half) * unit);
    solids(s, [&](const Rect& box) {
        if (overlaps(body_at(next, s.y), box)) {
            next = delta > 0 ? box.x * unit - player_half * unit
                             : (box.x + box.w + player_half) * unit;
        }
    });
    s.x = next;
}

void move_y(State& s, int delta) {
    if (delta == 0) return;
    int next = s.y + delta;
    if (next < (player_height + 32) * unit) {
        next = (player_height + 32) * unit;
        s.vy = 0;
    }
    s.grounded = false;
    solids(s, [&](const Rect& box) {
        if (overlaps(body_at(s.x, next), box)) {
            next = delta > 0 ? box.y * unit : (box.y + box.h + player_height) * unit;
            s.grounded = delta > 0;
            s.vy = 0;
        }
    });
    s.y = next;
}

void position_camera(State& s) {
    const int px = s.x / unit;
    s.room = static_cast<Room>(std::min(2, px / width));
    s.camera = std::clamp(px - width / 2, 0, castle_width - width);
}

void castle_step(State& s, uint8_t buttons, uint8_t pressed) {
    const int desired = !!(buttons & Right) - !!(buttons & Left);
    if (desired) s.face = desired;
    const bool ground_before_move = s.grounded;
    if ((pressed & Jump) && s.grounded && !s.hurt_walk) {
        s.vy = -4 * unit;
        s.grounded = false;
        s.air_direction = desired;
        s.short_cut = false;
    }
    if (!(buttons & Jump) && s.hero == Hero::Popolon && s.vy < -3 * unit && !s.short_cut) {
        s.vy = -3 * unit;
        s.short_cut = true;
    }
    // 60 Hz integer-only simulation. Airborne movement inherits takeoff direction.
    const int horizontal = s.hurt_walk ? s.hurt_direction
                         : s.grounded ? desired : s.air_direction;
    move_x(s, horizontal * unit);
    if (ground_before_move && s.grounded) s.air_direction = desired;
    move_y(s, s.grounded ? 1 : s.vy);
    if (!s.grounded) {
        const int gravity = s.short_cut ? 90 : s.hero == Hero::Popolon ? 64 : 73;
        s.vy = std::min(s.vy + gravity, max_fall_speed);
    } else {
        s.short_cut = false;
    }

    if ((pressed & Attack) && !s.swing && !s.hurt_walk) {
        s.swing = attack_ticks;
        s.struck = 0;
    }
    if (s.swing >= 4 && s.swing <= 7) {
        const int cx = s.x / unit;
        const Rect sword{(cx + (s.face > 0 ? player_half : -player_half - 19)) * unit,
                         s.y - 15 * unit, 19 * unit, 10 * unit};
        for (size_t i = 0; i < targets.size(); ++i) {
            const int flag = 1 << i;
            if (s.durability[i] && !(s.struck & flag) && overlaps(sword, targets[i])) {
                s.durability[i] = std::max(0, s.durability[i] - (s.hero == Hero::Popolon ? 3 : 1));
                s.struck |= flag;
            }
        }
    }

    if (!s.hurt) {
        for (const auto& hazard : hazards) {
            if (!overlaps(body_at(s.x, s.y), hazard)) continue;
            int& life = s.hp[static_cast<int>(s.hero)];
            if (--life == 0) {
                life = 5; // This practice slice has a respawn, not the FC death system.
                s.x = spawn_x * unit;
                s.y = spawn_y * unit;
                s.vy = s.air_direction = 0;
                s.grounded = true;
                s.hurt = invulnerability;
                s.hurt_walk = 0;
            } else {
                s.hurt = invulnerability;
                s.hurt_walk = 16;
                s.hurt_direction = s.x / unit < hazard.x + hazard.w / 2 ? -1 : 1;
                s.air_direction = s.hurt_direction;
                s.vy = -3 * unit;
                s.grounded = false;
                s.short_cut = false;
            }
            s.swing = 0;
            break;
        }
    }
    // No black screen or entity reset at a grid seam.
    position_camera(s);
}

}  // namespace

void step(State& s, uint8_t buttons) {
    const uint8_t pressed = buttons & ~s.previous;
    s.previous = buttons;
    ++s.tick;
    switch (s.mode) {
        case Mode::Title:
            if (pressed & (Start | Jump)) {
                const uint32_t tick = s.tick;
                s = State{};
                s.tick = tick;
                s.previous = buttons;
                s.mode = Mode::Entering;
                s.timer = enter_ticks;
            }
            return;
        case Mode::Entering:
            if (--s.timer == 0) s.mode = Mode::Castle;
            return;
        case Mode::SelectOpening:
            if (--s.timer == 0) s.mode = Mode::Select;
            return;
        case Mode::Select:
            if (pressed & Left) s.selected = Hero::Popolon;
            if (pressed & Right) s.selected = Hero::Aphrodite;
            if (pressed & Attack) s.selected = s.hero;  // cancel
            if (pressed & (Start | Jump | Attack)) {
                s.mode = Mode::SelectClosing;
                s.timer = switch_ticks;
            }
            return;
        case Mode::SelectClosing:
            if (--s.timer == 0) {
                s.hero = s.selected;
                s.mode = Mode::Castle;
            }
            return;
        case Mode::Castle:
            if (pressed & Start) {
                s.selected = Hero::Popolon;
                s.mode = Mode::SelectOpening;
                s.timer = menu_ticks;
                return;
            }
            if (s.swing) --s.swing;
            if (s.hurt) --s.hurt;
            if (s.hurt_walk) --s.hurt_walk;
            castle_step(s, buttons, pressed);
            return;
    }
}

Viewport integer_viewport(int pixels_w, int pixels_h) {
    const int scale = std::min(pixels_w / width, pixels_h / height);
    if (scale < 1) return {0, 0, 0, 0, 0};
    const int w = width * scale, h = height * scale;
    return {(pixels_w - w) / 2, (pixels_h - h) / 2, w, h, scale};
}

}  // namespace galious
