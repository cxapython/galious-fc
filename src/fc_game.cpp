#include "fc_motion.hpp"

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
    return zone(m,s).collision_at(layout_variant(m,s),pos(s,dx,dy),s.terrain);
}
rom::Byte airborne_probe(const Map& m,const Run& s,int dx,int dy) {
    // B5:$8727/$87DE use B7:$CD19 for head/side samples above the
    // playfield; it returns classification $28, not a global ceiling.
    return s.here.at.y+dy<hud_height?0x28:probe(m,s,dx,dy);
}
bool exists(const Map& m,const Run& s,Anchor a) {
    return a.x>=0&&zone(m,s).page_at(layout_variant(m,s),a.row,a.x/page_width);
}
bool lift_at_foot(const MovingLift& lift,Anchor p) {
    // B5:$810D–$8126: |lift_x-player_x| < $14 and snap to raw Y-$35
    // (our foot Y includes the $30 HUD offset).
    return lift.id&&lift.at.row==p.row&&lift.at.y-lift_foot_offset==p.y&&std::abs(lift.at.x-p.x)<20;
}
bool stand(const Map& m,const Run& s) {
    if(s.here.at.y<hud_height)return false;
    for(const auto& lift:s.lifts)if(lift_at_foot(lift,s.here.at))return true;
    if(s.here.at.y>=240&&exists(m,s,{s.here.at.x,s.here.at.row+1,hud_height}))return false;
    return bit7(probe(m,s,-6,0)|probe(m,s,6,0));
}
void clear_terrain(Run& s) {s.terrain.clear();s.sword_probe_age=0;s.tools={};}
void local_reset(Run& s) {
    clear_terrain(s);
    s.lifts={};s.actors.clear();s.projectiles={};s.hurt=0;s.swing=0;s.service=-1;
    s.grounded=false;s.climbing=false;s.ladder_delay=0;s.jump_frame=-1;s.apex=-1;
    s.gate_contact=0;s.gate_ticks=0;s.gate_dir=0;
    s.wet_half=0;s.recoil=-1;s.recoil_vx=s.recoil_fraction=0;
}
void arrive(const Map& m,Run& s) {
    s.here=s.target;
    if(s.lobby_return.world&&s.here==s.lobby_return)s.lobby_return={};
    const auto& z=zone(m,s);
    if(s.arena)s.camera=2*page_width;
    else if(is_rescue(m,s))s.camera=4*page_width;
    else s.camera=z.centered_camera(s.here.at.x);
    s.mode=Mode::Castle;
    local_reset(s);
    s.grounded=stand(m,s);
}
void travel(Run& s,Location to) {
    s.target=to;s.timer=transition_ticks;s.mode=Mode::Travel;s.event=Event::Door;s.service=-1;
}
void row_cut(const Map& m,Run& s,Anchor a) {
    clear_terrain(s);s.here.at=a;s.actors.clear();s.projectiles={};s.event=Event::Door;
    s.camera=zone(m,s).centered_camera(a.x);
}
void damage(Run& s,int amount) {
    if(s.hurt||amount<=0)return;
    auto& hp=s.hp[static_cast<unsigned>(s.hero)];
    hp=std::max(0,hp-amount);s.hurt=immunity_ticks;s.event=Event::Hurt;
    if(!hp) {s.mode=Mode::Dead;s.timer=40;s.event=Event::Defeat;}
}
void walk(const Map& m, Run& s, int dx) {
    if(!dx){s.gate_contact=0;return;}
    s.face=dx;
    const int edge=dx*6+dx;
    if(!exists(m,s,pos(s,dx))) {s.gate_contact=0;return;}
    const auto wall=rom::Byte(airborne_probe(m,s,edge,-20)|airborne_probe(m,s,edge,-1));
    if(!s.gate_ticks&&bit7(wall)) {
        if(!s.grounded||!can_pass_gate(s,wall))s.gate_contact=0;
        else {
            if(s.gate_dir!=dx)s.gate_contact=0;
            s.gate_dir=dx;
            // B5:$86C7–8720: $6F counts contact, then loads $74=$40.
            if(++s.gate_contact==60){s.gate_ticks=64;s.gate_contact=0;s.event=Event::Door;}
        }
        return;
    }
    s.gate_contact=0;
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
        if(dy<0&&head!=8) {
            // B5:$83DD–83F2: leave the ladder after the first upward pixel;
            // a solid head probe also steps up $11 onto the platform.
            s.here.at=next;
            if(bit7(head))s.here.at.y-=0x11;
            s.climbing=false;s.jump_frame=-1;s.grounded=stand(m,s);
            return true;
        }
        if(dy>0&&(bit7(foot)||(foot&0x20)))return false;
        s.here.at=next;
    }
    s.climbing=true;s.grounded=false;s.jump_frame=-1;return true;
}
void update_lifts(const Map& m,Run& s) {
    const auto& slots=zone(m,s).lift_slots;
    const auto coarse=static_cast<std::size_t>(s.camera/page_width);
    const auto ids=!s.arena&&coarse<slots.size()?slots[coarse]:std::array<rom::Byte,2>{};
    bool carried=false;
    for(std::size_t i=0;i<ids.size();++i) {
        auto& lift=s.lifts[i];
        if(!ids[i]) {lift={};continue;}
        const auto& def=m.lift_records[ids[i]-1];
        if(ids[i]!=lift.id) {lift={ids[i],def.reverse?-1:1,def.at};continue;}
        const bool boarding=!carried&&!s.climbing&&s.jump_frame<0&&lift_at_foot(lift,s.here.at);
        const auto old=lift.at;
        if(def.vertical) {
            const int v=lift_ordinate(old.row,old.y)+lift.direction;
            lift.at.row=v/lift_row_span;lift.at.y=lift_row_origin+v%lift_row_span;
        } else lift.at.x+=lift.direction;
        const int where=def.vertical?lift_ordinate(lift.at.row,lift.at.y):lift.at.x;
        if(where==def.ends[lift.direction<0])lift.direction=-lift.direction;
        if(boarding) {
            Anchor next=s.here.at;
            next.x+=lift.at.x-old.x;next.row=lift.at.row;next.y=lift.at.y-lift_foot_offset;
            if(exists(m,s,next)) {
                if(next.row!=old.row)row_cut(m,s,next);
                else s.here.at=next;
                carried=true;
            }
        }
    }
}
void move(const Map& m,Run& s,uint8_t buttons,uint8_t pressed) {
    update_lifts(m,s);
    if(s.gate_ticks) {
        // B6:$AECE–AEED: only counts $2F…$10 force horizontal input;
        // the final decrement to zero releases the original buttons.
        if(--s.gate_ticks) {
            buttons=(s.gate_ticks>=16&&s.gate_ticks<48)?(s.gate_dir>0?Right:Left):0;
            pressed=0;
        }
    }
    int dx=!!(buttons&Right)-!!(buttons&Left);
    const int dy=!!(buttons&Down)-!!(buttons&Up);
    const bool water=probe(m,s,0,-1)==0x23;
    if(s.recoil>=0) {
        // B5:$8522–8538 sets the initial push; then $820F adds air steering.
        if(s.recoil) s.recoil_vx=std::clamp(s.recoil_vx+32*dx,-256,256);
        const int total=s.recoil_fraction+s.recoil_vx;
        dx=total>=0?total/256:-((-total+255)/256);
        s.recoil_fraction=total-256*dx;
    } else if(water&&dx) {
        s.wet_half^=1;
        if(s.wet_half) {s.face=dx;dx=0;}
    }
    if(!dx||s.climbing)s.gate_contact=0;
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
    for(int i=0;i<std::abs(dx);++i)walk(m,s,dx<0?-1:1);
    if(s.recoil<0&&(pressed&Jump)&&stand(m,s)&&!bit7(airborne_probe(m,s,0,-21))) {s.jump_frame=0;s.apex=-1;s.event=Event::Jumped;}
    int fall=stand(m,s)?0:2;
    if(s.recoil>=0) {
        const int frame=s.recoil++;
        fall=!frame?0:frame<=6?-4:frame<=22?apex_deltas[frame-7]:2;
        if(frame>22&&stand(m,s)){s.recoil=-1;fall=0;}
    } else if(s.jump_frame>=0) {
        const bool pop=s.hero==Hero::Popolon;
        const int count=pop?16:12, frame=s.jump_frame++;
        if(!frame)fall=0;
        else if(s.apex<0&&frame<=count&&(!pop||(buttons&Jump))) {
            // B5:$8448–8467: $C8 bit 6 halves the rise; $1A parity
            // halves the rate at which the ascent counter is decremented.
            fall=water?-2:-4;
            if(water&&!(s.tick&1))--s.jump_frame;
        }
        else {
            if(s.apex<0)s.apex=frame+(frame<=count);
            const int phase=frame-s.apex;
            fall=phase<0?0:phase<int(std::size(apex_deltas))?apex_deltas[phase]:5;
        }
    }
    if(water&&s.apex>=0)fall/=2;
    for(int i=0;i<std::abs(fall);++i) {
        if(fall<0) {
            if(bit7(airborne_probe(m,s,-6,-21)|airborne_probe(m,s,6,-21))) {
                // B5:$85F2–85FB clips Y without resetting the jump clock.
                // Keep that clock when moving across an unsupported gap
                // under a low roof. Retain the port's short bounce above
                // solid terrain at the next 16 px collision boundary.
                const int support=(16-s.here.at.y%16)%16;
                if(!dx||bit7(probe(m,s,-6,support)|probe(m,s,6,support)))s.jump_frame=-1;
                break;
            }
            --s.here.at.y;
        } else {
            if(s.here.at.y>=239) {
                const auto below=pos(s);
                const Anchor landing{below.x,below.row+1,54};
                if(exists(m,s,landing)&&!bit7(zone(m,s).collision_at(layout_variant(m,s),landing))) row_cut(m,s,landing);
                else {damage(s,s.hp[static_cast<unsigned>(s.hero)]);break;}
            } else if(stand(m,s)) {s.jump_frame=-1;break;}
            else ++s.here.at.y;
        }
    }
    s.grounded=stand(m,s)&&(s.jump_frame<0||fall>0);
    if(s.grounded) {
        s.jump_frame=-1;
        if(s.recoil>6)s.recoil=-1;
    }
    const auto floor=probe(m,s,0,-1);
    // Hazard/contact classes remain distinct from bit 7 (solid).
    if(floor==0x24)damage(s,1);
    if(!s.arena&&!is_rescue(m,s))s.camera=zone(m,s).centered_camera(s.here.at.x);
    // Offscreen columns are rebuilt as they stream in. Never apply a strip's
    // edits to another row, nor to another sector that occupies the same slot.
    s.terrain.erase(std::remove_if(s.terrain.begin(),s.terrain.end(),[&](const TerrainEdit& e) {
        const int x=e.col*page_width+16*(e.index%16);
        return x+16<=s.camera||x>=s.camera+page_width||zone(m,s).page_id(layout_variant(m,s),s.here.at.row,e.col)!=e.page;
    }),s.terrain.end());
}

