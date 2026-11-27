#pragma once

#include "game.hpp"

namespace galious {
constexpr uint16_t mobile_select = 1u << 8; // Frontend action; never passed to the core.

struct MobileButton {
    uint16_t bit;
    std::string_view label;
    Rect rect;
};
struct MobileLayout {
    Viewport canvas;
    std::array<MobileButton,9> buttons;
};

// Layout and hit boxes in physical pixels. pixel_ratio is backing pixels per UIKit point.
MobileLayout mobile_layout(Rect safe, double pixel_ratio);
uint16_t mobile_hit(const MobileLayout& layout, int x, int y);

class MobileTouches {
public:
    enum class Phase { Begin, Move, End };
    void event(Phase phase, int64_t device, int64_t finger, uint16_t bit);
    uint16_t consume(); // Pending edges survive a down/up pair between two ticks.
    uint16_t held() const;
    void clear();
private:
    struct Contact { bool active; int64_t device, finger; uint16_t bit; };
    std::array<Contact,16> contacts_{};
    uint16_t pending_ = 0;
};
} // namespace galious
