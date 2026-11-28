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

void draw_sprite(Canvas& c,const uint8_t* sprite,int w,int h,int center_x,int bottom) {
    int left=w,right=0,base=0;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(sprite[y*w+x]!=255) {
        left=std::min(left,x);right=std::max(right,x);base=y;
    }
    const int off_x=center_x-(left+right)/2,off_y=bottom-base-1;
    for(int y=std::max(0,-off_y);y<h&&y+off_y<height;++y)
        for(int x=std::max(left,-off_x);x<=right&&x+off_x<width;++x)
            if(sprite[y*w+x]!=255)c[(y+off_y)*width+x+off_x]=rom::rgb(sprite[y*w+x]);
}

void text(Canvas& c, int x, int y, std::string_view label, Color color, int size = 1) {
    for (char ch : label) {
        const auto glyph=pixel_glyph(ch);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (glyph[row] & (16 >> col))
                    fill(c, {x + col * size, y + row * size, size, size}, color);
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

void hero(Canvas& c, int x, int feet, Hero who, int face, int stride, int swing,const rom::Art* art=nullptr) {
    if(art) {
        const auto& pose=art->pose[(who==Hero::Aphrodite?4:0)+(swing?3:stride)];
        for(int y=0;y<rom::Art::hero_h;++y)for(int i=0;i<rom::Art::hero_w;++i) {
            const auto px=pose[y*rom::Art::hero_w+(face>0?i:rom::Art::hero_w-1-i)];
            if(px!=255)fill(c,{x-rom::Art::hero_w/2+i,feet-rom::Art::hero_h+y,1,1},rom::rgb(px));
        }
        return;
    }
    const auto cloth = who == Hero::Popolon ? sea : violet;
    const auto dark = who == Hero::Popolon ? rgb(0x327c7b) : rgb(0x9d526f);
    if(stride) --stride;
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

void draw_hud(Canvas& c,const std::array<int,2>& hp,int coins,int arrows,const rom::Art& original) {
    const auto* art=&original;
    auto names=art->hud_names;
    for(int hero_id=0;hero_id<2;++hero_id)for(int cell=0;cell<8;++cell) {
        const int col=(hero_id?12:2)+cell;
        names[32+col]=cell<hp[hero_id]?0x69:0x61;
        names[64+col]=0x61;
    }
    const auto counter=[&](int row,int value) {
        for(int i=2;i>=0;--i) {names[row*32+23+i]='0'+value%10;value/=10;}
    };
    counter(1,coins);counter(2,arrows);
    constexpr rom::Byte colors[]{0x0f,0x30,0x15,0x27};
    for(int i=0;i<96;++i)for(int y=0;y<8;++y)for(int x=0;x<8;++x) {
        const auto pixel=art->hud[names[i]][y*8+x];
        c[(i/32*8+y)*width+(i%32*8+x)]=rom::rgb(colors[pixel]);
    }
}
void level(Canvas& c,const State& s,const rom::Art* art) {
    const auto world=region(s.room);
    const bool forest=world==1;
    if(art) c.fill(rom::rgb(0x0f));
    else if(forest) forest_backdrop(c,s); else if(world==0) backdrop(c,s);
    else {
        constexpr Color tones[]{0,0,rgb(0x4c2526),rgb(0x3b2935),rgb(0x173e57),rgb(0x254842),rgb(0x312832)};
        c.fill(tones[world]);
        for(int y=35;y<226;y+=16)for(int x=0;x<width;x+=26) {
            const int offset=(y/16%2)*13;
            fill(c,{x-offset,y,23,2},shadow);
            fill(c,{x-offset,y+2,2,12},shadow);
            if((x+y+s.age/40)%3==0) fill(c,{x+5-offset,y+5,3,3},world==2?amber:muted);
        }
    }
    const int off=s.camera;
    const auto& space=room_spec(shared_castle(s.room)?Room::E5:s.room);
    auto wall=[&](Rect r,bool split=false){
        const auto [x,y,w,h]=r;
        if(art) {
            const int area=std::min(world,5);
            // Collision geometry and authored doors stay readable. Never paint
            // an original solid where the remake's geometry would let you fall.
            const auto& pixels=art->terrain[area][0];
            for(int dy=std::max(0,-y);dy<h&&y+dy<height;++dy)
                for(int dx=std::max(0,off-x);dx<w&&x-off+dx<width;++dx)
                    c[(y+dy)*width+x-off+dx]=rom::rgb(pixels[(dy%32)*32+dx%32]);
            if(split)fill(c,{x-off,y,w,1},gold);
            return;
        }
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
    if(s.bridge||(space.feature==Feature::Water&&s.has(Oar))) wall({107,207,42,9},true);
    if(space.feature==Feature::Bridge&&s.puppet_bridge) wall({118,212,103,8},true);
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
        if(e.lock==Lock::Harp&&s.has(Harp))for(int rung=4;rung<=22;rung+=4)fill(c,{x-7,y-rung,14,1},gold);
        if(region(e.to)!=world&&std::abs(e.x-player_x)<24&&std::abs(e.y-s.y/unit)<26) {
            const int destination=region(e.to);
            constexpr std::string_view names[]{"CASTLE","W1 FOREST","W2 VOLCANO","W3 GRAVE","W4 ICE","W5 RUINS","RESCUE"};
            const auto label=names[destination];
            text(c,std::clamp(x-static_cast<int>(label.size())*3,2,width-static_cast<int>(label.size())*6),y-37,label,trim);
        }
    }
    for(const auto& i:space.loot) if(!s.has(i.item)&&(!is_reward(i.item)||s.boss_key_visible())) {
        const int x=i.x-off,y=i.y;
        fill(c,{x-7,y-9,14,9},amber);
        fill(c,{x-5,y-12,10,4},gold);
        fill(c,{x-7,y-7,14,2},gold);
        fill(c,{x-2,y-9,4,5},pearl);
        if(i.price&&std::abs(i.x-player_x)<21) {
            const int price=loot_price(s,i);
            text(c,x-21,y-34,"UP "+std::to_string(price),gold);
        }
    }
    if(space.marker_x) {
        const int x=space.marker_x-off;
        fill(c,{x-8,199,16,8},edge);fill(c,{x-5,190,10,10},sea);
        fill(c,{x-2,193,4,4},ink);
        if(std::abs(player_x-space.marker_x)<24&&!s.arena_lock()&&!(boss_at(s.room)&&s.has(keys[boss_at(s.room)])))
            center(c,94,space.inscription,pearl);
    }
    constexpr Color enemy_colors[]{rgb(0x9b5c75),rgb(0x9b5c75),rgb(0xff7042),rgb(0xbe93af),rgb(0xa0eaff),rgb(0xb6bc56),rgb(0xd7dbe0)};
    const auto enemy_color=enemy_colors[world];
    for(size_t i=0;i<s.enemy_hp.size();++i) if(s.enemy_hp[i]) {
        const auto [x,y,w,h]=enemy_body(s,i);
        const auto flier=space.enemies[i].kind==EnemyKind::Bat;
        if(art) {
            // Each authored enemy role maps to an audited original actor in that
            // zone (the salvage area's Wraith takes the rescue effect artwork).
            const int group=world<2?world*2+static_cast<int>(flier):world+2;
            const int base=rom::stage_count(rom::enemy_art,rom::enemy_art+group);
            const int frame=base+s.age/8%rom::enemy_art[group].stages;
            draw_sprite(c,art->enemy[frame].data(),rom::Art::enemy_size,rom::Art::enemy_size,x-off+w/2,y+h);
            continue;
        }
        fill(c,{x-off,y+5,w,h-5},enemy_color);
        fill(c,{x+3-off,y+(flier?2:0),w-6,7},violet);
        fill(c,{x+4-off,y+5,2,2},ink);
        fill(c,{x+8-off,y+5,2,2},ink);
    }
    if(s.boss_intro) {
        const int phase=s.boss_intro/8%3;
        const Color flash=phase==0?gold:phase==1?violet:sea;
        const Rect seal{76,82,104,64};
        box(c,seal,flash);center(c,109,"THE SEAL AWAKENS",flash);
    }
    if(art&&s.boss_hp>0&&boss_at(s.room)) {
        const auto boss_sprite=[&](int frame,int x,int y) {
            draw_sprite(c,art->boss[frame].data(),rom::Art::boss_w,rom::Art::boss_h,x,y);
        };
        const auto h=dragon_head(s);
        const int phase=s.boss_age/12;
        const int first=rom::stage_count(rom::boss_art,rom::boss_art+world-1);
        if(world==1)for(int i=1;i<=5;++i) {
            const int x=h.x+h.w/2+(208-h.x-h.w/2)*i/5;
            const int y=h.y+h.h+(188-h.y-h.h)*i/5;
            boss_sprite(first+2,x,y);
        }
        if(world==4)for(int i=0;i<7&&i<s.boss_age/10;++i)
            boss_sprite(first+2+(i+phase)%2,222-i*20,92+i*11);
        const int frame=world==1||world==4?phase%2:world==2?phase%4:world==3?phase%7:4+phase%6;
        boss_sprite(first+frame,h.x+h.w/2,h.y+h.h);
    } else if(s.boss_hp>0&&boss_at(s.room)==1) {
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
    } else if(s.boss_hp>0&&boss_at(s.room)) {
        const auto h=dragon_head(s);
        const Color glint=s.boss_cooldown%2?pearl:enemy_color;
        if(world==2) {
            fill(c,{h.x+3,h.y,h.w-6,8},amber);
            for(int i=0;i<5;++i)fill(c,{h.x+2+i*6,h.y+7,4,12+(i%2)*4},glint);
            fill(c,{h.x+11,h.y+10,10,8},ink);
        } else if(world==3) {
            fill(c,{h.x,h.y+6,h.w,h.h-6},glint);
            fill(c,{h.x+4,h.y,h.w-8,8},amber);
            for(int i=1;i<=4;++i)fill(c,{h.x+i*5,h.y+9,2,3},ink);
        } else if(world==4) {
            for(int i=0;i<7;++i) {
                const int x=210-i*20,y=80+i*11;
                if(s.boss_age/10>=i) {fill(c,{x,y,24,12},edge);fill(c,{x+2,y+2,20,4},glint);}
            }
            fill(c,{h.x,h.y+3,h.w,h.h-3},glint);
            fill(c,{h.x+6,h.y+9,6,3},amber);
        } else {
            fill(c,{h.x+3,h.y,h.w-6,h.h},violet);
            fill(c,{h.x,h.y+9,h.w,14},glint);
            fill(c,{h.x+9,h.y+13,6,8},amber);
            const int orbit=s.boss_age%40;
            for(int i=0;i<4;++i) {
                const int xx=h.x+h.w/2+(i%2?1:-1)*(17+orbit/3);
                const int yy=h.y+13+(i<2?1:-1)*(12+orbit/4);
                fill(c,{xx-2,yy-2,5,5},amber);fill(c,{xx,yy-3,2,4},gold);
            }
        }
    }
    if(s.boss_hp>0) {
        constexpr int meter=70;
        fill(c,{157,40,meter,3},ink);
        fill(c,{157,40,std::max(1,meter*s.boss_hp/boss_spec(boss_at(s.room)).hp),3},violet);
    }
    if(s.room==Room::RescueVault) {
        fill(c,{194,194,26,12},amber);fill(c,{200,186,15,11},pearl);fill(c,{204,183,8,6},gold);
    }
    for(const auto& b:s.shots) if(b.ttl) {
        fill(c,{b.x/unit-off-4,b.y/unit,9,2},sea);
        fill(c,{b.x/unit-off+(b.vx>0?3:-5),b.y/unit-1,2,4},pearl);
    }
    for(const auto& b:s.bones) if(b.ttl) {
        const int x=b.x/unit,y=b.y/unit,w=b.split>0?9:5;
        fill(c,{x-w/2,y,w,2},b.split<0?sea:pearl);
        fill(c,{x-w/2,y-1,2,4},muted);
        fill(c,{x+w/2-1,y-1,2,4},muted);
    }
    if(space.feature==Feature::Dark&&!s.has(Candle)) {
        fill(c,{0,31,width,std::max(0,s.y/unit-71)},ink);
        fill(c,{0,31,std::max(0,player_x-32),195},ink);
        fill(c,{std::min(width,player_x+32),31,width,195},ink);
    }
    if(!s.hurt||(s.hurt/4)%2==0)
        hero(c,player_x-off,s.y/unit,s.hero,s.face,s.grounded&&(s.previous&(Left|Right))?1+(player_x/5)%2:0,s.swing>attack_ticks-attack_pose_ticks,art);
    if(art) {
        draw_hud(c,s.hp,s.coins,s.arrows,*art);
        fill(c,{0,24,width,7},rom::rgb(0x0f));
    } else {
        fill(c,{0,0,width,30},ink);
        fill(c,{0,30,width,1},edge);
        text(c,8,5,"POPOLON",s.hero==Hero::Popolon?sea:muted);
        text(c,78,5,"APHRODITE",s.hero==Hero::Aphrodite?violet:muted);
        for(int i=0;i<max_hp;++i) {
            fill(c,{8+i*6,16,4,5},i<s.hp[0]?sea:rock);
            fill(c,{78+i*6,16,4,5},i<s.hp[1]?violet:rock);
        }
        constexpr std::string_view zones[]{"CASTLE","FOREST","VOLCANO","GRAVE","ICE","RUINS","RESCUE"};
        text(c,149,5,zones[world],pearl);
        text(c,200,5,"C "+std::to_string(s.coins),gold);
        text(c,200,16,"R "+std::to_string(s.arrows),sea);
    }
    for(int w=0;w<=5;++w)if(s.has(keys[w]))fill(c,{178+w*3,art?26:21,2,3},w?sea:gold);
    fill(c,{0,226,width,14},ink);
#ifdef GALIOUS_IOS
    constexpr auto help="A JUMP  B SWORD  SELECT SAVE";
#else
    constexpr auto help="Z JUMP  X SWORD  C TOOL  ENTER HERO";
#endif
    center(c,230,s.notice.empty()?help:s.notice,s.notice.empty()?muted:gold);
}

void map_panel(Canvas& c,const State& s) {
    box(c,{30,57,196,153},gold);
    center(c,68,in_forest(s.room)?"FOREST MAP":"CASTLE MAP",gold);
    const int world=region(s.room);
    box(c,{24,56,208,148},gold);
    center(c,65,"WORLD CHART",gold);
    for(int i=0;i<static_cast<int>(Room::Count);++i) {
        auto r=static_cast<Room>(i);
        if(region(r)!=world)continue;
        const auto label=room_spec(r).label;
        const int row=(label[2]-'0')+(label.size()==4?9+label[3]-'0':0);
        const int x=(label[0]-'A')*17+34,y=(row-1)*10+78;
        fill(c,{x,y,14,8},r==s.room?gold:rock);
        if(s.has(Lamp)&&boss_at(r)&&s.tick/16%2==0) fill(c,{x+4,y+1,6,6},violet);
    }
    center(c,196,"RELEASE UP TO CLOSE",muted);
}

}  // namespace

std::array<uint8_t,7> pixel_glyph(char ch) {
    const int n = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= '0' && ch <= '9' ? ch - '0' + 26
                  : ch == '-' ? 36 : ch == '/' ? 37 : ch == '.' ? 38 : ch == '<' ? 39 : ch == '>' ? 40 : -1;
    return n>=0 ? alphabet[n] : std::array<uint8_t,7>{};
}

void draw(Canvas& c, const State& s,const rom::Art* art,bool legacy_label) {
    if (s.mode == Mode::Entering || s.mode == Mode::Travel) { c.fill(rgb(0)); return; }
    if(s.mode==Mode::Ending) {
        if(art) {
            const auto& page=art->ending[s.timer<250?0:1];
            std::transform(page.begin(),page.end(),c.begin(),[](auto px){return rom::rgb(px);});
            if(s.timer>=480)center(c,222,"START / TITLE",sea);
            return;
        }
        backdrop(c,s);box(c,{16,51,224,148},gold);
        center(c,70,s.timer<180?"PAMPERS IS SAFE":"THE FIVE SEALS ARE BROKEN",pearl);
        if(s.timer<180) {
            hero(c,91,140,Hero::Popolon,1,0,0);hero(c,162,140,Hero::Aphrodite,-1,0,0);
            fill(c,{117,126,22,14},amber);fill(c,{122,120,12,10},pearl);
            center(c,160,"THE FAMILY IS TOGETHER",sea);
        } else {
            center(c,105,"THE CASTLE LIGHTS RETURN",sea);
            center(c,128,"POPOLON AND APHRODITE",pearl);
            center(c,145,"KEEP WATCH OVER THE KINGDOM",pearl);
#ifdef GALIOUS_IOS
            center(c,178,s.timer<480?"THE END":"THE END / START TITLE",gold);
#else
            center(c,178,s.timer<480?"THE END":"THE END / ENTER TITLE",gold);
#endif
        }
        return;
    }
    if (s.mode == Mode::Title) {
        if(art) {
            std::transform(art->title.begin(),art->title.end(),c.begin(),[](auto px){return rom::rgb(px);});
#ifdef GALIOUS_IOS
            center(c,171,"START NEW / SELECT CONTINUE",sea);
#else
            center(c,171,"ENTER NEW / DOWN CONTINUE",sea);
            if(legacy_label)center(c,215,"F9 ENTER PASSWORD",muted);
#endif
            if(legacy_label)center(c,191,"DEMO MAP / REIMPORT FC ROM",gold);
            if(!s.notice.empty())center(c,228,s.notice,gold);
            return;
        }
        backdrop(c, s);
        box(c, {20,43,216,150}, edge);
        center(c, 56, "CASTLE FIELD NOTES", gold);
        center(c, 79, "GALIOUS FC", pearl, 3);
#ifdef GALIOUS_IOS
        center(c, 111, "IOS / THE FIVE WORLDS", muted);
#else
        center(c, 111, "MACOS / THE FIVE WORLDS", muted);
#endif
        hero(c, 110, 151, Hero::Popolon, 1, 0, 0);
        hero(c, 145, 151, Hero::Aphrodite, -1, 0, 0);
#ifdef GALIOUS_IOS
        center(c,171,"START NEW / SELECT CONTINUE",sea);
#else
        center(c,171,"ENTER NEW / DOWN CONTINUE",sea);
        center(c,215,"F9 ENTER PASSWORD",muted);
#endif
        if(legacy_label)center(c,191,"DEMO MAP / IMPORT FC ROM",gold);
        if(!s.notice.empty()) center(c,228,s.notice,gold);
        return;
    }
    level(c, s, art);
    if(s.mode==Mode::Dead) {box(c,{38,80,180,79},violet);center(c,99,"THE KNIGHT HAS FALLEN",violet);
#ifdef GALIOUS_IOS
        center(c,121,"START TITLE / SELECT CONTINUE",pearl);
#else
        center(c,121,"ENTER TITLE / DOWN CONTINUE",pearl);
#endif
        center(c,137,"> OTHER HERO TO ATHENA",pearl);return;}
    if (s.mode == Mode::Castle) return;
    const int panel_w = s.mode == Mode::SelectOpening ? 180 * (menu_ticks-s.timer)/menu_ticks
                      : s.mode == Mode::SelectClosing ? 180 * s.timer/switch_ticks : 180;
    if (panel_w > 0) box(c, {(width-panel_w)/2,132,panel_w,73}, gold);
    if (s.mode != Mode::Select) return;
    if((s.previous&Up)&&region(s.room)<6&&s.has(maps[region(s.room)])) {map_panel(c,s);return;}
    center(c, 143, "SELECT HERO", gold);
    text(c, 50, 162, s.selected == Hero::Popolon ? "> POPOLON" : "  POPOLON", sea);
    text(c, 130, 162, s.selected == Hero::Aphrodite ? "> APHRODITE" : "  APHRODITE", violet);
#ifdef GALIOUS_IOS
    center(c,180,"A CONFIRM / B CANCEL / UP MAP",muted);
    center(c,192,"TOOL / DN RING / UP+TOOL WING",sea);
#else
    center(c,180,"Z CONFIRM / X CANCEL / UP MAP",muted);
    center(c,192,"C TOOL / DN RING / UP+C WING",sea);
#endif
}

void draw_fc(Canvas& c,const fc::Map& map,const fc::Run& s,const rom::Art* art) {
    if(s.mode==Mode::Title||s.mode==Mode::Ending) {
        State presentation;
        presentation.mode=s.mode;presentation.timer=s.timer;presentation.tick=s.tick;presentation.notice=s.notice;
        draw(c,presentation,art);
        return;
    }
    c.fill(rom::rgb(0x0f));
    const auto w=s.here.world;
    const auto bg=map.background(w,fc::layout_variant(map,s),s.here.at.row,s.camera,s.tick,s.terrain);
    std::transform(bg.begin(),bg.end(),c.begin()+fc::hud_height*width,rom::rgb);
    for(const auto& lift:s.lifts)if(lift.id&&lift.at.row==s.here.at.row) {
        const int x=lift.at.x-s.camera,y=lift.at.y-fc::lift_foot_offset;
        fill(c,{x-16,y,32,2},gold);fill(c,{x-16,y+2,32,4},amber);
    }
    const auto& records=map.regions[w].objects;
    for(const auto& actor:s.actors) {
        const auto& o=records[actor.record];
        const int x=actor.x-s.camera,y=actor.y;
        if(o.id==2||o.id==3) {
            if(s.has(o.arg))continue;
            const auto top=actor.open?y-17:y-13;
            fill(c,{x-8,y-12,16,12},amber);
            fill(c,{x-8,top,16,4},gold);
            fill(c,{x-2,y-8,4,4},pearl);
        } else if(actor.hp&&o.id>=5&&o.id<=10) {
            const bool ammo=o.id<=7;
            fill(c,{x-4,y-9,8,6},ammo?amber:gold);
            fill(c,{x-2,y-8,4,2},pearl);
        } else if(actor.hp&&o.id>=0x10) {
            if(art&&fc::is_boss(w,o.id)) {
                const int start=rom::stage_count(rom::boss_art,rom::boss_art+w-1);
                const int pose=s.boss_age/12%rom::boss_art[w-1].stages;
                draw_sprite(c,art->boss[start+pose].data(),rom::Art::boss_w,rom::Art::boss_h,
                            x,y+rom::Art::boss_h/2);
                fill(c,{157,40,70*actor.hp/std::max(1,o.hp),3},violet);
            } else {
                int base=0;
                const rom::ActorArt* found=nullptr;
                for(const auto& candidate:rom::enemy_art) {
                    if(candidate.world==w&&candidate.object==o.id) {found=&candidate;break;}
                    base+=candidate.stages;
                }
                if(art&&found)draw_sprite(c,art->enemy[base+actor.age/12%found->stages].data(),
                                          rom::Art::enemy_size,rom::Art::enemy_size,x,y+rom::Art::enemy_size/2);
                else {fill(c,{x-5,y-10,10,9},violet);fill(c,{x-2,y-8,4,2},pearl);}
            }
        } else if(o.id==0x0f&&fc::is_rescue(map,s)) {
            fill(c,{x-4,y-8,8,7},pearl);fill(c,{x-2,y-11,4,4},gold);
        }
    }
    if(s.key_visible)fill(c,{640-s.camera-5,s.key_y-7,10,7},gold);
    for(const auto& b:s.projectiles)if(b.ttl)fill(c,{b.x-s.camera-3,b.y,7,2},pearl);
    for(const auto& t:s.tools)if(t.kind!=fc::ToolShot::None) {
        const int x=t.x-s.camera,y=t.y256>>8;
        if(t.kind==fc::ToolShot::Blast) {
            const auto radius=3+(t.age%16)/2;
            fill(c,{x-radius,y-1,2*radius+1,3},pearl);
            fill(c,{x-1,y-radius,3,2*radius+1},gold);
        } else fill(c,{x-3,y-3,7,6},t.kind==fc::ToolShot::Balloon?amber:gold);
    }
    const auto& at=s.here.at;
    if(!s.hurt||(s.hurt/4)%2==0)
        hero(c,at.x-s.camera,at.y,s.hero,s.face,(s.previous&(Left|Right|Up|Down))?1+(s.tick/5)%2:0,
            s.swing>attack_ticks-attack_pose_ticks,art);
    const int cap=fc::vitality_capacity(s.inventory);
    // Present vitality in the existing 8-cell HUD without widening the bands.
    const std::array<int,2> bars{(s.hp[0]*8+cap-1)/cap,(s.hp[1]*8+cap-1)/cap};
    if(art)draw_hud(c,bars,s.coins,s.arrows,*art);
    else {
        text(c,8,5,"POPOLON",sea);text(c,82,5,"APHRODITE",violet);
        for(int i=0;i<bars[0];++i)fill(c,{8+i*6,16,4,5},sea);
        for(int i=0;i<bars[1];++i)fill(c,{82+i*6,16,4,5},violet);
    }
    if(!s.notice.empty())center(c,34,s.notice,gold);
    if(s.service>=0) {
        const int id=map.regions[w].services[s.service].parameters[0];
        box(c,{42,141,172,55},gold);
        center(c,151,id==7?"TRADER":id==8?"CHECKPOINT SHRINE":"SHRINE",gold);
        if(id==7) {
            const auto cost=map.regions[w].services[s.service].prices[static_cast<unsigned>(s.hero)];
            center(c,163,"COST " + std::to_string(cost),sea);
        }
        center(c,178,"A: CONFIRM  B: LEAVE",pearl);
    }
    if(s.mode==Mode::Select||s.mode==Mode::SelectClosing||s.mode==Mode::SelectOpening) {
        box(c,{38,130,180,69},gold);center(c,143,"SELECT HERO",gold);
        text(c,50,162,s.selected==Hero::Popolon?"> POPOLON":"  POPOLON",sea);
        text(c,130,162,s.selected==Hero::Aphrodite?"> APHRODITE":"  APHRODITE",violet);
    } else if(s.mode==Mode::Dead) {
        box(c,{34,83,188,70},violet);center(c,99,"THE KNIGHT HAS FALLEN",violet);
        center(c,125,"DOWN CONTINUE / START TITLE",pearl);
    }
}

void draw_password(Canvas& c,std::string_view code,std::string_view error) {
    box(c,{31,72,194,95},gold);center(c,85,"ENTER G3 OR G2 PASSWORD",gold);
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