bool near(const Run& s,int x,int y,int dx,int dy) {
    return std::abs(s.here.at.x-x)<=dx&&std::abs(s.here.at.y-y)<=dy;
}
bool placed_pickup(const Object& o) {return o.id>=5&&o.id<=10;}
bool picked_up(const Run& s,const Object& o) {return o.arg>=0x40&&s.has(o.arg);}
bool blade(const Run& s,int x,int y,int padding=0) {
    const int d=(x-s.here.at.x)*s.face;
    return s.swing>attack_ticks-active_ticks&&d>=-padding&&d<=20+padding&&std::abs(s.here.at.y-y)<=14+padding;
}
void get_item(Run& s,int id) {
    if(s.has(id))return;
    const bool great=id>=int(great_key(0))&&id<=int(great_key(5));
    const auto old_capacity=vitality_capacity(s.inventory);
    s.gain(id);s.event=Event::Pickup;
    if(is_subweapon(id))s.subweapon=id;
    // B7:$E563–E595 raises both caps by 8, refilling only live heroes.
    const auto capacity=vitality_capacity(s.inventory);
    if(great&&capacity>old_capacity)for(auto& vitality:s.hp)if(vitality)vitality=capacity;
    announce(s,great?"GREAT KEY":"ITEM FOUND");
}
void sync_actors(const Map& m,Run& s) {
    const auto& records=zone(m,s).objects;
    const auto in_range=[&](const Object& o) {
        if(o.at.row!=s.here.at.row||o.at.x<s.camera-enemy_margin||o.at.x>=s.camera+width+enemy_margin)return false;
        if(o.id==2||o.id==3)return !s.has(o.arg);
        if(placed_pickup(o))return !picked_up(s,o);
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
bool abrade(const Map& m,Run& s,Anchor at) {
    const auto& z=zone(m,s);
    const auto variant=layout_variant(m,s);
    const auto* q=z.cover_at(variant,at);
    if(!q||!(z.collision_at(variant,at,s.terrain)&0x10))return false;
    const auto col=at.x/page_width;
    const auto id=z.page_id(variant,at.row,col);
    const auto it=std::find_if(s.terrain.begin(),s.terrain.end(),[&](const TerrainEdit& e) {
        return e.col==col&&e.index==q->index&&e.page==id;
    });
    // B7:$F6FA–F724 increments the packed overlay and leaves base phase 0 alone.
    if(it==s.terrain.end())s.terrain.push_back({col,q->index,id,2});
    else if(it->phase==0)return false;
    else it->phase=rom::Byte((it->phase+1)&3);
    return true;
}
void update_sword_probe(const Map& m,Run& s) {
    if(!s.sword_probe_age)return;
    const auto age=s.sword_probe_age++;
    const int x=s.sword_probe_x+s.sword_probe_face*2*age;
    if(age%8==0) {
        const Anchor a{x,s.here.at.row,s.sword_probe_y};
        const bool hit=abrade(m,s,a)||abrade(m,s,{x+8*s.sword_probe_face,a.row,a.y});
        if(hit)s.event=Event::Hit;
        // EF4C/EF56 starts a $10 span countdown for sword slot $02.
        // This port uses the leading trace; original Aphrodite/trailing
        // traces and other tools still require separate verification.
        if(!hit||age==(s.has(0x02)?16:1)*8)s.sword_probe_age=0;
    }
}
void blast(ToolProjectile& t) {t.kind=ToolShot::Blast;t.age=0;t.vy256=0;t.armed=false;}
void update_tools(const Map& m,Run& s,bool fire) {
    const auto& z=zone(m,s);
    const auto at=s.here.at;
    const auto variant=layout_variant(m,s);
    for(auto& t:s.tools) {
        switch(t.kind) {
        case ToolShot::None: break;
        case ToolShot::Balloon: {
            // B7:$F09C–F0B5/$F19B: y = foot - 24, velocity starts
            // at zero and the signed 8.8 acceleration is $FFFE in the
            // two RAM bytes (integer $FF, fraction $FE).
            t.vy256-=2;
            t.y256+=t.vy256;
            const int y=t.y256>>8;
            if(y<hud_height||t.x<s.camera+4||t.x>=s.camera+248)t={};
            else {
                const auto collision=z.collision_at(variant,{t.x,at.row,y},s.terrain);
                if(collision&0x10)blast(t);
                else if(collision&0x80)t={};
            }
            break;
        }
        case ToolShot::Mine:
            // B7:$F325: armed only once the player leaves the 16 px radius.
            if(std::abs(t.x-at.x)>=16)t.armed=true;
            if(++t.age>=256)blast(t);
            break;
        case ToolShot::Blast: {
            // B7:$F350–F3A4: age $80 terminates the blast; every eighth
            // tick one of four signed relative collision probes advances it.
            if(++t.age==128) {t={};break;}
            if(t.age%8==0) {
                constexpr int dx[]{-8,-8,8,8},dy[]{-10,10,-10,10};
                const int i=(t.age/8)&3;
                const int y=(t.y256>>8)+dy[i];
                if(y>=hud_height&&y<height&&abrade(m,s,{t.x+dx[i],at.row,y}))s.event=Event::Hit;
            }
            break;
        }
        }
    }
    if(!fire||!s.arrows)return;
    const int item=s.subweapon?s.subweapon:s.has(balloon_item)?balloon_item:mine_item;
    if(!is_subweapon(item)||!s.has(item)||(item==mine_item&&(!s.grounded||s.climbing)))return;
    // B7:$F004–F012: two slots for Popolon; Earring $0F or
    // Aphrodite selects the three-slot count.
    const auto end=s.tools.begin()+(s.hero==Hero::Popolon&&!s.has(0x0f)?2:3);
    const auto it=std::find_if(s.tools.begin(),end,[](const auto& t){return t.kind==ToolShot::None;});
    if(it==end)return;
    const int y=at.y-(item==balloon_item?24:4);
    if(y<hud_height)return;
    *it={item==balloon_item?ToolShot::Balloon:ToolShot::Mine,at.x+(s.face>0?3:-1),y*256,0,0};
    --s.arrows;
    s.event=Event::ArrowShot;
}
void act(const Map& m,Run& s,uint8_t pressed) {
    if(s.swing)--s.swing;
    if(s.hurt)--s.hurt;
    const bool subweapon=(pressed&Shoot)||((pressed&Attack)&&(s.previous&Up));
    if((pressed&Attack)&&!subweapon&&!s.swing) {
        for(auto& a:s.actors)a.struck=false;
        s.swing=attack_ticks;s.event=Event::Sword;
        if(!s.sword_probe_age&&(s.has(0x01)||s.has(0x02))) {
            s.sword_probe_age=1;s.sword_probe_face=s.face;
            s.sword_probe_x=s.here.at.x+8*s.face;s.sword_probe_y=s.here.at.y-10;
        }
    }
    update_sword_probe(m,s);
    update_tools(m,s,subweapon);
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
        if(placed_pickup(o)) {
            if(a.hp&&!picked_up(s,o)&&near(s,a.x,a.y,12,14)) {
                // B7:$E8E4/$EA6A/$C36C: set the object flag and add a
                // BCD quantity from $C3BA..BC (arrows) or $C3BD..BF (coins).
                constexpr int quantities[]{5,10,50,1,10,50};
                if(o.arg>=0x40)s.gain(o.arg);
                auto& count=o.id<=7?s.arrows:s.coins;
                count=std::min(o.id<=7?255:999,count+quantities[o.id-5]);
                a.hp=0;s.event=Event::Pickup;
            }
            continue;
        }
        if(o.id<0x10||(s.arena&&s.boss_intro))continue;
        const bool boss=is_boss(s.here.world,o.id);
        if(!a.hp)continue;
        if(a.stun)--a.stun;
        ++a.age;
        if(boss)boss_move(s,a,o);
        else if(o.id==0x17) {
            // Walking phase, B5:$98BB/$98D3–98FF: quarter-pixel pace;
            // turn at a solid head sample or a missing front foothold.
            if(a.age%4==0) {
                const auto tile=[&](int dy){return z.collision_at(layout_variant(m,s),{a.x+8*a.direction,o.at.row,a.y+dy},s.terrain);};
                if((tile(-8)&0x40)||!(tile(8)&0x40))a.direction=-a.direction;
                else a.x+=a.direction;
            }
        } else if(a.age%2==0) {
            const auto front=z.collision_at(layout_variant(m,s),{a.x+5*a.direction,o.at.row,a.y-6},s.terrain);
            if(bit7(front)||std::abs(a.x+a.direction-o.at.x)>32)a.direction=-a.direction;
            else a.x+=a.direction;
        }
        const bool sword_hit=!a.struck&&blade(s,a.x,a.y,boss?12:2);
        bool tool_hit=false;
        if(!a.stun)for(auto& t:s.tools) {
            const bool impact=t.kind==ToolShot::Balloon||(t.kind==ToolShot::Mine&&t.armed);
            const bool explosion=t.kind==ToolShot::Blast;
            if((impact||explosion)&&std::abs(t.x-a.x)<(explosion?18:10)&&std::abs((t.y256>>8)-a.y+10)<(explosion?18:12)) {
                tool_hit=true;
                if(impact)blast(t);
                break;
            }
        }
        if(!a.stun&&(sword_hit||tool_hit)) {
            if(sword_hit)a.struck=true;
            a.stun=10;
            a.hp=std::max(0,a.hp-(boss?8:1));s.event=Event::Hit;
            if(!a.hp) {
                if(boss) {s.reward=boss_reward_ticks;s.projectiles={};s.event=Event::Defeat;}
                else s.coins=std::min(999,s.coins+1);
            }
        }
        // Raw operands can exceed this port's eight-segment HP scale. Apply
        // them on the native scale before rounding to a visible HUD segment.
        const bool skeleton=o.id==0x17;
        if(a.hp&&near(s,a.x,a.y,skeleton?16:boss?15:10,skeleton?22:boss?18:12)) {
            const bool knocked=skeleton&&!s.grounded&&!s.climbing&&!s.hurt&&o.contact_operand<0;
            damage(s,(std::max(0,-o.contact_operand)+3)/4);
            if(knocked&&s.mode==Mode::Castle) {
                // B7:$E874–E88D -> B5:$850F–855A. Re-enter the rising
                // phase even if the normal jump is already at its apex.
                s.recoil=0;s.recoil_vx=s.here.at.x>=a.x?256:-256;s.recoil_fraction=0;
                s.jump_frame=s.apex=-1;
            }
        }
        if(s.mode==Mode::Dead)return;
    }
    if(s.mode==Mode::Dead)return;
    for(auto& b:s.projectiles)if(b.ttl) {
        --b.ttl;b.x+=b.vx;b.y+=b.vy;
        if(bit7(probe(m,s,b.x-s.here.at.x,b.y-s.here.at.y)))b.ttl=0;
        else if(near(s,b.x,b.y+8,7,11)) {damage(s,1);b.ttl=0;}
    }
    if(s.key_visible) {
        if(s.key_y<height-1&&!bit7(z.collision_at(layout_variant(m,s),{640,s.here.at.row,s.key_y},s.terrain)))++s.key_y;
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
        // B7:$E6F9/$E6FB change the camera and high X byte only.
        travel(s,{s.here.world,{2*page_width+s.here.at.x%page_width,z.height,s.here.at.y}});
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
    } else if(w==5&&s.here.at.row==z.height&&(slot==4||slot==5)) {
        // The pre-key lobby door restores the saved outside position via
        // B7:$FC58/$FB09. Only slot 5 with $27 takes the $FC75 rescue branch.
        if(slot==4)travel(s,s.lobby_return);
        else travel(s,{5,{1152,z.height,s.here.at.y}});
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
            if(s.has(id)&&id!=arrow_bundle)announce(s,"ALREADY OWNED");
            else {
                const int price=d.prices[static_cast<unsigned>(s.hero)];
                if(s.coins<price)announce(s,"NEED MORE COINS");
                else {
                    s.coins-=price;
                    // B7:$F9C0–FA08: $21 sells 30 shots, not ownership.
                    if(id==arrow_bundle) {s.arrows=std::min(255,s.arrows+30);s.event=Event::Pickup;}
                    else get_item(s,id);
                }
            }
            break;
        }
        case 8: s.event=Event::Save;break;
        case 0x19: {
            const auto cap=vitality_capacity(s.inventory);
            s.hp={cap,cap};s.event=Event::Chime;break;
        }
        default: announce(s,"LISTEN TO THE SHRINE");break;
    }
    s.service=-1;
}
}

