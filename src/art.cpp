#include "art.hpp"

#include <algorithm>
#include <string_view>
#include <string>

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

void forest_backdrop(Canvas& c,const State& s) {
    c.fill(rgb(0x111f24));
    fill(c,{0,128,width,112},rgb(0x202c2b));
    const auto n=static_cast<int>(s.room);
    for(int x=(n*7)%23-22;x<width;x+=28) {
        const int y=70+((x+280+n*9)%43);
        fill(c,{x+7,y,3,139},rgb(0x303c3a));
        fill(c,{x-3,y+16,22,8},rgb(0x253f40));
        fill(c,{x-10,y,27,9},rgb(0x2d4846));
        fill(c,{x-5,y-7,17,7},rgb(0x2d4846));
        fill(c,{x+11,y+22,7,3},rgb(0x384d46));
    }
    for(int x=7;x<width;x+=19) {
        const int y=180+(x*n)%18;
        fill(c,{x,y,2,2},(s.age+x)%110<28?gold:rgb(0x787657));
        fill(c,{x+3,y+14,4,1},rgb(0x556251));
    }
}

void level(Canvas& c,const State& s) {
    const bool forest=in_forest(s.room);
    if(forest) forest_backdrop(c,s); else backdrop(c,s);
    const int off=s.camera;
    const auto& space=room_spec(shared_castle(s.room)?Room::E5:s.room);
    auto wall=[&](Rect r,bool split=false){
        const auto [x,y,w,h]=r;
        const auto surface=forest?rgb(0x567d68):edge;
        fill(c,{x-off,y,w,h},split?amber:forest?rgb(0x3d5350):rock);
        fill(c,{x-off,y,w,2},split?gold:surface);
        fill(c,{x-off,y+h-2,w,2},ink);
        for(int t=x+1;t<x+w;t+=16) {
            fill(c,{t-off,y+3,1,h-5},shadow);
            fill(c,{t+3-off,y+4,5,1},surface);
        }
    };
    for(auto r:space.blocks) wall(r);
    if(s.block_hp) wall(space.breakable,true);
    if(s.bridge) wall({107,207,42,9},true);
    for(auto r:space.hazards)
        for(int x=r.x;x<r.x+r.w;x+=4)
            for(int y=0;y<r.h;++y) fill(c,{x+1-off-y/2,r.y+y,1+y,1},y<2?gold:amber);
    const int player_x=s.x/unit;
    for(const auto& e:space.exits) {
        const int x=e.x-off,y=e.y;
        const Color trim=e.lock==Lock::None?muted:gold;
        fill(c,{x-10,y-26,20,26},ink);
        fill(c,{x-8,y-24,16,2},trim);
        fill(c,{x-10,y-23,2,23},trim);
        fill(c,{x+8,y-23,2,23},trim);
        fill(c,{x-6,y-5,12,2},trim);
        const std::string_view key=e.button==Up?"UP":e.button==Down?"DN":e.button==Left?"<":">";
        text(c,x-(key.size()==1?2:5),y-19,key,trim);
        if(std::abs(e.x-player_x)<24&&std::abs(e.y-s.y/unit)<26) {
            text(c,std::clamp(x-8,2,232),y-37,room_spec(e.to).label,trim);
        }
    }
    for(const auto& i:space.loot) if(!s.has(i.item)&&(i.item!=BossKey||s.boss_hp==-1)) {
        const int x=i.x-off,y=i.y;
        fill(c,{x-7,y-9,14,9},amber);
        fill(c,{x-5,y-12,10,4},gold);
        fill(c,{x-7,y-7,14,2},gold);
        fill(c,{x-2,y-9,4,5},pearl);
        if(i.price&&std::abs(i.x-player_x)<21) {
            const int price=i.item==Necklace&&s.hero==Hero::Popolon?270:i.price;
            text(c,x-21,y-34,"UP "+std::to_string(price),gold);
        }
    }
    if(space.marker_x) {
        const int x=space.marker_x-off;
        fill(c,{x-8,199,16,8},edge);fill(c,{x-5,190,10,10},sea);
        fill(c,{x-2,193,4,4},ink);
        if(std::abs(player_x-space.marker_x)<24&&!s.arena_lock()&&!(s.has(BossKey)&&s.room==Room::W1E3))
            center(c,94,space.inscription,pearl);
    }
    const auto enemy_color=rgb(0x9b5c75);
    for(size_t i=0;i<s.enemy_hp.size();++i) if(s.enemy_hp[i]) {
        const auto [x,y,w,h]=enemy_body(s,i);
        const auto flier=space.enemies[i].kind==EnemyKind::Bat;
        fill(c,{x-off,y+5,w,h-5},enemy_color);
        fill(c,{x+3-off,y+(flier?2:0),w-6,7},violet);
        fill(c,{x+4-off,y+5,2,2},ink);
        fill(c,{x+8-off,y+5,2,2},ink);
    }
    if(s.arena_lock()) {
        auto h=dragon_head(s);
        for(int x=191;x<=233;x+=10) {
            fill(c,{x,148-(x%3)*3,8,43},pearl);
            fill(c,{x,175,4,24},muted);
        }
        for(int i=0;i<5;++i) {
            const int x=h.x+23+i*(205-h.x-23)/5,y=h.y+6+i*(151-h.y)/5;
            fill(c,{x,y,10,8},muted);fill(c,{x+1,y,8,2},pearl);
        }
        fill(c,{h.x+6,h.y,h.w-7,15},s.boss_cooldown%2?gold:pearl);
        fill(c,{h.x,h.y+10,h.w-4,9},muted);
        fill(c,{h.x+7,h.y+5,8,5},ink);fill(c,{h.x+7,h.y+6,3,3},amber);
        for(int i=0;i<s.boss_hp;++i) fill(c,{164+i*11,40,9,3},violet);
    }
    for(const auto& b:s.shots) if(b.ttl) {
        fill(c,{b.x/unit-off-4,b.y/unit,9,2},sea);
        fill(c,{b.x/unit-off+(b.vx>0?3:-5),b.y/unit-1,2,4},pearl);
    }
    for(const auto& b:s.bones) if(b.ttl) {
        const int x=b.x/unit,y=b.y/unit,w=b.split?9:5;
        fill(c,{x-w/2,y,w,2},pearl);
        fill(c,{x-w/2,y-1,2,4},muted);
        fill(c,{x+w/2-1,y-1,2,4},muted);
    }
    if(!s.hurt||(s.hurt/4)%2==0)
        hero(c,player_x-off,s.y/unit,s.hero,s.face,s.grounded&&(s.previous&(Left|Right))?(player_x/5)%2:0,s.swing);
    fill(c,{0,0,width,30},ink);
    fill(c,{0,30,width,1},edge);
    text(c,8,5,"POPOLON",s.hero==Hero::Popolon?sea:muted);
    text(c,78,5,"APHRODITE",s.hero==Hero::Aphrodite?violet:muted);
    for(int i=0;i<max_hp;++i) {
        fill(c,{8+i*6,16,4,5},i<s.hp[0]?sea:rock);fill(c,{78+i*6,16,4,5},i<s.hp[1]?violet:rock);
    }
    text(c,149,5,forest?"FOREST":"CASTLE",pearl);
    text(c,149,16,room_spec(s.room).label,gold);
    text(c,200,5,"C "+std::to_string(s.coins),gold);
    text(c,200,16,"R "+std::to_string(s.arrows),sea);
    if(s.has(CastleKey)) fill(c,{174,18,3,3},gold);
    if(s.has(BossKey)) fill(c,{180,18,3,3},violet);
    fill(c,{0,226,width,14},ink);
    center(c,230,s.notice.empty()?"Z JUMP  X SWORD  C ARROW  ENTER HERO":s.notice,s.notice.empty()?muted:gold);
}

