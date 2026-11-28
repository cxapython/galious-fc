#pragma once

#include "fc_map.hpp"
#include "game.hpp"

namespace galious::fc {

// A play position is not a sector number: sectors can recur in several matrices.
struct Location {
    int world{};
    Anchor at{};
    bool operator==(const Location& b) const {return world==b.world&&at==b.at;}
};

enum class DoorLock { None, MissingGreatKey, CastleSeal, ArenaInProgress, MissingFinalKey };
struct Actor {
    std::size_t record{};
    int x{}, y{}, hp{}, stun{}, direction{}, age{};
    bool open{}, struck{};
    auto fields() const {return std::tie(record,x,y,hp,stun,direction,age,open,struck);}
    bool operator==(const Actor& b) const {return fields()==b.fields();}
};
struct MovingLift {
    int id{}, direction{};
    Anchor at;
    bool operator==(const MovingLift& rhs) const {return id==rhs.id&&direction==rhs.direction&&at==rhs.at;}
};
constexpr int balloon_item=0x1e, mine_item=0x1d, arrow_bundle=0x21;
constexpr bool is_subweapon(int id) {return id==balloon_item||id==mine_item;}
enum class ToolShot { None, Balloon, Mine, Blast };
struct ToolProjectile {
    ToolShot kind{};
    int x{}, y256{}, vy256{}, age{};
    bool armed{};
    auto fields() const {return std::tie(kind,x,y256,vy256,age,armed);}
    bool operator==(const ToolProjectile& rhs) const {return fields()==rhs.fields();}
};
struct Run {
    uint32_t tick{};
    Mode mode=Mode::Title;
    Hero hero=Hero::Popolon, selected=Hero::Popolon;
    Location here{}, target{}, lobby_return{};
    int camera{}, face=1, timer{}, hurt{}, swing{}, jump_frame=-1, apex=-1, ladder_delay{};
    bool grounded{}, climbing{};
    int wet_half{}, recoil=-1, recoil_vx{}, recoil_fraction{};
    int gate_contact{}, gate_ticks{}, gate_dir{};
    uint8_t previous{};
    std::array<int,2> hp{{max_hp,max_hp}};
    std::array<uint8_t,16> inventory{};
    int coins{}, arrows{};
    int service=-1, chant_index{}, boss_intro{}, boss_age{}, reward{}, key_y{};
    bool arena{}, key_visible{};
    std::vector<Actor> actors;
    TerrainEdits terrain;
    std::array<MovingLift,2> lifts{};
    int sword_probe_age{}, sword_probe_x{}, sword_probe_y{}, sword_probe_face{};
    std::array<Bolt,8> projectiles{};
    int subweapon{};
    std::array<ToolProjectile,3> tools{};
    Event event=Event::None;
    std::string_view notice{};
    int notice_ticks{};
    bool has(unsigned id) const {return id<128&&(inventory[id/8]&(0x80>>(id%8)));}
    void gain(unsigned id) {if(id<128)inventory[id/8]|=uint8_t(0x80>>(id%8));}
    auto fields() const {
        return std::tie(tick,mode,hero,selected,here,target,lobby_return,camera,face,timer,hurt,swing,jump_frame,apex,ladder_delay,grounded,
            climbing,wet_half,recoil,recoil_vx,recoil_fraction,gate_contact,gate_ticks,gate_dir,previous,hp,inventory,coins,arrows,service,chant_index,boss_intro,boss_age,reward,key_y,arena,key_visible,
            actors,terrain,lifts,sword_probe_age,sword_probe_x,sword_probe_y,sword_probe_face,projectiles,subweapon,tools,event,notice,notice_ticks);
    }
};

constexpr unsigned great_key(int world) {return 0x22+world;}
int vitality_capacity(const std::array<uint8_t,16>& inventory);
unsigned layout_variant(const Map& map,const Run& run);
void step(const Map& map,Run& run,uint8_t input);
void announce(Run& run,std::string_view message);
DoorLock door_lock(const Run& run,const Region& region,const Service& service);
bool can_pass_gate(const Run& run,rom::Byte collision);
bool is_boss(int world,int object);
bool is_rescue(const Map& map,const Run& run);

// Map saves are deliberately separate from the old Room-enum checkpoint.
struct Save {
    Location location;
    Hero hero{};
    std::array<int,2> hp{};
    std::array<uint8_t,16> inventory{};
    int coins{}, arrows{};
    bool ending{};
    int subweapon{};
};
bool can_save(const Run& run);
Save checkpoint(const Run& run);
bool restore(const Map& map,Run& run,const Save& saved);
void write_save(const std::filesystem::path& path,const Save& saved);
std::optional<Save> read_save(const std::filesystem::path& path);
} // namespace galious::fc