void preview_motion(const Map& m,Run& s,uint8_t input) {
    const uint8_t pressed=input&~s.previous;
    s.previous=input;
    move(m,s,input,pressed);
}

int vitality_capacity(const std::array<uint8_t,16>& inventory) {
    // All six Great Key bits occupy the low six bits of the same byte.
    constexpr auto base=great_key(0)/8;
    int capacity=max_hp;
    for(unsigned w=0;w<=5;++w)if(inventory[base]&(0x80>>(great_key(w)%8)))capacity+=8;
    return std::min(capacity,0x30); // B7:$E587 CMP #$31
}
bool can_pass_gate(const Run& s,rom::Byte collision) {
    // B5:$86D3–86F3 / $8723–$8726. Doors need Popolon for E1;
    // E2 needs the corresponding item only for Popolon/W2 or Aphrodite/W3.
    if(collision==0xe1)return s.hero==Hero::Popolon;
    if(collision!=0xe2)return false;
    return s.hero==Hero::Popolon?s.here.world!=2||s.has(0x0e):s.here.world!=3||s.has(0x0d);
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
    // B7:$FB42 CMP #$14 leaves C set for $FB4A ADC #$20.
    if(!s.here.world&&d.parameters[0]==0x14&&slot>=1&&slot<=5&&!s.has(great_key(static_cast<int>(slot)-1)))
        return DoorLock::MissingGreatKey;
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
            if((pressed&(Up|Down|Shoot))&&s.has(balloon_item)&&s.has(mine_item))
                s.subweapon=s.subweapon==mine_item?balloon_item:mine_item;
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
    if(s.gate_ticks==1)s.gate_ticks=0;
    else if(s.gate_ticks) {move(m,s,buttons,pressed);if(s.mode==Mode::Castle)act(m,s,0);return;}
    if(s.service>=0) {service(s,z.services[s.service],pressed);return;}
    if(pressed&Start) {s.selected=s.hero;s.mode=Mode::SelectOpening;s.timer=menu_ticks;return;}
    if(s.here.world>0&&s.here.at.row==z.height&&s.here.at.x/page_width==1&&!s.arena&&!s.has(great_key(s.here.world))) {
        process_chant(m,s,pressed);
        if(s.mode==Mode::Travel)return;
    }
    if((pressed&Down)&&!s.arena)if(const auto* d=z.door_at(layout_variant(m,s),s.here.at,s.terrain)) {door(m,s,*d);return;}
    move(m,s,buttons,pressed);
    if(s.mode==Mode::Castle)act(m,s,pressed);
}
} // namespace galious::fc
