#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <vector>

namespace galious {

constexpr int width = 256, height = 240, hz = 60, unit = 256;
constexpr int castle_width = 3 * width;
constexpr int player_half = 6, player_height = 22;
constexpr int spawn_x = 384, spawn_y = 96;
constexpr int attack_ticks = 12, attack_pose_ticks = 9, active_ticks = 4, menu_ticks = 16, switch_ticks = 14;
constexpr int immunity_ticks = 128, transition_ticks = 20, max_hp = 8;
// B7:$D5E8 seeds the defeat timer; B5:$8A76 decrements it to
// $40 before the Great Key is spawned by B5:$8C6B.
constexpr int boss_reward_ticks = (0x19 - 0x40 + 0x100) % 0x100;

enum Button : uint8_t { Left=1, Right=2, Jump=4, Attack=8, Start=16, Up=32, Down=64, Shoot=128 };
enum class Mode { Title, Entering, Castle, SelectOpening, Select, SelectClosing, Travel, Dead, Ending };
enum class Hero { Popolon, Aphrodite };
enum class Room : uint8_t {
    D5, E5, F5, F4, F6, F7, D6, D7,
    W1D1, W1E1, W1F1, W1C2, W1D2, W1F2, W1G2, W1B3, W1C3, W1E3, W1G3, W1H3,
    W1A4, W1B4, W1D4, W1E4, W1F4, W1H4, W1I4, W1A5, W1B5, W1C5, W1E5, W1G5, W1H5, W1I5,
    W1B6, W1C6, W1D6, W1E6, W1F6, W1G6, W1H6, W1C7, W1D7, W1E7, W1F7, W1G7,
    CA4, CC4, CC5, CB7, CC7, CA9, CD2, CE3, CI4, CK4, CE1, CF1, CH7, CI7, CJ7, CH8, CE8, CF8, CB3, CH2, CJ6,
    W2H2, W2I1, W2G1, W2B1, W2B2, W2D2, W2E1, W2E3, W2E4, W2G4, W2D5, W2B5, W2A6, W2D6, W2G6, W2H6, W2I6,
    W3D9, W3D8, W3B8, W3C3, W3C5, W3D5, W3E5, W3F4, W3F6, W3D2, W3E3, W3D7, W3A9, W3G9, W3C1,
    W4E11, W4D10, W4C10, W4C9, W4A11, W4B8, W4C8, W4D8, W4C7, W4C6, W4D5, W4A4, W4D3, W4B1, W4E2, W4E1,
    W5F5, W5G5, W5G4, W5G3, W5F4, W5F3, W5E3, W5E4, W5E5, W5D5, W5A5, W5H4, W5I4, W5K6, W5F1,
    RescueGate, RescueStair, RescueVault, Count
};
enum Item : uint8_t {
    CastleMap, CastleKey, Arrow, Wing, Ring, ForestMap, MongolianSword, HolyWater, Rod,
    Shield, Mantle, Necklace, Wear, BossKey, Lamp, Ceramic, Salt, Boots, Sabre, Bottle, VolcanoMap, Balloon, Onion, Bracelet, Candle, VolcanoWater, Key2,
    GraveMap, Mine, Pendant, Earring, RollingFire, Oar, Key3, IceMap, GreatShield, Muramasa, Puppet, Parasol, Belt, Key4,
    RuinMap, Cross, Bible, Harp, Key5, Quiver1, Quiver2, Quiver3, Quiver4, Cache1, Cache2, Water2Rod, RuinRod, VolcanoMantle, GraveRod, GraveMantle, GraveWater, IceWater, IceMantle, IceRod, IceFire, IceQuiver, RuinMantle, RuinWater,
    ItemCount, NoItem=255
};
using Inventory=__uint128_t; // Apple clang arm64; packet serialization is explicitly byte-wise.
static_assert(ItemCount<=72);
constexpr Inventory flag(Item i) { return i<ItemCount?Inventory{1} << i:0; }
constexpr std::array<Item,6> keys{{CastleKey,BossKey,Key2,Key3,Key4,Key5}};
constexpr std::array<Item,6> maps{{CastleMap,ForestMap,VolcanoMap,GraveMap,IceMap,RuinMap}};
constexpr bool is_reward(Item i) {return i==BossKey||i==Key2||i==Key3||i==Key4||i==Key5;}
enum class Event : uint8_t { None, Jumped, Sword, ArrowShot, Hit, Hurt, Pickup, Door, Defeat, BossAwake, Save, Chime };
enum class EnemyKind : uint8_t { Slime, Bat, Ember, Wraith, Icicle, Sentinel };
enum class Lock : uint8_t { None, Key, Mine, Sword, Key2, Key3, Key4, Key5, Balloon, Onion, Women, Men, Oar, Puppet, Harp, Salt, FinalKey };
enum class Feature : uint8_t { None, Save, Revive, Fairy, Steam, Water, Dark, NoJump, Bridge, FallingRock };
enum class Weapon : uint8_t { Arrow, Ceramic, Balloon, Mine, Fire, IceFire, Count };
struct Rect { int x, y, w, h; };
struct Exit { Button button; Room to; int x, y; int arrive_x, arrive_y; Lock lock; };
struct Loot { Item item; int x,y; int price; };
struct EnemySpawn { EnemyKind kind; int x, lo, hi, y; uint8_t hp; };
struct RoomSpec {
    std::string_view label;
    std::vector<Rect> blocks;
    std::vector<Rect> hazards;
    std::vector<Exit> exits;
    std::vector<Loot> loot;
    std::vector<EnemySpawn> enemies;
    Rect breakable{};
    std::string_view inscription;
    int marker_x = 0;
    Feature feature=Feature::None;
};
constexpr bool shared_castle(Room r) { return r <= Room::F5; }
constexpr bool in_forest(Room r) { return r >= Room::W1D1 && r <= Room::W1G7; }
constexpr int region(Room r) {
    return r>=Room::RescueGate?6:r>=Room::W5F5?5:r>=Room::W4E11?4:r>=Room::W3D9?3:r>=Room::W2H2?2:in_forest(r)?1:0;
}
constexpr std::array<Room,6> gates{{Room::D6,Room::F7,Room::CA4,Room::CI4,Room::CE1,Room::CH8}};
constexpr std::array<Room,6> entries{{Room::E5,Room::W1A5,Room::W2H2,Room::W3D9,Room::W4E11,Room::W5F5}};
constexpr std::array<Room,6> arenas{{Room::Count,Room::W1E3,Room::W2I6,Room::W3C1,Room::W4E1,Room::W5F1}};
constexpr int boss_at(Room r) {const int w=region(r);return w>0&&w<6&&arenas[w]==r?w:0;}
struct BossSpec {std::string_view name, hint; std::array<Button,12> keys; int length, hp, intro;};
const BossSpec& boss_spec(int world);
const RoomSpec& room_spec(Room r);
std::string_view item_name(Item i);

struct Bolt {
    int x=0, y=0, vx=0, vy=0, ttl=0, split=0;
    Weapon weapon=Weapon::Arrow;
    auto fields() const {return std::tie(x,y,vx,vy,ttl,split,weapon);}
    bool operator==(const Bolt& other) const {return fields()==other.fields();}
};
struct State {
    uint32_t tick = 0;
    Mode mode = Mode::Title;
    Hero hero = Hero::Popolon;
    Hero selected = Hero::Popolon;
    Room room = Room::E5;
    int x = spawn_x * unit, y = spawn_y * unit;
    int vy=0, air_direction=0, face=1;
    int jump_age=-1, apex_start=-1;
    bool grounded=true;
    int camera=width, timer=0;
    int swing=0, struck=0;
    int hurt=0, hurt_walk=0, hurt_direction=0;
    std::array<int,2> hp{{max_hp,max_hp}};
    uint8_t previous=0;
    Inventory items=0;
    uint8_t visited=0;
    Weapon weapon=Weapon::Arrow;
    int experience=0;
    bool puppet_bridge=false, ending=false;
    int coins=0, arrows=0;
    Room destination=Room::E5;
    int arrival_x=spawn_x, arrival_y=spawn_y;
    int age=0, encounter_locale=0, block_hp=0;
    std::array<int,2> enemy_hp{}, enemy_cooldown{};
    int chant=0, boss_hp=0, boss_age=0, boss_cooldown=0, boss_intro=0, boss_reward=0;
    bool chanting=false, bridge=false, returned=false;
    std::array<Bolt,3> shots{};
    std::array<Bolt,8> bones{};
    Event event=Event::None;
    std::string_view notice{};
    int notice_ticks=0;
    bool has(Item i) const {return (items & flag(i))!=0;}
    bool boss_key_visible() const {return boss_hp<0&&!boss_reward;}
    bool arena_lock() const {return boss_at(room) && (boss_hp>0||boss_intro>0||boss_reward>0);}
    auto fields() const {
        return std::tie(tick,mode,hero,selected,room,x,y,vy,air_direction,face,jump_age,apex_start,
            grounded,camera,timer,swing,struck,hurt,hurt_walk,hurt_direction,hp,previous,items,coins,arrows,
            destination,arrival_x,arrival_y,age,encounter_locale,block_hp,enemy_hp,enemy_cooldown,visited,weapon,experience,puppet_bridge,ending,chant,
            boss_hp,boss_age,boss_cooldown,boss_intro,boss_reward,chanting,bridge,returned,shots,bones,event,notice,notice_ticks);
    }
};

void step(State& state,uint8_t buttons);
void enter_checkpoint(State& state, Room r);
Rect enemy_body(const State& s, size_t i);
Rect dragon_head(const State& s);
int loot_price(const State& s,const Loot& loot);
void announce(State& s, std::string_view text);

struct Viewport {int x,y,w,h,scale;};
Viewport integer_viewport(int pixels_w,int pixels_h);
}  // namespace galious
