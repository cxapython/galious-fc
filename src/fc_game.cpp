#include "fc_game.hpp"

#include <algorithm>
#include <cstdlib>

namespace galious::fc {
namespace {
constexpr int opening_ticks=28;
constexpr int enemy_margin=16;
constexpr int apex_deltas[]{-3,-2,-2,-1,-1,-1,0,0,0,0,1,1,1,2,2,3};
constexpr int boss_ids[]{-1,0x2f,0x4b,0x4d,0x51,0x54};
const Region& zone(const Map& m,const Run& s) {return m.regions[s.here.world];}
Anchor pos(const Run& s,int dx=0,int dy=0) {return {s.here.at.x+dx,s.here.at.row,s.here.at.y+dy};}
bool bit7(rom::Byte value) {return value&0x80;}
rom::Byte probe(const Map& m,const Run& s,int dx,int dy) {
    return zone(m,s).collision_at(layout_variant(m,s),pos(s,dx,dy));
}
bool exists(const Map& m,const Run& s,Anchor a) {
    return a.x>=0&&zone(m,s).page_at(layout_variant(m,s),a.row,a.x/page_width);
}
bool stand(const Map& m,const Run& s) {
    if(s.here.at.y>=240&&exists(m,s,{s.here.at.x,s.here.at.row+1,hud_height}))return false;
    return bit7(probe(m,s,-6,0)|probe(m,s,6,0));
}
void local_reset(Run& s) {
    s.actors.clear();s.projectiles={};s.hurt=0;s.swing=0;s.service=-1;
    s.grounded=false;s.climbing=false;s.ladder_delay=0;s.jump_frame=-1;s.apex=-1;
}
void arrive(const Map& m,Run& s) {
    s.here=s.target;
    if(s.lobby_return.world&&s.here==s.lobby_return)s.lobby_return={};
    const auto& z=zone(m,s);
    if(s.arena) {
        // Keep the boss scroll anchored to the appended arena page. The ROM
        // repositions during the intro; settle an obstructed side before play.
        s.camera=2*page_width;
        for(int delta=0;delta<64;++delta) {
            const auto x=s.target.at.x+delta;
            if(!bit7(z.collision_at(layout_variant(m,s),{x-6,s.here.at.row,s.here.at.y-1})|
                     z.collision_at(layout_variant(m,s),{x+6,s.here.at.row,s.here.at.y-20}))) {
                s.here.at.x=x;break;
            }
        }
    } else s.camera=z.centered_camera(s.here.at.x);
    s.mode=Mode::Castle;
    local_reset(s);
    s.grounded=stand(m,s);
}
void travel(Run& s,Location to) {
    s.target=to;s.timer=transition_ticks;s.mode=Mode::Travel;s.event=Event::Door;s.service=-1;
}
void row_cut(const Map& m,Run& s,Anchor a) {
    s.here.at=a;s.actors.clear();s.projectiles={};s.event=Event::Door;
    s.camera=zone(m,s).centered_camera(a.x);
}
void damage(Run& s,int amount) {
    if(s.hurt||amount<=0)return;
    auto& hp=s.hp[static_cast<unsigned>(s.hero)];
    hp=std::max(0,hp-amount);s.hurt=immunity_ticks;s.event=Event::Hurt;
    if(!hp) {s.mode=Mode::Dead;s.timer=40;s.event=Event::Defeat;}
}
void walk(const Map& m, Run& s, int dx) {
    if(!dx)return;
    s.face=dx;
    const int edge=dx*6+dx;
    if(!exists(m,s,pos(s,dx))||bit7(probe(m,s,edge,-20)|probe(m,s,edge,-1)))return;
    s.here.at.x+=dx;
}
// B5:$839E–8410 advances a ladder by one pixel and wraps the vertical operand.
bool climb(const Map& m,Run& s,int dy) {
    const auto next=pos(s,0,dy);
    if(dy<0&&next.y<53) {
        const Anchor above{next.x,next.row-1,224};
        if(!exists(m,s,above))return false;
        row_cut(m,s,above);
    } else if(dy>0&&next.y>=239) {
        const Anchor below{next.x,next.row+1,54};
        if(!exists(m,s,below))return false;
        row_cut(m,s,below);
    } else {
        const auto head=probe(m,s,-2,dy-2)|probe(m,s,2,dy-2);
        const auto foot=probe(m,s,0,dy);
        if(dy<0&&head!=8)return false;
        if(dy>0&&(bit7(foot)||(foot&0x20)))return false;
        s.here.at=next;
    }
    s.climbing=true;s.grounded=false;s.jump_frame=-1;return true;
}
void move(const Map& m,Run& s,uint8_t buttons,uint8_t pressed) {
    const int dx=!!(buttons&Right)-!!(buttons&Left), dy=!!(buttons&Down)-!!(buttons&Up);
    if(s.climbing) {
        const bool in_ladder=(probe(m,s,-2,-2)|probe(m,s,2,-2))==8;
        if(s.ladder_delay) {
            if(!--s.ladder_delay&&dy>0) {
                // B5:$8353 advances the initial downward step by $11.
                s.here.at.y+=17;
            }
            return;
        }
        if(dy&&climb(m,s,dy))return;
        if(!dy&&!dx&&in_ladder&&!(pressed&Jump))return;
        s.climbing=false;
    } else if(dy&&(pressed&(dy>0?Down:Up))&&stand(m,s)) {
        const int offset=dy>0?17:-2; // B5:$8765/$8769; x ±2.
        if((probe(m,s,-2,offset)|probe(m,s,2,offset))==8) {
            s.climbing=true;s.ladder_delay=2+(dy<0);s.jump_frame=-1;s.grounded=false;
            return;
        }
    }
    if(dx)walk(m,s,dx);
    if((pressed&Jump)&&stand(m,s)&&!bit7(probe(m,s,0,-21))) {s.jump_frame=0;s.apex=-1;s.event=Event::Jumped;}
    int fall=stand(m,s)?0:2;
    if(s.jump_frame>=0) {
        const bool pop=s.hero==Hero::Popolon;
        const int count=pop?16:12, frame=s.jump_frame++;
        if(!frame)fall=0;
        else if(s.apex<0&&frame<=count&&(!pop||(buttons&Jump)))fall=-4;
        else {
            if(s.apex<0)s.apex=frame+(frame<=count);
            const int phase=frame-s.apex;
            fall=phase<0?0:phase<int(std::size(apex_deltas))?apex_deltas[phase]:5;
        }
    }
    for(int i=0;i<std::abs(fall);++i) {
        if(fall<0) {
            if(bit7(probe(m,s,-6,-21)|probe(m,s,6,-21))) {s.jump_frame=-1;break;}
            --s.here.at.y;
        } else {
            if(s.here.at.y>=239) {
                const auto below=pos(s);
                const Anchor landing{below.x,below.row+1,54};
                if(exists(m,s,landing)&&!bit7(zone(m,s).collision_at(layout_variant(m,s),landing))) row_cut(m,s,landing);
                else {damage(s,max_hp);break;}
            } else if(stand(m,s)) {s.jump_frame=-1;break;}
            else ++s.here.at.y;
        }
    }
    s.grounded=stand(m,s)&&(s.jump_frame<0||fall>0);
    if(s.grounded)s.jump_frame=-1;
    const auto floor=probe(m,s,0,-1);
    // Hazard/contact classes remain distinct from bit 7 (solid).
    if(floor==0x23||floor==0x24)damage(s,1);
    if(!s.arena)s.camera=zone(m,s).centered_camera(s.here.at.x);
}

bool near(const Run& s,int x,int y,int dx,int dy) {
    return std::abs(s.here.at.x-x)<=dx&&std::abs(s.here.at.y-y)<=dy;
}
bool blade(const Run& s,int x,int y,int padding=0) {
    const int d=(x-s.here.at.x)*s.face;
    return s.swing>attack_ticks-active_ticks&&d>=-padding&&d<=20+padding&&std::abs(s.here.at.y-y)<=14+padding;
}
void get_item(Run& s,int id) {
    s.gain(id);s.event=Event::Pickup;
    announce(s,id>=0x21&&id<=0x27?"GREAT KEY":"ITEM FOUND");
}
void sync_actors(const Map& m,Run& s) {
    const auto& records=zone(m,s).objects;
    const auto in_range=[&](const Object& o) {
        if(o.at.row!=s.here.at.row||o.at.x<s.camera-enemy_margin||o.at.x>=s.camera+width+enemy_margin)return false;
        if(o.id==2||o.id==3)return !s.has(o.arg);
        if(is_boss(s.here.world,o.id))return s.arena&&!s.boss_intro&&!s.has(great_key(s.here.world));
        return true;
    };
    s.actors.erase(std::remove_if(s.actors.begin(),s.actors.end(),[&](const Actor& a){
        // A defeated boss stays represented until the key is collected.
        const auto& o=records[a.record];
        return !in_range(o)&&!(s.arena&&is_boss(s.here.world,o.id));
    }),s.actors.end());
    for(std::size_t i=0;i<records.size();++i) {
        const auto& o=records[i];
        if(!in_range(o)||std::any_of(s.actors.begin(),s.actors.end(),[&](const Actor& a){return a.record==i;}))continue;
        s.actors.push_back({i,o.at.x,o.at.y,o.hp,0,(o.arg&0x80)?1:-1});
    }
}
void emit(Run& s,int x,int y,int vx,int vy) {
    for(auto& b:s.projectiles)if(!b.ttl) {b={x,y,vx,vy,92};return;}
}
void boss_move(Run& s,Actor& a,const Object& o) {
    const int k=++s.boss_age;
    const int triangle=[](int t,int distance) {t%=distance*2;return t<distance?t:2*distance-t;}(k,64);
    const int towards=s.here.at.x<a.x?-1:1;
    // Original actor seeds, native arena and summon/reward timings are decoded.
    // These motion and shot patterns are a port approximation, not 6502 execution.
    switch(s.here.world) {
        case 1: a.x=o.at.x-32+triangle;a.y=o.at.y-4-triangle/2;
                if(k%69==1)emit(s,a.x,a.y,towards*2,-1);break;
        case 2: a.x=o.at.x-24+triangle;a.y=o.at.y+triangle;
                if(k%56==1)emit(s,a.x,a.y,towards*2,1);break;
        case 3: a.x=o.at.x-32+triangle;a.y=o.at.y+triangle;
                if(k%56==1)for(int d=-1;d<=1;++d)emit(s,a.x,a.y,towards*2,d);break;
        case 4: a.x=o.at.x-64+triangle;a.y=o.at.y+triangle*2;
                if(k%72==1)emit(s,a.x,a.y,towards*3,1);break;
        case 5: a.x=o.at.x-32+triangle;a.y=o.at.y+triangle/2;
                if(k%52==1)emit(s,a.x,a.y,towards*3,0);break;
    }
}
void act(const Map& m,Run& s,uint8_t pressed) {
    if(s.swing)--s.swing;
    if(s.hurt)--s.hurt;
    if((pressed&Attack)&&!s.swing) {
        for(auto& a:s.actors)a.struck=false;
        s.swing=attack_ticks;s.event=Event::Sword;
    }
    if(s.reward&&!--s.reward) {s.key_visible=true;s.key_y=64;s.event=Event::Chime;}
    if(s.boss_intro&&!--s.boss_intro)s.event=Event::BossAwake;
    sync_actors(m,s);
    const auto& z=zone(m,s);
    for(auto& a:s.actors) {
        const auto& o=z.objects[a.record];
        if(o.id==2||o.id==3) {
            if(a.open&&near(s,a.x,a.y,12,6)&&!s.has(o.arg))get_item(s,o.arg);
            else if(blade(s,a.x,a.y)) {a.open=true;s.event=Event::Hit;}
            continue;
        }
        if(o.id<0x10||(s.arena&&s.boss_intro))continue;
        const bool boss=is_boss(s.here.world,o.id);
        if(!a.hp)continue;
        if(a.stun)--a.stun;
        ++a.age;
        if(boss)boss_move(s,a,o);
        else if(a.age%2==0) {
            const auto front=z.collision_at(layout_variant(m,s),{a.x+5*a.direction,o.at.row,a.y-6});
            if(bit7(front)||std::abs(a.x+a.direction-o.at.x)>32)a.direction=-a.direction;
            else a.x+=a.direction;
        }
        if(!a.stun&&!a.struck&&blade(s,a.x,a.y,boss?12:2)) {
            a.struck=true;a.stun=10;
            a.hp=std::max(0,a.hp-(boss?8:1));s.event=Event::Hit;
            if(!a.hp) {
                if(boss) {s.reward=boss_reward_ticks;s.projectiles={};s.event=Event::Defeat;}
                else s.coins=std::min(999,s.coins+1);
            }
        }
        // Raw operands can exceed this port's eight-segment HP scale. Apply
        // them on the native scale before rounding to a visible HUD segment.
        if(a.hp&&near(s,a.x,a.y,boss?15:10,boss?18:12))damage(s,(std::max(0,-o.contact_operand)+3)/4);
        if(s.mode==Mode::Dead)return;
    }
    if(s.mode==Mode::Dead)return;
    for(auto& b:s.projectiles)if(b.ttl) {
        --b.ttl;b.x+=b.vx;b.y+=b.vy;
        if(bit7(probe(m,s,b.x-s.here.at.x,b.y-s.here.at.y)))b.ttl=0;
        else if(near(s,b.x,b.y+8,7,11)) {damage(s,1);b.ttl=0;}
    }
    if(s.key_visible) {
        if(s.key_y<height-1&&!bit7(z.collision_at(layout_variant(m,s),{640,s.here.at.row,s.key_y})))++s.key_y;
        if(near(s,640,s.key_y,12,14)) {
            get_item(s,great_key(s.here.world));s.key_visible=false;s.arena=false;
            if(s.here.world<5) travel(s,s.lobby_return);
            else travel(s,{5,z.arena_lobby});
        }
    }
    if(is_rescue(m,s))for(const auto& o:z.objects)if(o.id==0x0f&&o.at.row==s.here.at.row&&near(s,o.at.x,o.at.y,12,16)) {
        if(s.has(great_key(5))) {s.mode=Mode::Ending;s.timer=0;s.event=Event::Chime;}
    }
}

uint8_t nes_input(uint8_t bits) {
    return uint8_t((bits&Jump?0x80:0)|(bits&Attack?0x40:0)|(bits&Start?0x10:0)|
        (bits&Up?8:0)|(bits&Down?4:0)|(bits&Left?2:0)|(bits&Right?1:0));
}
void process_chant(const Map& m,Run& s,uint8_t pressed) {
    if(!pressed)return;
    const auto& z=zone(m,s);
    if(!z.chant_size)return;
    if(nes_input(pressed)!=z.chant[s.chant_index]) {s.chant_index=0;return;}
    if(++s.chant_index==z.chant_size) {
        s.chant_index=0;s.arena=true;s.boss_intro=0xc0;s.boss_age=0;
        travel(s,{s.here.world,{512,z.height,z.arena_lobby.y}});
    }
}
void door(const Map& m,Run& s,const Service& d) {
    const auto& z=zone(m,s);
    switch(door_lock(s,z,d)) {
        case DoorLock::MissingGreatKey: announce(s,"GREAT KEY REQUIRED");return;
        case DoorLock::CastleSeal: announce(s,"CASTLE SEAL CLOSED");return;
        case DoorLock::ArenaInProgress: announce(s,"DEFEAT THE BOSS");return;
        case DoorLock::MissingFinalKey: announce(s,"FINAL GREAT KEY REQUIRED");return;
        default: break;
    }
    const auto slot=std::find_if(z.services.begin(),z.services.end(),[&](const Service& entry){return &entry==&d;})-z.services.begin();
    const int kind=d.parameters[0], w=s.here.world;
    if(kind==0x14) {
        if(!w&&slot>=1&&slot<=5)travel(s,{static_cast<int>(slot),m.regions[slot].start});
        else if(w) {
            if(s.here.at.row==z.height)travel(s,s.lobby_return);
            else travel(s,{0,z.return_to_castle});
        }
    } else if(w&&kind==0x19+w) {
        if(s.has(great_key(w)))return;
        s.lobby_return=s.here;s.chant_index=0;
        travel(s,{w,z.arena_lobby});
    } else if(w==5&&slot==5&&s.here.at.row==z.height) {
        travel(s,{5,{1152,z.height,80}});
    } else if(kind==7||kind==8||kind==0x19||(kind>=0x0d&&kind<=0x10)) {
        s.service=static_cast<int>(slot);s.event=Event::Door;
    }
}
void service(Run& s,const Service& d,uint8_t pressed) {
    if(pressed&(Attack|Start)) {s.service=-1;return;}
    if(!(pressed&(Jump|Down)))return;
    switch(d.parameters[0]) {
        case 7: {
            const auto id=d.parameters[3];
            if(s.has(id))announce(s,"ALREADY OWNED");
            else {
                const int price=d.prices[static_cast<unsigned>(s.hero)];
                if(s.coins<price)announce(s,"NEED MORE COINS");
                else {s.coins-=price;get_item(s,id);}
            }
            break;
        }
        case 8: s.event=Event::Save;break;
        case 0x19: s.hp={max_hp,max_hp};s.event=Event::Chime;break;
        default: announce(s,"LISTEN TO THE SHRINE");break;
    }
    s.service=-1;
}
}

bool is_boss(int world,int object) {return world>=1&&world<=5&&object==boss_ids[world];}
bool is_rescue(const Map& m,const Run& s) {
    return s.here.world==5&&s.here.at.row==m.regions[5].height&&s.here.at.x/page_width==4;
}
unsigned layout_variant(const Map& m,const Run& s) {
    return (s.has(zone(m,s).variant_item)?2:0)|(s.arena||(s.here.world&&s.has(great_key(s.here.world)))?1:0);
}
DoorLock door_lock(const Run& s,const Region& z,const Service& d) {
    const auto slot=std::find_if(z.services.begin(),z.services.end(),[&](const Service& entry){return &entry==&d;})-z.services.begin();
    if(!s.here.world&&d.parameters[0]==0x14&&slot>=1&&slot<=5&&!s.has(0x20+slot))return DoorLock::MissingGreatKey;
    if(!s.here.world&&d.page==z.entry_sector&&!s.has(0x16))return DoorLock::CastleSeal;
    if(s.arena&&!s.key_visible)return DoorLock::ArenaInProgress;
    if(s.here.world==5&&slot==5&&s.here.at.row==z.height&&!s.has(great_key(5)))return DoorLock::MissingFinalKey;
    return DoorLock::None;
}
void announce(Run& s,std::string_view message) {s.notice=message;s.notice_ticks=130;}
void step(const Map& m,Run& s,uint8_t buttons) {
    ++s.tick;s.event=Event::None;
    if(s.notice_ticks&&!--s.notice_ticks)s.notice={};
    const uint8_t pressed=buttons&~s.previous;
    s.previous=buttons;
    switch(s.mode) {
        case Mode::Title:
            if(pressed&(Start|Jump)) {
                const auto tick=s.tick;
                s=Run{};s.tick=tick;s.previous=buttons;
                s.here={0,m.regions[0].start};s.target=s.here;
                s.camera=m.regions[0].centered_camera(s.here.at.x);
                s.timer=opening_ticks;s.mode=Mode::Entering;
            }
            return;
        case Mode::Entering: case Mode::Travel:
            if(!--s.timer) {arrive(m,s);sync_actors(m,s);}
            return;
        case Mode::SelectOpening: if(!--s.timer)s.mode=Mode::Select;return;
        case Mode::Select:
            if(pressed&Left)s.selected=Hero::Popolon;
            if(pressed&Right)s.selected=Hero::Aphrodite;
            if(pressed&Attack)s.selected=s.hero;
            if(pressed&(Start|Jump|Attack)) {s.timer=switch_ticks;s.mode=Mode::SelectClosing;}
            return;
        case Mode::SelectClosing:
            if(!--s.timer) {if(s.hp[static_cast<unsigned>(s.selected)])s.hero=s.selected;s.mode=Mode::Castle;}
            return;
        case Mode::Dead:
            if(s.timer)--s.timer;
            else if(pressed&Start)s.mode=Mode::Title;
            return;
        case Mode::Ending:
            if(s.timer<480)++s.timer;
            else if(pressed&Start)s.mode=Mode::Title;
            return;
        default: break;
    }
    const auto& z=zone(m,s);
    if(s.service>=0) {service(s,z.services[s.service],pressed);return;}
    if(pressed&Start) {s.selected=s.hero;s.mode=Mode::SelectOpening;s.timer=menu_ticks;return;}
    if(s.here.world>0&&s.here.at.row==z.height&&s.here.at.x/page_width==1&&!s.arena&&!s.has(great_key(s.here.world))) {
        process_chant(m,s,pressed);
        if(s.mode==Mode::Travel)return;
    }
    if((pressed&Down)&&!s.arena)if(const auto* d=z.door_at(layout_variant(m,s),s.here.at)) {door(m,s,*d);return;}
    move(m,s,buttons,pressed);
    if(s.mode==Mode::Castle)act(m,s,pressed);
}
} // namespace galious::fc
