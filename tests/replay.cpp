#include "game.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace galious;

void check(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

void ticks(State& s, int n, uint8_t input = 0) { for (int i=0; i<n; ++i) step(s,input); }

State new_game() {
    State s;
    step(s,Start);
    check(s.mode == Mode::Entering,"title -> black transition");
    ticks(s,27,Right);
    check(s.mode == Mode::Entering && s.x == spawn_x*unit,"input ignored in black transition");
    step(s,Right);
    check(s.mode == Mode::Castle && s.x == spawn_x*unit,"entry frame does not move");
    return s;
}

void switch_to(State& s, Hero who) {
    const int x = s.x, y = s.y;
    step(s,Start);
    ticks(s,menu_ticks,Left);
    check(s.mode == Mode::Select,"menu opens on time");
    step(s,0);
    step(s,who == Hero::Popolon ? Left : Right);
    check(s.selected == who,"menu selection");
    const auto before = s.hero;
    step(s,Jump);
    ticks(s,switch_ticks-1,Right);
    check(s.mode == Mode::SelectClosing && s.hero == before,"no early switch");
    step(s,Right);
    check(s.mode == Mode::Castle && s.hero == who && s.x == x && s.y == y,"switch preserves pose and camera");
}

struct JumpResult { int first_up, height_q8, touchdown; };
JumpResult jump(State s, int held) {
    const int floor = s.y;
    int highest = floor, first = 0;
    for (int i=0; i<100; ++i) {
        step(s,i < held ? Jump : 0);
        if (s.y < floor && !first) first = floor - s.y;
        highest = std::min(s.y,highest);
        if (s.grounded) return {first,floor-highest,i};
    }
    check(false,"jump did not land");
    return {};
}

struct Sample { int duration; uint8_t buttons; };
constexpr Sample replay[]{
    {1,Start},{30,0},{60,Left},{1,Attack},{11,0},  // E-5 practice target
    {228,Left},{1,Attack},{11,0},{77,Left},         // D-5 and hazard
    {1,Start},{17,0},{1,Right},{1,Jump},{15,0},
    {320,Right},{38,Right|Jump},{160,Right},        // F-5 upper walkway gap (or lower route)
    {1,Start},{17,0},{1,Left},{1,Jump},{15,0},
    {20,Left},{190,Left|Jump},{40,Left}
};

std::vector<State> trace() {
    State s;
    std::vector<State> states;
    for (const auto& sample : replay)
        for (int i=0; i<sample.duration; ++i) {
            step(s,sample.buttons);
            states.push_back(s);
        }
    return states;
}

int main() {
    State s = new_game();
    step(s,Right);
    check(s.x == (spawn_x+1)*unit && s.camera == width+1,"first controllable tick follows entry");
    const auto short_pop = jump(s,1), long_pop = jump(s,60);
    switch_to(s,Hero::Aphrodite);
    const auto short_aph = jump(s,1), long_aph = jump(s,60);
    check(short_pop.first_up == 4*unit && long_pop.first_up == 4*unit,"takeoff speed");
    check(short_pop.touchdown < long_pop.touchdown && short_pop.height_q8 < long_pop.height_q8,"Popolon variable jump");
    check(short_aph.touchdown == long_aph.touchdown && short_aph.height_q8 == long_aph.height_q8,"Aphrodite fixed jump");
    switch_to(s,Hero::Popolon);
    const int start = s.x;
    step(s,Right|Jump);
    step(s,Left|Jump);
    check(s.x == start+2*unit && s.face == -1,"air face turns but motion remains locked");
    ticks(s,long_pop.touchdown,Left);
    const int landed = s.x;
    step(s,Left);
    check(s.x == landed-unit,"grounded reversal");

    s = new_game();
    ticks(s,164,Right);
    check(s.room == Room::F5 && s.x == 548*unit && s.grounded,"walk to upper ledge");
    ticks(s,46,Right|Jump);
    check(s.x == 594*unit && s.grounded && s.y == spawn_y*unit,"long jump clears gap and lands on upper route");

    s = new_game();
    ticks(s,200,Left);
    check(s.x == (targets[1].x+targets[1].w+player_half)*unit,"target stops horizontal travel");
    step(s,Attack);
    check(s.swing == 9 && s.durability[1] == 1,"visible attack begins before damage");
    ticks(s,2,Attack);
    check(s.swing == 7 && s.durability[1] == 0,"damage window opens at offset 2");
    ticks(s,6,Attack);
    check(s.swing == 1,"visible sword ninth tick");
    step(s,Attack);
    check(s.swing == 0,"held sword does not auto-repeat");
    ticks(s,120,Left);
    check(s.room == Room::D5 && s.hp[0] == 4,"continuous cross-room movement and hazard hit");
    const int old_health = s.hp[0];
    ticks(s,50,Left);
    check(s.hp[0] == old_health,"no repeated damage during immunity");
    ticks(s,290,Right);
    check(s.room != Room::D5 && s.durability[1] == 0,"crossing preserves target state");
    check(new_game().durability[1] == 1,"fresh game reinitializes targets");

    const auto a = trace(), b = trace();
    std::array<bool,3> rooms{};
    std::array<bool,2> heroes{};
    bool saw_sword=false, saw_jump=false, crossed=false;
    for (size_t i=0; i<a.size(); ++i) {
        check(a[i].fields() == b[i].fields(),"same input diverged across all state fields");
        rooms[static_cast<int>(a[i].room)] = true;
        heroes[static_cast<int>(a[i].hero)] = true;
        saw_sword |= a[i].swing != 0;
        saw_jump |= a[i].vy < 0 && !a[i].hurt;
        if (i && a[i].room != a[i-1].room) {
            check(a[i].mode == Mode::Castle && std::abs(a[i].camera-a[i-1].camera) <= 1,"camera jumps or blanks at seam");
            crossed = true;
        }
    }
    check(rooms[0] && rooms[1] && rooms[2] && heroes[0] && heroes[1] && saw_sword && saw_jump && crossed,
          "fixture did not cover all three rooms, both heroes, jump, sword and continuous transitions");

    auto v = integer_viewport(321,285);
    check(v.scale == 1 && v.x == 32 && v.y == 22 && v.w == 256 && v.h == 240,"odd 1x viewport");
    v = integer_viewport(1282,962);
    check(v.scale == 4 && v.x == 129 && v.y == 1 && v.w == 1024 && v.h == 960,"Retina viewport");
    v = integer_viewport(3024,1964);
    check(v.scale == 8 && v.x == 488 && v.y == 22 && v.w == 2048 && v.h == 1920,"fullscreen viewport");
    check(integer_viewport(255,240).scale == 0,"never downsample a too-small drawable");
    std::cout << a.size() << " deterministic ticks; input->takeoff offset 0; landing offsets Popolon "
              << short_pop.touchdown << '/' << long_pop.touchdown << ", Aphrodite "
              << short_aph.touchdown << '/' << long_aph.touchdown << "; peak elevations (Q8) "
              << short_pop.height_q8 << '/' << long_pop.height_q8 << "/" << short_aph.height_q8 << '\n';
}
