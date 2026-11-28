#include "fc_game.hpp"

#include <algorithm>

namespace galious::fc {
namespace {
constexpr char save_tag[]="GFNATIVE1\n";
constexpr std::size_t save_size=29;
}
bool can_save(const Run& s) {
    if(s.mode==Mode::Ending)return true;
    if(s.mode!=Mode::Castle||s.arena||s.gate_ticks||s.service>=0||s.lobby_return.world||s.here.at.y<hud_height)return false;
    // A checkpoint restores static geometry and reinitializes lift phases.
    return std::none_of(s.lifts.begin(),s.lifts.end(),[&](const MovingLift& lift) {
        return lift.id&&lift.at.row==s.here.at.row&&lift.at.y-lift_foot_offset==s.here.at.y&&std::abs(lift.at.x-s.here.at.x)<20;
    });
}
Save checkpoint(const Run& s) {return {s.here,s.hero,s.hp,s.inventory,s.coins,s.arrows,s.mode==Mode::Ending,s.subweapon};}
bool restore(const Map& m,Run& s,const Save& data) {
    const auto [world,at]=data.location;
    const int h=static_cast<int>(data.hero);
    const int cap=vitality_capacity(data.inventory);
    if(world<0||world>5||h<0||h>1||data.hp[h]==0||at.x<0||at.y<hud_height||at.y>=height||
       data.coins<0||data.coins>999||data.arrows<0||data.arrows>255||
       std::any_of(data.hp.begin(),data.hp.end(),[cap](int hp){return hp<0||hp>cap;}))return false;
    Run next;
    next.tick=s.tick;next.previous=s.previous;next.here=data.location;next.target=next.here;
    next.hero=data.hero;next.selected=data.hero;next.hp=data.hp;next.inventory=data.inventory;
    next.coins=data.coins;next.arrows=data.arrows;
    if(data.subweapon&&(!is_subweapon(data.subweapon)||!next.has(data.subweapon)))return false;
    next.subweapon=data.subweapon;
    const auto& z=m.regions[world];
    if(at.row>=z.height&&!(data.ending&&is_rescue(m,next)))return false;
    const auto variant=layout_variant(m,next);
    if(!z.page_at(variant,at.row,at.x/page_width)||(data.ending&&(!is_rescue(m,next)||!next.has(great_key(5)))))return false;
    next.mode=data.ending?Mode::Ending:Mode::Castle;
    next.camera=is_rescue(m,next)?4*page_width:z.centered_camera(at.x);
    next.grounded=(z.collision_at(variant,{at.x-6,at.row,at.y})|z.collision_at(variant,{at.x+6,at.row,at.y}))&0x80;
    next.event=Event::Save;
    s=std::move(next);
    return true;
}
void write_save(const std::filesystem::path& path,const Save& s) {
    const auto u=[](int v){return static_cast<rom::Byte>(v);};
    const auto& [x,row,y]=s.location.at;
    rom::Bytes data{u(s.location.world),u(x),u(x>>8),u(row),u(y),u(static_cast<int>(s.hero)),u(s.hp[0]),u(s.hp[1]),
        u(s.coins),u(s.coins>>8),u(s.arrows),u(s.ending),u(s.subweapon)};
    data.insert(data.end(),s.inventory.begin(),s.inventory.end());
    rom::write_cache(path,save_tag,data);
}
std::optional<Save> read_save(const std::filesystem::path& path) {
    if(path.empty())return std::nullopt;
    try {
        const auto d=rom::read_cache(path,save_tag,save_size);
        if(d[5]>1||d[11]>1||(d[12]&&!is_subweapon(d[12])))return std::nullopt;
        Save save{{d[0],{d[1]+256*d[2],d[3],d[4]}},static_cast<Hero>(d[5]),{d[6],d[7]}, {},d[8]+256*d[9],d[10],d[11]!=0,d[12]};
        std::copy(d.begin()+13,d.end(),save.inventory.begin());
        return save;
    } catch(const std::exception&) {return std::nullopt;}
}
} // namespace galious::fc