void map_panel(Canvas& c,const State& s) {
    box(c,{30,57,196,153},gold);
    center(c,68,in_forest(s.room)?"FOREST MAP":"CASTLE MAP",gold);
    const bool forest=in_forest(s.room);
    for(int i=0;i<static_cast<int>(Room::Count);++i) {
        auto r=static_cast<Room>(i);
        if(in_forest(r)!=forest)continue;
        const auto label=room_spec(r).label;
        const int x=(label[0]-'A')*17+54,y=(label[2]-'1')*15+83;
        fill(c,{x,y,14,12},r==s.room?gold:rock);
        if(r==Room::W1E3) fill(c,{x+4,y+3,6,6},violet);
    }
    center(c,196,"RELEASE UP TO CLOSE",muted);
}

}  // namespace

void draw(Canvas& c, const State& s) {
    if (s.mode == Mode::Entering || s.mode == Mode::Travel) { c.fill(rgb(0)); return; }
    if (s.mode == Mode::Title) {
        backdrop(c, s);
        box(c, {20,43,216,150}, edge);
        center(c, 56, "CASTLE FIELD NOTES", gold);
        center(c, 79, "GALIOUS FC", pearl, 3);
        center(c, 111, "MACOS / M2 FOREST", muted);
        hero(c, 110, 151, Hero::Popolon, 1, 0, 0);
        hero(c, 145, 151, Hero::Aphrodite, -1, 0, 0);
        center(c, 171, "ENTER NEW / DOWN CONTINUE", sea);
        center(c, 215, "F9 ENTER PASSWORD", muted);
        if(!s.notice.empty()) center(c,228,s.notice,gold);
        return;
    }
    level(c, s);
    if(s.mode==Mode::Dead) {box(c,{38,80,180,79},violet);center(c,99,"THE KNIGHT HAS FALLEN",violet);
        center(c,121,"ENTER TITLE / DOWN CONTINUE",pearl);return;}
    if (s.mode == Mode::Castle) return;
    const int panel_w = s.mode == Mode::SelectOpening ? 180 * (menu_ticks-s.timer)/menu_ticks
                      : s.mode == Mode::SelectClosing ? 180 * s.timer/switch_ticks : 180;
    if (panel_w > 0) box(c, {(width-panel_w)/2,132,panel_w,73}, gold);
    if (s.mode != Mode::Select) return;
    if((s.previous&Up)&&s.has(in_forest(s.room)?ForestMap:CastleMap)) {map_panel(c,s);return;}
    center(c, 143, "SELECT HERO", gold);
    text(c, 50, 162, s.selected == Hero::Popolon ? "> POPOLON" : "  POPOLON", sea);
    text(c, 130, 162, s.selected == Hero::Aphrodite ? "> APHRODITE" : "  APHRODITE", violet);
    center(c,180,"Z CONFIRM / X CANCEL / UP MAP",muted);
    if(s.has(Ring)&&in_forest(s.room)) center(c,192,"DOWN / ANGEL RING",sea);
}

void draw_password(Canvas& c,std::string_view code,std::string_view error) {
    box(c,{31,72,194,95},gold);center(c,85,"ENTER G2 PASSWORD",gold);
    center(c,106,code,pearl);center(c,129,"ENTER LOAD / ESC CANCEL",muted);
    if(!error.empty()) center(c,149,error,violet);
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
