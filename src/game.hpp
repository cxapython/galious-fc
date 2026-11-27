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
constexpr int attack_ticks = 9, active_ticks = 4, menu_ticks = 16, switch_ticks = 14;
constexpr int immunity_ticks = 128, transition_ticks = 20, max_hp = 8;

enum Button : uint8_t { Left=1, Right=2, Jump=4, Attack=8, Start=16, Up=32, Down=64, Shoot=128 };
enum class Mode { Title, Entering, Castle, SelectOpening, Select, SelectClosing, Travel, Dead };
enum class Hero { Popolon, Aphrodite };
enum class Room : uint8_t {
    D5, E5, F5, F4, F6, F7, D6, D7,
    W1D1, W1E1, W1F1, W1C2, W1D2, W1F2, W1G2, W1B3, W1C3, W1E3, W1G3, W1H3,
    W1A4, W1B4, W1D4, W1E4, W1F4, W1H4, W1I4, W1A5, W1B5, W1C5, W1E5, W1G5, W1H5, W1I5,
    W1B6, W1C6, W1D6, W1E6, W1F6, W1G6, W1H6, W1C7, W1D7, W1E7, W1F7, W1G7, Count
};
enum Item : uint8_t {
    CastleMap, CastleKey, Arrow, Wing, Ring, ForestMap, MongolianSword, HolyWater, Rod,
    Shield, Mantle, Necklace, Wear, BossKey, ItemCount, NoItem=255
};
constexpr uint32_t flag(Item i) { return uint32_t{1} << i; }
enum class Event : uint8_t { None, Jumped, Sword, ArrowShot, Hit, Hurt, Pickup, Door, Defeat, BossAwake, Save, Chime };
enum class EnemyKind : uint8_t { Slime, Bat };
enum class Lock : uint8_t { None, Key, Mine, Sword };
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
};
constexpr bool shared_castle(Room r) { return r <= Room::F5; }
constexpr bool in_forest(Room r) { return r >= Room::W1D1 && r < Room::Count; }
const RoomSpec& room_spec(Room r);
std::string_view item_name(Item i);

struct Bolt {
    int x=0, y=0, vx=0, vy=0, ttl=0, split=0;
    auto fields() const {return std::tie(x,y,vx,vy,ttl,split);}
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
    int jump_age=-1, jump_origin=0, held_jump=0;
    bool grounded=true;
    int camera=width, timer=0;
    int swing=0, struck=0;
    int hurt=0, hurt_walk=0, hurt_direction=0;
    std::array<int,2> hp{{max_hp,max_hp}};
    uint8_t previous=0;
    uint32_t items=0;
    int coins=0, arrows=0;
    Room destination=Room::E5;
    int arrival_x=spawn_x, arrival_y=spawn_y;
    int age=0, encounter_locale=0, block_hp=0;
    std::array<int,2> enemy_hp{}, enemy_cooldown{};
    int chant=0, boss_hp=0, boss_age=0, boss_cooldown=0;
    bool chanting=false, bridge=false, returned=false;
    std::array<Bolt,2> shots{};
    std::array<Bolt,8> bones{};
    Event event=Event::None;
    std::string_view notice{};
    int notice_ticks=0;
    bool has(Item i) const {return (items & flag(i))!=0;}
    bool arena_lock() const {return room==Room::W1E3 && boss_hp>0;}
    auto fields() const {
        return std::tie(tick,mode,hero,selected,room,x,y,vy,air_direction,face,jump_age,jump_origin,held_jump,
            grounded,camera,timer,swing,struck,hurt,hurt_walk,hurt_direction,hp,previous,items,coins,arrows,
            destination,arrival_x,arrival_y,age,encounter_locale,block_hp,enemy_hp,enemy_cooldown,chant,
            boss_hp,boss_age,boss_cooldown,chanting,bridge,returned,shots,bones,event,notice,notice_ticks);
    }
};

void step(State& state,uint8_t buttons);
void enter_checkpoint(State& state, Room r);
Rect enemy_body(const State& s, size_t i);
Rect dragon_head(const State& s);
void announce(State& s, std::string_view text);

struct Viewport {int x,y,w,h,scale;};
Viewport integer_viewport(int pixels_w,int pixels_h);
}  // namespace galious
