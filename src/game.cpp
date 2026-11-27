#include "game.hpp"

#include <algorithm>
#include <cstdlib>

namespace galious {
namespace {
constexpr int enter_ticks=28, max_fall=5*unit;
// B5:$80F6 (ascent count), $8448 (ascent delta), $84E0 (signed apex table).
constexpr int ascent_frames[]{16,12};
constexpr int ascent_delta=-4;
constexpr int enemy_sword_stun=10, projectile_stun=8, balloon_stun=20;
constexpr int apex_deltas[]{-3,-2,-2,-1,-1,-1,0,0,0,0,1,1,1,2,2,3};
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
    s.chant=0; s.boss_age=0; s.boss_hp=0;s.boss_intro=0; s.boss_cooldown=0;s.boss_reward=0;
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
    const auto w=region(s.room);
    if(s.room==Room::W2H6&&s.has(Onion))s.block_hp=0;
    if(w>0&&w<6) s.visited|=uint8_t(1<<w);
    if(w==0)for(int i=1;i<=5;++i) if(s.room==gates[i]&&s.has(keys[i])) {
        s.returned=true;announce(s,"WORLD CLEAR / CASTLE");s.event=Event::Chime;break;
    }
}
void travel(State& s,Room r,int x,int y) {
    s.destination=r; s.arrival_x=x; s.arrival_y=y;
    s.mode=Mode::Travel; s.timer=transition_ticks; s.event=Event::Door;
}

template<class Action> void solids(const State& s,Action apply) {
    for(auto r:space(s).blocks) apply(r);
    if(s.block_hp) apply(space(s).breakable);
    if(s.bridge || (space(s).feature==Feature::Water&&s.has(Oar))) apply(river_bridge);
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
    const int dir=!!(buttons&Right)-!!(buttons&Left);
    const int direction=region(s.room)==4&&!s.has(Wear)?-dir:dir;
    const int stride=region(s.room)==5&&!s.has(Bible)?unit/2:unit;
    if(direction) s.face=direction;
    const bool on_ground=s.grounded;
    if((pressed&Jump)&&on_ground&&!s.hurt_walk&&!s.chanting&&!s.boss_intro&&space(s).feature!=Feature::NoJump) {
        s.jump_age=0; s.apex_start=-1;
        s.grounded=false; s.air_direction=direction;
        s.event=Event::Jumped;
    }
    move_x(s,s.hurt_walk?s.hurt_direction*unit:(s.grounded?direction:s.air_direction)*stride);
    if(s.jump_age>=0) {
        const int frame=s.jump_age++;
        if(!frame) {s.vy=0;return;} // input edge precedes the first displacement
        const bool pop=s.hero==Hero::Popolon;
        const int up=ascent_frames[pop?0:1];
        int dy;
        if(s.apex_start<0 && frame<=up && (!pop||(buttons&Jump))) {
            dy=ascent_delta;
        } else {
            if(s.apex_start<0) {
                // Popolon release advances the phase on a zero-motion tick
                // before reading the apex table (B5:$843E–8446/$846B).
                s.apex_start=frame+(frame<=up);
            }
            const int phase=frame-s.apex_start;
            dy=phase<0?0:phase<static_cast<int>(std::size(apex_deltas))?apex_deltas[phase]:5;
        }
        s.vy=dy*unit;
        move_y(s,s.vy);
        return;
    }
    s.vy=std::min(max_fall,s.vy+unit/3);
    move_y(s,s.vy);
    if(on_ground&&!s.grounded) s.air_direction=direction;
}

bool close(const State& s,int x,int y,int range=15) {
    return std::abs(s.x/unit-x)<=range&&std::abs(s.y/unit-y)<=5&&s.grounded;
}
void damage(State& s,int knockback,int power=1) {
    if(s.hurt) return;
    int& hp=s.hp[static_cast<size_t>(s.hero)];
    const int w=region(s.room);
    if((w==1&&s.has(Mantle))||(w==2&&s.has(VolcanoMantle))||(w==3&&s.has(GraveMantle))||
       (w==4&&s.has(IceMantle))||(w==5&&s.has(RuinMantle))) power=std::max(1,power-1);
    if(s.has(GreatShield)) power=std::max(1,(power+1)/2);
    hp=std::max(0,hp-power);
    s.event=Event::Hurt; s.hurt=immunity_ticks; s.hurt_walk=12; s.hurt_direction=knockback;
    s.jump_age=-1; s.vy=-2*unit; s.grounded=false;
    if(!hp) {s.event=Event::Defeat;s.mode=Mode::Dead; s.timer=40;}
}

void pickup(State& s,const Loot& i) {
    const int price=loot_price(s,i);
    if(price && s.coins<price) {announce(s,"NEED MORE COINS");return;}
    s.coins-=price; s.items|=flag(i.item);
    if(i.item==Arrow) s.arrows=std::max(20,s.arrows);
    if(i.item==Quiver1||i.item==Quiver2||i.item==Quiver4||i.item==IceQuiver) s.arrows=std::min(255,s.arrows+30);
    if(i.item==Quiver3) s.arrows=std::min(255,s.arrows+50);
    if(i.item==Cache1||i.item==Cache2) s.coins=std::min(999,s.coins+(i.item==Cache1?80:150));
    if(i.item==HolyWater||i.item==VolcanoWater||i.item==GraveWater||i.item==IceWater||i.item==RuinWater)s.hp={max_hp,max_hp};
    if(i.item==Rod||i.item==Water2Rod||i.item==GraveRod||i.item==IceRod||i.item==RuinRod) {
        auto& hp=s.hp[static_cast<unsigned>(s.hero)];hp=std::min(max_hp,hp+3);
    }
    if(i.item==Balloon) s.weapon=Weapon::Balloon;
    if(i.item==Mine) s.weapon=Weapon::Mine;
    if(i.item==RollingFire) s.weapon=Weapon::Fire;
    if(i.item==IceFire) s.weapon=Weapon::IceFire;
    announce(s,item_name(i.item)); s.event=Event::Pickup;
}
void update_loot(State& s,uint8_t pressed) {
    for(auto i:space(s).loot) if(!s.has(i.item)&&close(s,i.x,i.y,11)) {
        if(is_reward(i.item)&&!s.boss_key_visible()) continue;
        if(i.price && !(pressed&Up)) continue;
        pickup(s,i);
    }
}

std::string_view blocked(const State& s, Lock rule) {
    switch(rule) {
        case Lock::None:return {};
        case Lock::Key:if(!s.has(CastleKey))return "CASTLE GREAT KEY REQUIRED";break;
        case Lock::Key2:if(!s.has(BossKey))return "FOREST GREAT KEY REQUIRED";break;
        case Lock::Key3:if(!s.has(Key2))return "VOLCANO GREAT KEY REQUIRED";
            if(!s.has(Balloon))return "BALLOON BOMBER REQUIRED";break;
        case Lock::Key4:if(!s.has(Key3))return "GRAVE GREAT KEY REQUIRED";break;
        case Lock::Key5:if(!s.has(Key4))return "ICE GREAT KEY REQUIRED";break;
        case Lock::FinalKey:if(!s.has(Key5))return "RUIN GREAT KEY REQUIRED";break;
        case Lock::Mine:if(!s.has(Mine)||s.block_hp)return "MINE REQUIRED";break;
        case Lock::Sword:if(!s.has(MongolianSword))return "MONGOLIAN SWORD REQUIRED";
            if(s.block_hp)return "BREAK THE WALL";break;
        case Lock::Balloon:if(!s.has(Balloon))return "BALLOON BOMBER REQUIRED";break;
        case Lock::Onion:if(!s.has(Onion))return "BLACK ONION REQUIRED";break;
        case Lock::Women:if(s.hero==Hero::Popolon&&!s.has(Necklace))return "APHRODITE OR NECKLACE";break;
        case Lock::Men:if(s.hero==Hero::Aphrodite&&!s.has(Bracelet))return "POPOLON OR BRACELET";break;
        case Lock::Oar:if(!s.has(Oar))return "OAR REQUIRED";break;
        case Lock::Puppet:if(!s.puppet_bridge)return "USE PUPPET AT THE ALTAR";break;
        case Lock::Harp:if(!s.has(Harp))return "HARP REVEALS LADDER";break;
        case Lock::Salt:if(!s.has(Salt))return "SALT REQUIRED";break;
    }
    return {};
}
bool open_exit(State& s,uint8_t buttons,uint8_t pressed) {
    if(s.arena_lock()||s.chanting) return false;
    for(const auto& e:space(s).exits) {
        const bool lateral=e.button==Left||e.button==Right;
        const auto mapped=region(s.room)==4&&!s.has(Wear)&&lateral?(e.button==Left?Right:Left):e.button;
        const auto b=lateral?buttons:pressed;
        if(!(b&mapped)||!close(s,e.x,e.y,e.button==Left||e.button==Right?9:15)) continue;
        const auto message=blocked(s,e.lock);
        if(!message.empty()) {announce(s,message);return false;}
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
    if(split>0) {cast_bone(s,x,y,-unit,-2*unit,0);cast_bone(s,x,y,unit,-2*unit,0);}
}
bool weapon_ready(const State& s,Weapon w) {
    constexpr Item needed[]{Arrow,Ceramic,Balloon,Mine,RollingFire,IceFire};
    return s.has(needed[static_cast<unsigned>(w)]);
}
std::string_view weapon_name(Weapon w) {
    constexpr std::string_view text[]{"ARROW","CERAMIC ARROW","BALLOON BOMBER","MINE","ROLLING FIRE","FIRE"};
    return text[static_cast<unsigned>(w)];
}
bool strike(State& s,Rect reach,bool projectile,Weapon weapon=Weapon::Arrow) {
    const bool arrow=projectile;
    const int power=(!arrow&&s.has(Muramasa))?2:1;
    const auto mask=[&](int target){return arrow?false:(s.struck&(1<<target))!=0;};
    const auto latch=[&](int target){if(!arrow)s.struck|=1<<target;};
    if(s.block_hp&&((!arrow&&s.has(MongolianSword)&&s.room!=Room::W1D7)||(arrow&&weapon==Weapon::Mine))&&!mask(2)&&intersects(reach,space(s).breakable)) {
        s.block_hp-=std::min(s.block_hp,arrow||s.has(Muramasa)||(s.has(Belt)&&s.hero==Hero::Aphrodite)?3:s.hero==Hero::Popolon?2:1); latch(2); s.event=Event::Hit;
    }
    for(size_t i=0;i<s.enemy_hp.size();++i) if(s.enemy_hp[i]&&!s.enemy_cooldown[i]&&!mask(static_cast<int>(i)) &&
         intersects(reach,enemy_body(s,i))) {
        s.enemy_hp[i]=std::max(0,s.enemy_hp[i]-power); s.enemy_cooldown[i]=arrow?(weapon==Weapon::Balloon?balloon_stun:projectile_stun):enemy_sword_stun; latch(static_cast<int>(i)); s.event=Event::Hit;
        if(!s.enemy_hp[i]) {
            const int reward=region(s.room)>=2?20:10;
            s.coins=std::min(999,s.coins+reward);
            s.experience+=s.has(Bottle)?2:1;
            if(s.experience>=8) {s.experience-=8;auto& hp=s.hp[static_cast<int>(s.hero)];hp=std::min(max_hp,hp+1);}
            announce(s,reward==20?"20 COINS":"10 COINS");
        }
        if(arrow) return true;
    }
    for(size_t i=0;i<s.bones.size();++i) {
        auto& b=s.bones[i]; const int tag=4+static_cast<int>(i);
        if(b.ttl&&!mask(tag)&&intersects(reach,bolt_rect(b,5))) {
            latch(tag); break_bone(s,b); s.event=Event::Hit; if(arrow) return true;
        }
    }
    if(s.boss_hp>0&&!s.boss_cooldown&&!mask(3)&&intersects(reach,dragon_head(s))) {
        const auto w=boss_at(s.room);
        const bool valid=w==1?(!arrow||weapon==Weapon::Arrow):w==2?(arrow&&weapon==Weapon::Balloon):
            w==3?(!arrow||weapon==Weapon::Fire):w==4?(!arrow||weapon==Weapon::Balloon||weapon==Weapon::Mine||weapon==Weapon::IceFire):
            !arrow||(s.has(Cross)&&weapon==Weapon::Arrow);
        if(arrow&&!valid) return true;
        if(valid) {
            latch(3);s.boss_hp=std::max(0,s.boss_hp-power);s.boss_cooldown=arrow?(w==2?balloon_stun:projectile_stun):enemy_sword_stun;s.event=Event::Hit;
            if(!s.boss_hp) {s.boss_hp=-1;s.boss_reward=boss_reward_ticks;s.bones={};s.event=Event::Chime;announce(s,"BOSS DOWN");}
            return true;
        }
    }
    return false;
}
void update_boss(State& s,uint8_t& buttons,uint8_t& pressed) {
    const int w=boss_at(s.room);
    if(!w||s.has(keys[w])) return;
    const auto& spec=boss_spec(w);
    constexpr uint8_t rite=Left|Right|Up|Down|Jump|Attack;
    if(!s.boss_hp&&!s.boss_intro&&!s.chanting&&(pressed&Up)&&close(s,room_spec(s.room).marker_x,207)) {
        if(w==2&&!s.has(Onion)) {announce(s,"BLACK ONION REQUIRED");return;}
        s.chanting=true;s.chant=0;announce(s,spec.hint);pressed&=~Up;
    }
    if(s.chanting) {
        const auto p=pressed&rite;
        pressed=0;buttons=0;
        if(p) {
            if(p!=spec.keys[s.chant]) {s.chant=0;announce(s,"RITE RESET / REENTER SEQUENCE");}
            else if(++s.chant==spec.length) {
                s.chanting=false;s.boss_intro=spec.intro;announce(s,"THE SEAL AWAKENS");return;
            }
        }
    }
    if(s.boss_intro) {
        // Keep the arena locked during the separately timed seal effect.
        if(!--s.boss_intro) {s.boss_hp=spec.hp;s.boss_age=0;s.event=Event::BossAwake;announce(s,spec.name);}
        return;
    }
    if(s.boss_reward&&!--s.boss_reward) announce(s,"TAKE THE KEY");
    if(s.boss_hp<=0)return;
    ++s.boss_age;
    if(s.boss_cooldown)--s.boss_cooldown;
    if(w==1&&s.boss_age%108==55) {
        cast_bone(s,199*unit,144*unit,-unit,-2*unit,1);
        cast_bone(s,208*unit,147*unit,-2*unit,-3*unit,1);
    } else if(w>1) {
        const auto h=dragon_head(s);const int x=(h.x+h.w/2)*unit,y=(h.y+h.h/2)*unit;
        if(w==2&&s.boss_age%72==36) for(int i=-2;i<=2;++i) cast_bone(s,x,y,i*unit/2,unit,0);
        if(w==3&&s.boss_age%77==54) for(int i : {-1,1}) cast_bone(s,x,y,i*unit,-unit,0);
        if(w==4&&s.boss_age%75==35) cast_bone(s,x,y,s.x<x?-2*unit:2*unit,-unit,0);
        if(w==5&&s.boss_age%100==56) for(int i=-2;i<=2;++i) cast_bone(s,x,y,i*unit,-std::abs(i)*unit,0);
    }
}
void combat(State& s,uint8_t pressed) {
    if((pressed&Attack)&&!s.swing&&!s.hurt_walk) {s.swing=attack_ticks;s.struck=0;s.event=Event::Sword;}
    const bool ammo=s.weapon==Weapon::Arrow||s.weapon==Weapon::Ceramic;
    if((pressed&Shoot)&&!s.hurt_walk&&weapon_ready(s,s.weapon)&&(!ammo||s.arrows>0)) {
        const size_t limit=s.hero==Hero::Popolon?(s.has(Earring)?3:2):3;
        for(size_t i=0;i<limit;++i) if(!s.shots[i].ttl) {
            const int speed=s.weapon==Weapon::Balloon?unit:s.weapon==Weapon::Mine?0:3*unit;
            const int dy=s.weapon==Weapon::Balloon?-3*unit:0;
            const int ttl=s.weapon==Weapon::Mine?20:s.weapon==Weapon::Balloon?24:77;
            const int muzzle=s.weapon==Weapon::Fire?5:13;
            s.shots[i]={s.x+s.face*7*unit,s.y-muzzle*unit,s.face*speed,dy,ttl,0,s.weapon};
            if(ammo)--s.arrows;
            s.event=Event::ArrowShot;break;
        }
    }
    const int x=s.x/unit,y=s.y/unit;
    if(s.swing>attack_ticks-active_ticks) strike(s,{x+(s.face>0?4:-23),y-17,19,11},false);
    for(auto& b:s.shots) if(b.ttl) {
        b.x+=b.vx;b.y+=b.vy;--b.ttl;
        const bool explosive=b.weapon==Weapon::Balloon||b.weapon==Weapon::Mine;
        const int limit=shared_castle(s.room)?castle_width:width;
        if(b.x<0||b.x>=limit*unit) {b.ttl=0;continue;}
        const Rect r=bolt_rect(b,4);
        bool wall=b.y<32*unit;
        solids(s,[&](Rect box){wall|=intersects(r,box);});
        if(explosive&&(wall||!b.ttl)) {
            b.ttl=0;
            strike(s,{b.x/unit-16,b.y/unit-16,32,32},true,b.weapon);
        } else if(!explosive&&(wall||strike(s,r,true,b.weapon))) b.ttl=0;
        else if(b.weapon==Weapon::Balloon&&strike(s,r,true,b.weapon)) b.ttl=0;
    }
    for(auto& b:s.bones) if(b.ttl) {
        --b.ttl; b.x+=b.vx; b.y+=b.vy; b.vy+=unit/12;
        if(b.x<0||b.x>=width*unit||b.y>=207*unit) b.ttl=0;
        else if(intersects(body(s),bolt_rect(b,5))) {
            const bool reflected=(s.has(Shield)||s.has(GreatShield))&&s.face*b.vx<0&&b.split>0;
            if(reflected) {b.vx=-b.vx;b.vy=-2*unit;b.split=-1;}
            else if(b.split>=0) {damage(s,b.vx<0?-1:1,region(s.room)>=4?2:1);b.ttl=0;}
        }
    }
    for(size_t i=0;i<space(s).enemies.size();++i) {
        if(s.enemy_cooldown[i]) --s.enemy_cooldown[i];
        if(s.enemy_hp[i]&&intersects(body(s),enemy_body(s,i))) damage(s,-s.face);
    }
    for(auto b:space(s).hazards) if(intersects(body(s),b)) {
        const auto feature=space(s).feature;
        if(feature==Feature::Steam&&s.has(Boots))continue;
        if(feature==Feature::Water&&(s.has(Oar)||s.hero==Hero::Aphrodite))continue;
        damage(s,-s.face,(feature==Feature::Water&&!s.has(Pendant))?2:1);
    }
    if(s.boss_hp>0&&intersects(body(s),dragon_head(s))) damage(s,-s.face);
}

} // namespace

int loot_price(const State& s,const Loot& i) {
    if(s.hero==Hero::Popolon) { if(i.item==Necklace)return 270;if(i.item==Pendant)return 60; }
    else { if(i.item==Bracelet)return 380;if(i.item==Pendant)return 40;if(i.item==Muramasa)return 330;
           if(i.item==Parasol)return 380;if(i.item==Quiver4)return 40; }
    return i.price;
}
void announce(State& s,std::string_view text) {s.notice=text;s.notice_ticks=130;}
Rect enemy_body(const State& s,size_t i) {
    const auto& e=space(s).enemies[i];
    const int span=e.hi-e.lo;
    const bool flying=e.kind==EnemyKind::Bat||e.kind==EnemyKind::Wraith||e.kind==EnemyKind::Icicle;
    const int cycle=(e.x-e.lo+s.age/(flying?1:e.kind==EnemyKind::Ember?2:3))%(2*span);
    const int x=e.lo+(cycle<=span?cycle:2*span-cycle);
    const int flap=e.kind==EnemyKind::Wraith?(s.age%100<50?s.age%50:49-s.age%50)/2:
        e.kind==EnemyKind::Icicle?-(s.age%110<30?s.age%110:0):flying?std::abs(s.age%40-20)/3:0;
    return {x-7,e.y-12-flap,14,12};
}
Rect dragon_head(const State& s) {
    const auto w=boss_at(s.room);
    const int t=s.boss_age%96;
    if(w==2) {const int x=s.boss_age/300%3==0?123:s.boss_age/300%3==1?174:76;return {x-16,103+(t<25?t/3:7),32,24};}
    if(w==3) {const int d=s.boss_age%120;return {110+(d<60?d:120-d),185-(t<24?t/3:0),26,19};}
    if(w==4) {const int lap=s.boss_age%160;return {lap<76?188-lap:112+(lap-76)/2,lap<36?113+lap*2:183,29,22};}
    if(w==5) {const int cycle=s.boss_age/260%3;return {cycle==0?136:cycle==1?82:163,159+(t<30?0:(t-30)/3),24,32};}
    const int rise=t<45?0:t<68?t-44:96-t;
    return {151+rise/2,180-rise*2,29,19};
}
void enter_checkpoint(State& s,Room r) {
    s.destination=r;
    s.arrival_x=r==Room::E5?spawn_x:r==Room::W1A5||region(r)>0?50:r==Room::D6?120:196;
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
        case Mode::Ending:
            if(s.timer<480) ++s.timer;
            else if(pressed&Start) {const auto tick=s.tick;s=State{};s.tick=tick;s.previous=buttons;}
            return;
        case Mode::Dead:
            if(s.timer) --s.timer;
            else if((pressed&Right)&&s.hp[1-static_cast<int>(s.hero)]>0) {
                s.hero=s.hero==Hero::Popolon?Hero::Aphrodite:Hero::Popolon;s.selected=s.hero;
                travel(s,Room::D6,120,207);s.hurt=0;
            } else if(pressed&(Start|Jump|Attack)) {
                const auto tick=s.tick;s=State{};s.tick=tick;s.previous=buttons;
            }
            return;
        case Mode::SelectOpening:
            if(!--s.timer) s.mode=Mode::Select;
            return;
        case Mode::Select:
            if(pressed&Left) s.selected=Hero::Popolon;
            if(pressed&Right) s.selected=Hero::Aphrodite;
            if((pressed&Shoot)) {
                if((buttons&Up)&&s.has(Wing)&&s.visited&&!s.arena_lock()&&!s.chanting&&region(s.room)<6) {
                    int w=region(s.room);
                    if(!w)for(int i=1;i<=5;++i) if(s.room==gates[i]){w=i;break;}
                    int candidate=w?w-1:5;
                    for(int i=0;i<5;++i) {
                        if(candidate<1)candidate=5;
                        if(s.visited&(1<<candidate)) {travel(s,gates[candidate],196,207);return;}
                        --candidate;
                    }
                }
                if((buttons&Left)&&s.has(Parasol)) {
                    for(size_t i=0;i<space(s).enemies.size();++i) if(space(s).enemies[i].kind==EnemyKind::Bat)
                        s.enemy_hp[i]=0;
                    announce(s,"PARASOL");
                } else {
                    auto next=s.weapon;
                    for(int i=0;i<static_cast<int>(Weapon::Count);++i) {
                        next=static_cast<Weapon>((static_cast<int>(next)+1)%static_cast<int>(Weapon::Count));
                        if(weapon_ready(s,next)) {s.weapon=next;announce(s,weapon_name(next));break;}
                    }
                }
            }
            if((pressed&Down)&&!(buttons&Shoot)&&s.has(Ring)&&!s.arena_lock()&&!s.chanting) {
                const int w=region(s.room);
                if(w<6) {travel(s,w?entries[w]:Room::D6,w?50:120,207);return;}
            }
            if(pressed&Attack) s.selected=s.hero;
            if(pressed&(Start|Jump|Attack)) {s.mode=Mode::SelectClosing;s.timer=switch_ticks;}
            return;
        case Mode::SelectClosing:
            if(!--s.timer) {
                if(s.hp[static_cast<int>(s.selected)]>0) s.hero=s.selected;
                else announce(s,"FALLEN HERO / SEEK DEATH SHRINE");
                s.mode=Mode::Castle;
            }
            return;
        case Mode::Castle: break;
    }
    if(pressed&Start) {s.selected=s.hero;s.mode=Mode::SelectOpening;s.timer=menu_ticks;return;}
    if(s.swing) --s.swing;
    if(s.hurt) --s.hurt;
    if(s.hurt_walk) --s.hurt_walk;
    ++s.age;
    if(s.room==Room::W1F2&&!s.bridge) {
        if(close(s,89,207,8)&&!(buttons&(Left|Right))) ++s.encounter_locale; else s.encounter_locale=0;
        if(s.encounter_locale>=60) {s.bridge=true;announce(s,"THE ROOT BRIDGE RISES");s.event=Event::Chime;}
    }
    update_boss(s,buttons,pressed);
    movement(s,buttons,pressed); position_camera(s);
    combat(s,pressed);
    if(s.mode==Mode::Dead) return;
    update_loot(s,pressed);
    if(s.event==Event::Pickup&&(pressed&Up)) return;
    const auto& here=space(s);
    if(here.feature==Feature::FallingRock&&!s.has(Sabre)&&s.age%100<20&&s.x/unit>114&&s.x/unit<144) damage(s,-s.face);
    if(here.feature==Feature::Fairy&&close(s,here.marker_x,207)) {
        if(++s.encounter_locale==60){s.hp[static_cast<int>(s.hero)]=max_hp;s.event=Event::Chime;announce(s,"FAIRY / HEALTH RESTORED");}
    } else if(here.feature==Feature::Fairy) s.encounter_locale=0;
    if((pressed&Up)&&here.marker_x&&close(s,here.marker_x,207)) {
        switch(here.feature) {
            case Feature::Save:s.event=Event::Save;break;
            case Feature::Bridge:
                if(!s.has(Puppet))announce(s,"PUPPET REQUIRED");
                else {s.puppet_bridge=true;s.event=Event::Chime;announce(s,"THE WATER BRIDGE IS OPEN");} break;
            case Feature::Revive: {
                auto& other=s.hp[1-static_cast<int>(s.hero)];
                if(!s.has(Salt)) announce(s,"SALT REQUIRED");
                else if(other) announce(s,"BOTH HEROES ARE ALIVE");
                else if(s.coins<100||s.arrows<100) announce(s,"NEED 100 COINS AND 100 ARROWS");
                else {s.coins-=100;s.arrows-=100;other=max_hp;s.event=Event::Chime;announce(s,"HERO REVIVED");} break;
            }
            default:break;
        }
    }
    if(s.mode==Mode::Dead)return;
    if(s.room==Room::RescueVault&&s.has(Key5)&&close(s,207,207)) {
        s.ending=true;s.mode=Mode::Ending;s.timer=0;s.event=Event::Chime;return;
    }
    open_exit(s,buttons,pressed);
}

Viewport integer_viewport(int pixels_w,int pixels_h) {
    const int scale=std::min(pixels_w/width,pixels_h/height);
    if(scale<1)return {0,0,0,0,0};
    const int w=width*scale,h=height*scale;
    return {(pixels_w-w)/2,(pixels_h-h)/2,w,h,scale};
}
} // namespace galious
