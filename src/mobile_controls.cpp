#include "mobile_controls.hpp"
#include <algorithm>

namespace galious {
MobileLayout mobile_layout(Rect safe, double pixel_ratio) {
    const int gap = std::max(0,std::min({static_cast<int>(8*pixel_ratio),safe.w/12,safe.h/12}));
    const int size = std::max(0,std::min({static_cast<int>(50*pixel_ratio),(safe.w-3*gap)/6,(safe.h-2*gap)/3}));
    auto game = integer_viewport(safe.w,safe.h);
    const bool portrait = safe.h > safe.w;
    if (portrait) {
        const auto above = integer_viewport(safe.w,safe.h-3*size-2*gap);
        if (above.scale) game = above;
    }
    game.x += safe.x;
    game.y += safe.y;
    // On a wide screen the two control clusters fit in the pillarboxes. On narrow
    // landscape windows use the same edge anchors with a translucent overlay.
    const int lx = safe.x + gap, rx = safe.x + safe.w - gap - 3*size;
    const int y = safe.y + safe.h - gap - 3*size;
    auto button = [size,y](uint16_t bit, std::string_view label, int x, int col, int row) {
        return MobileButton{bit,label,{x+col*size,y+row*size,size,size}};
    };
    return {game,{{button(Up,"^",lx,1,0),button(Left,"<",lx,0,1),button(Right,">",lx,2,1),button(Down,"V",lx,1,2),
                   button(Shoot,"TOOL",rx,0,0),button(Start,"START",rx,1,0),button(mobile_select,"SELECT",rx,2,0),
                   button(Attack,"B",rx,0,2),button(Jump,"A",rx,2,2)}}};
}

uint16_t mobile_hit(const MobileLayout& layout, int x, int y) {
    for (const auto& b : layout.buttons) {
        const auto r=b.rect;
        if (x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h) return b.bit;
    }
    return 0;
}

uint16_t MobileTouches::held() const {
    uint16_t bits=0;
    for (const auto& t : contacts_) if (t.active) bits|=t.bit;
    return bits;
}

void MobileTouches::event(Phase phase, int64_t device, int64_t finger, uint16_t bit) {
    Contact* slot=nullptr;
    Contact* free=nullptr;
    for (auto& t : contacts_) {
        if (t.active && t.device==device && t.finger==finger) {slot=&t; break;}
        if (!t.active && !free) free=&t;
    }
    if (phase==Phase::End) {if (slot) *slot={}; return;}
    if (!slot && phase==Phase::Begin) slot=free;
    if (!slot) return; // E.g. a stale motion after clear/rotation.
    pending_|=bit&~held();
    *slot={true,device,finger,bit};
}

uint16_t MobileTouches::consume() {
    const auto bits=held()|pending_;
    pending_=0;
    return bits;
}
void MobileTouches::clear() {contacts_.fill({}); pending_=0;}
} // namespace galious
