#include "game.hpp"

#include <algorithm>
#include <cstdlib>

namespace galious {
namespace {
constexpr int enter_ticks=28, max_fall=5*unit;
constexpr int short_pop[]{0,0,3,5,7,8,9,10,10,10,10,10,9,8,7,5,3,0};
constexpr int long_pop[]{0,4,8,12,16,20,24,28,32,36,40,44,48,52,56,60,64,67,69,71,72,73,74,74,74,74,74,73,72,71,69,67,64,59,54,49,44,39,34,29,24,19,14,9,4,0};
constexpr int aph_jump[]{0,4,8,12,16,20,24,28,32,36,40,44,48,51,53,55,56,57,58,58,58,58,58,57,56,55,53,51,48,43,38,33,28,23,18,13,8,3,0};
constexpr Rect river_bridge{107,207,42,9};

bool intersects(Rect a, Rect b) {
    return a.x < b.x+b.w && a.x+a.w>b.x && a.y<b.y+b.h && a.y+a.h>b.y;
}
Rect body(const State& s) {return {s.x/unit-player_half,s.y/unit-player_height,2*player_half,player_height};}
Rect fixed(Rect r) {return {r.x*unit,r.y*unit,r.w*unit,r.h*unit};}
Rect body_q(int x,int y) {return {x-player_half*unit,y-player_height*unit,2*player_half*unit,player_height*unit};}
const RoomSpec& space(const State& s) {return room_spec(shared_castle(s.room)?Room::E5:s.room);}

void setup_locals(State& s) {
    s.age=0; s.encounter_locale=0; s.block_hp=space(s).breakable.w?3:0;
    s.enemy_hp.fill(0); s.enemy_cooldown.fill(0);
    const auto& es=space(s).enemies;
    for(size_t i=0;i<es.size();++i) s.enemy_hp[i]=es[i].hp;
    s.chant=0; s.boss_age=0; s.boss_hp=0; s.boss_cooldown=0;
    s.chanting=false; s.bridge=false; s.shots={}; s.bones={};
}
void position_camera(State& s) {
    if(shared_castle(s.room)) {
        const int px=s.x/unit;
        s.room=static_cast<Room>(std::min(2,px/width));
        s.camera=std::clamp(px-width/2,0,castle_width-width);
    } else s.camera=0;
}
void arrive(State& s) {
    s.room=s.destination; s.x=s.arrival_x*unit; s.y=s.arrival_y*unit;
    s.vy=0; s.grounded=true; s.jump_age=-1; s.air_direction=0;
    s.hurt_walk=0; s.swing=0; s.struck=0;
    s.mode=Mode::Castle; setup_locals(s); position_camera(s);
    if(s.room==Room::F7&&s.has(BossKey)) {s.returned=true;announce(s,"WORLD 1 CLEAR / CASTLE");s.event=Event::Chime;}
}
void travel(State& s,Room r,int x,int y) {
    s.destination=r; s.arrival_x=x; s.arrival_y=y;
    s.mode=Mode::Travel; s.timer=transition_ticks; s.event=Event::Door;
}

template<class Action> void solids(const State& s,Action apply) {
    for(auto r:space(s).blocks) apply(r);
    if(s.block_hp) apply(space(s).breakable);
    if(s.bridge) apply(river_bridge);
}
void move_x(State& s,int delta) {
    if(!delta) return;
    const int limit=shared_castle(s.room)?castle_width:width;
    int next=std::clamp(s.x+delta,player_half*unit,(limit-player_half)*unit);
    solids(s,[&](Rect r){
        if(intersects(body_q(next,s.y),fixed(r))) {
            const int wall=delta>0?(r.x-player_half)*unit:(r.x+r.w+player_half)*unit;
            next=delta>0?std::min(next,wall):std::max(next,wall);
        }
    });
    s.x=next;
}
void move_y(State& s,int delta) {
    if(!delta) return;
    int next=s.y+delta;
    s.grounded=false;
    if(next<(player_height+31)*unit) {
        next=(player_height+31)*unit; s.jump_age=-1; s.vy=0;
    }
    solids(s,[&](Rect r){
        if(intersects(body_q(s.x,next),fixed(r)) || (delta>0 && next==r.y*unit &&
           s.x+player_half*unit>r.x*unit && s.x-player_half*unit<(r.x+r.w)*unit)) {
            const int wall=delta>0?r.y*unit:(r.y+r.h+player_height)*unit;
            next=delta>0?std::min(next,wall):std::max(next,wall);
            s.grounded=delta>0; s.jump_age=-1; s.vy=0;
        }
    });
    s.y=next;
}
void movement(State& s,uint8_t buttons,uint8_t pressed) {
    const int direction=!!(buttons&Right)-!!(buttons&Left);
    if(direction) s.face=direction;
    const bool on_ground=s.grounded;
    if((pressed&Jump)&&on_ground&&!s.hurt_walk&&!s.chanting) {
        s.jump_age=0; s.held_jump=0; s.jump_origin=s.y;
        s.grounded=false; s.air_direction=direction;
        s.event=Event::Jumped;
    }
    move_x(s,s.hurt_walk?s.hurt_direction*unit:(s.grounded?direction:s.air_direction)*unit);
    if(s.jump_age>=0) {
        const int frame=s.jump_age++;
        // Offset 0 is level. Select the sampled short or long trajectory at
        // offset 1, before the first displacement. For intermediate releases,
        // keep current height and transition to gravity without teleporting.
        if(frame==1) s.held_jump=!!(buttons&Jump);
        const bool is_pop=s.hero==Hero::Popolon;
        const int* profile=!is_pop?aph_jump:s.held_jump?long_pop:short_pop;
        const int len=!is_pop?static_cast<int>(std::size(aph_jump)):s.held_jump?
            static_cast<int>(std::size(long_pop)):static_cast<int>(std::size(short_pop));
        if(frame<len && !(is_pop&&s.held_jump&&frame>2&&frame<23&&!(buttons&Jump))) {
            s.vy=s.jump_origin-profile[frame]*unit-s.y;
            move_y(s,s.vy);
            return;
        }
        if(frame<len) s.vy=std::max(s.vy,-2*unit);
        s.jump_age=-1;
    }
    s.vy=std::min(max_fall,s.vy+unit/3);
    move_y(s,s.vy);
    if(on_ground&&!s.grounded) s.air_direction=direction;
}

bool close(const State& s,int x,int y,int range=15) {
    return std::abs(s.x/unit-x)<=range&&std::abs(s.y/unit-y)<=5&&s.grounded;
}
void damage(State& s,int knockback) {
    if(s.hurt) return;
    int& hp=s.hp[static_cast<size_t>(s.hero)];
    --hp;
    s.event=Event::Hurt; s.hurt=immunity_ticks; s.hurt_walk=12; s.hurt_direction=knockback;
    s.jump_age=-1; s.vy=-2*unit; s.grounded=false;
    if(!hp) {s.event=Event::Defeat;s.mode=Mode::Dead; s.timer=40;}
}

void pickup(State& s,const Loot& i) {
    int price=i.price;
    if(i.item==Necklace&&s.hero==Hero::Popolon) price=270;
    if(price && s.coins<price) {announce(s,"NEED MORE COINS");return;}
    s.coins-=price; s.items|=flag(i.item);
    if(i.item==Arrow) s.arrows=20;
    if(i.item==HolyWater) s.hp={max_hp,max_hp};
    announce(s,item_name(i.item)); s.event=Event::Pickup;
}
void update_loot(State& s,uint8_t pressed) {
    for(auto i:space(s).loot) if(!s.has(i.item)&&close(s,i.x,i.y,11)) {
        if(i.item==BossKey&&s.boss_hp!=-1) continue;
        if(i.price && !(pressed&Up)) continue;
        pickup(s,i);
    }
}

bool open_exit(State& s,uint8_t buttons,uint8_t pressed) {
    if(s.arena_lock()) return false;
    for(const auto& e:space(s).exits) {
        const auto b=e.button==Left||e.button==Right?buttons:pressed;
        if(!(b&e.button)||!close(s,e.x,e.y,e.button==Left||e.button==Right?9:15)) continue;
        if(e.lock==Lock::Key && !s.has(CastleKey)) {announce(s,"GREAT KEY REQUIRED");return false;}
        if(e.lock==Lock::Mine) {announce(s,"MINE REQUIRED / LATER WORLD");return false;}
        if(e.lock==Lock::Sword&&!s.has(MongolianSword)) {announce(s,"MONGOLIAN SWORD REQUIRED");return false;}
        travel(s,e.to,e.arrive_x,e.arrive_y);return true;
    }
    return false;
}

void cast_bone(State& s,int x,int y,int vx,int vy,int split) {
    for(auto& b:s.bones) if(!b.ttl) {b={x,y,vx,vy,150,split};return;}
}
Rect bolt_rect(const Bolt& b,int extent) {return {b.x/unit-extent,b.y/unit-2,extent*2,5};}
void break_bone(State& s,Bolt& b) {
    const int x=b.x,y=b.y,split=b.split;
    b.ttl=0;
    if(split) {cast_bone(s,x,y,-unit,-2*unit,0);cast_bone(s,x,y,unit,-2*unit,0);}
}
void strike(State& s,Rect reach,bool arrow) {
    const auto mask=[&](int target){return arrow?false:(s.struck&(1<<target))!=0;};
    const auto latch=[&](int target){if(!arrow)s.struck|=1<<target;};
    if(!arrow&&s.block_hp&&s.has(MongolianSword)&&!mask(2)&&intersects(reach,space(s).breakable)) {
        s.block_hp-=s.hero==Hero::Popolon?std::min(2,s.block_hp):1; latch(2); s.event=Event::Hit;
    }
    for(size_t i=0;i<s.enemy_hp.size();++i) if(s.enemy_hp[i]&&!s.enemy_cooldown[i]&&!mask(static_cast<int>(i)) &&
         intersects(reach,enemy_body(s,i))) {
        --s.enemy_hp[i]; s.enemy_cooldown[i]=10; latch(static_cast<int>(i)); s.event=Event::Hit;
        if(!s.enemy_hp[i]) {s.coins=std::min(999,s.coins+10);announce(s,"10 COINS");}
        if(arrow) return;
    }
    for(size_t i=0;i<s.bones.size();++i) {
        auto& b=s.bones[i]; const int tag=4+static_cast<int>(i);
        if(b.ttl&&!mask(tag)&&intersects(reach,bolt_rect(b,5))) {
            latch(tag); break_bone(s,b); s.event=Event::Hit; if(arrow) return;
        }
    }
    if(s.arena_lock()&&!s.boss_cooldown&&!mask(3)&&intersects(reach,dragon_head(s))) {
        latch(3); --s.boss_hp; s.boss_cooldown=20; s.event=Event::Hit;
        if(!s.boss_hp) {s.boss_hp=-1;s.bones={};s.event=Event::Chime;announce(s,"BOSS DOWN / TAKE THE KEY");}
    }
}
void update_boss(State& s,uint8_t& pressed) {
    if(s.room!=Room::W1E3||s.has(BossKey)) return;
    if(!s.boss_hp&& (pressed&Up) && close(s,room_spec(s.room).marker_x,207)) {
        s.chanting=true; s.chant=0; announce(s,"A A A B B B / Z Z Z X X X");
    }
    if(s.chanting) {
        const auto p=pressed&(Jump|Attack); pressed&=~(Jump|Attack);
        if(p) {
            const int want=s.chant<3?Jump:Attack;
            if(p!=want) {s.chant=0; announce(s,"RITE RESET / A A A B B B");}
            else if(++s.chant==6) {
                s.chanting=false;s.boss_hp=6;s.boss_age=0;s.event=Event::BossAwake;announce(s,"BONE DRAGON");
            }
        }
    }
    if(s.arena_lock()) {
        ++s.boss_age;
        if(s.boss_cooldown)--s.boss_cooldown;
        if(s.boss_age%108==55) {
            cast_bone(s,199*unit,144*unit,-unit,-2*unit,1);
            cast_bone(s,208*unit,147*unit,-2*unit,-3*unit,1);
        }
    }
}
void combat(State& s,uint8_t pressed) {
    if((pressed&Attack)&&!s.swing&&!s.hurt_walk) {s.swing=attack_ticks;s.struck=0;s.event=Event::Sword;}
    if((pressed&Shoot)&&s.arrows>0&&!s.hurt_walk&&s.has(Arrow)) {
        const size_t limit=s.hero==Hero::Popolon?2:1;
        for(size_t i=0;i<limit;++i) if(!s.shots[i].ttl) {
            s.shots[i]={s.x+s.face*7*unit,s.y-13*unit,s.face*3*unit,0,77,0};
            --s.arrows; s.event=Event::ArrowShot; break;
        }
    }
    const int x=s.x/unit,y=s.y/unit;
    if(s.swing>attack_ticks-active_ticks) strike(s,{x+(s.face>0?4:-23),y-17,19,11},false);
    for(auto& b:s.shots) if(b.ttl) {
        b.x+=b.vx; --b.ttl;
        const Rect r=bolt_rect(b,4);
        if(r.x<0||r.x>=(shared_castle(s.room)?castle_width:width)) {b.ttl=0;continue;}
        solids(s,[&](Rect box){if(intersects(r,box)) b.ttl=0;});
        if(b.ttl) {
            const Event saved=s.event;
            s.event=Event::None; strike(s,r,true);
            if(s.event!=Event::None) b.ttl=0; else s.event=saved;
        }
    }
    for(auto& b:s.bones) if(b.ttl) {
        --b.ttl; b.x+=b.vx; b.y+=b.vy; b.vy+=unit/12;
        if(b.x<0||b.x>=width*unit||b.y>=207*unit) b.ttl=0;
        else if(intersects(body(s),bolt_rect(b,5))) {
            if(!s.has(Shield)) damage(s,b.vx<0?-1:1);
            b.ttl=0;
        }
    }
    for(size_t i=0;i<space(s).enemies.size();++i) {
        if(s.enemy_cooldown[i]) --s.enemy_cooldown[i];
        if(s.enemy_hp[i]&&intersects(body(s),enemy_body(s,i))) damage(s,-s.face);
    }
    for(auto b:space(s).hazards)
        if(intersects(body(s),b)) damage(s,-s.face);
    if(s.arena_lock()&&intersects(body(s),dragon_head(s))) damage(s,-s.face);
}

} // namespace

void announce(State& s,std::string_view text) {s.notice=text;s.notice_ticks=130;}
Rect enemy_body(const State& s,size_t i) {
    const auto& e=space(s).enemies[i];
    const int span=e.hi-e.lo;
    const int cycle=(e.x-e.lo+s.age/(e.kind==EnemyKind::Bat?1:3))%(2*span);
    const int x=e.lo+(cycle<=span?cycle:2*span-cycle);
    const int flap=e.kind==EnemyKind::Bat?std::abs(s.age%40-20)/3:0;
    return {x-7,e.y-12-flap,14,12};
}
Rect dragon_head(const State& s) {
    const int t=s.boss_age%96;
    const int rise=t<45?0:t<68?t-44:96-t;
    return {151+rise/2,180-rise*2,29,19};
}
void enter_checkpoint(State& s,Room r) {
    s.destination=r;
    s.arrival_x=r==Room::W1A5?50:r==Room::F7?196:spawn_x;
    s.arrival_y=r==Room::E5?spawn_y:207;
    s.mode=Mode::Entering;s.timer=enter_ticks;
    s.hurt=0;s.hurt_walk=0;
}
void step(State& s,uint8_t buttons) {
    uint8_t pressed=buttons&~s.previous;
    s.previous=buttons; ++s.tick; s.event=Event::None;
    if(s.notice_ticks&&!--s.notice_ticks) s.notice={};
    switch(s.mode) {
        case Mode::Title:
            if(pressed&(Start|Jump)) {
                const uint32_t tick=s.tick;
                s=State{};s.tick=tick;s.previous=buttons;enter_checkpoint(s,Room::E5);
            }
            return;
        case Mode::Entering: case Mode::Travel:
            if(!--s.timer) arrive(s);
            return;
        case Mode::Dead:
            if(s.timer) --s.timer;
            else if(pressed&(Start|Jump|Attack)) {
                const auto tick=s.tick;s=State{};s.tick=tick;s.previous=buttons;
            }
            return;
        case Mode::SelectOpening:
            if(!--s.timer) s.mode=Mode::Select;
            return;
        case Mode::Select:
            if(pressed&Left) s.selected=Hero::Popolon;
            if(pressed&Right) s.selected=Hero::Aphrodite;
            if((pressed&Down)&&s.has(Ring)&&in_forest(s.room)&&!s.arena_lock()) {
                travel(s,Room::F7,196,207);return;
            }
            if(pressed&Attack) s.selected=s.hero;
            if(pressed&(Start|Jump|Attack)) {s.mode=Mode::SelectClosing;s.timer=switch_ticks;}
            return;
        case Mode::SelectClosing:
            if(!--s.timer) {s.hero=s.selected;s.mode=Mode::Castle;}
            return;
        case Mode::Castle: break;
    }
    if(pressed&Start) {s.selected=Hero::Popolon;s.mode=Mode::SelectOpening;s.timer=menu_ticks;return;}
    if(s.swing) --s.swing;
    if(s.hurt) --s.hurt;
    if(s.hurt_walk) --s.hurt_walk;
    ++s.age;
    if(s.room==Room::W1F2&&!s.bridge) {
        if(close(s,89,207,8)&&!(buttons&(Left|Right))) ++s.encounter_locale; else s.encounter_locale=0;
        if(s.encounter_locale>=60) {s.bridge=true;announce(s,"THE ROOT BRIDGE RISES");s.event=Event::Chime;}
    }
    update_boss(s,pressed);
    movement(s,buttons,pressed); position_camera(s);
    combat(s,pressed);
    if(s.mode==Mode::Dead) return;
    update_loot(s,pressed);
    if(s.room==Room::D6&&(pressed&Up)&&close(s,120,207)) s.event=Event::Save;
    open_exit(s,buttons,pressed);
}

Viewport integer_viewport(int pixels_w,int pixels_h) {
    const int scale=std::min(pixels_w/width,pixels_h/height);
    if(scale<1)return {0,0,0,0,0};
    const int w=width*scale,h=height*scale;
    return {(pixels_w-w)/2,(pixels_h-h)/2,w,h,scale};
}
} // namespace galious
