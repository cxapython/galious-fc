#pragma once
#include "game.hpp"
#include <vector>

namespace galious::fixtures {
// Authored input only. No branching on the game state, no ROM or emulator movie.
inline std::vector<uint8_t> first_world_inputs() {
    std::vector<uint8_t> input;
    auto run=[&](int count,uint8_t buttons){input.insert(input.end(),count,buttons);};
    auto tap=[&](int repetitions,int rest,uint8_t movement){
        for(int i=0;i<repetitions;++i) {run(1,movement|Attack);run(rest,movement);}
    };
    // Fresh title, collect Castle Map, walk off the F-5 ledge.
    run(1,Start);
    run(28,0);
    run(74,Left);
    run(255,Right);
    run(24,0);
    run(36,Right);
    tap(5,11,Right);
    run(1,Right|Attack);
    run(5,Right);
    run(1,Down);
    run(20,0);
    // F-6: Devil Wing and patrol; F-7: use Great Key.
    tap(12,11,Right);
    run(1,0);
    run(1,Down);
    run(20,0);
    tap(12,11,Right);
    run(1,Down);
    run(20,0);
    // W1 A-5 to C-5, kill enough guards to buy the sword.
    run(173,Right);
    run(20,0);
    tap(12,11,Right);
    run(1,Right|Attack);
    run(54,Right);
    run(20,0);
    tap(13,11,Right);
    tap(8,11,Left);
    run(1,Left|Attack);
    run(9,Left);
    run(1,Down);
    run(20,0);
    // C-6 shop to D-6, climb to D-4, break wall and reach E-3.
    tap(3,11,Right);
    run(1,Right|Attack);
    run(8,Right);
    run(1,0);
    run(1,Up);
    run(104,Right);
    run(20,0);
    tap(4,11,Right);
    run(1,Right|Attack);
    run(10,Right);
    run(1,Up);
    run(20,0);
    tap(11,11,Right);
    run(1,Right|Attack);
    run(7,Right);
    run(20,0);
    tap(4,11,Right);
    run(1,Right|Attack);
    run(1,Right);
    run(1,Up);
    run(20,0);
    // Invoke at the seal and fight Bone Dragon with sword only.
    run(25,Right);
    run(1,0);
    run(1,Up);
    run(1,0);
    run(1,Jump);
    run(1,0);
    run(1,Jump);
    run(1,0);
    run(1,Jump);
    run(1,0);
    run(1,Attack);
    run(1,0);
    run(1,Attack);
    run(1,0);
    run(1,Attack);
    run(192,0); // M3 seal countdown before the first combat update.
    run(38,Right);
    tap(8,9,0);
    run(1,Attack);
    run(9,Right);
    run(1,Right|Attack);
    run(9,Right);
    run(1,Right|Attack);
    run(2,Right);
    run(7,0);
    tap(6,9,0);
    run(1,Attack);
    // Collect key, return via the same road, including a regenerated wall.
    run(31,Right);
    tap(7,11,Left);
    run(1,Left|Attack);
    run(9,Left);
    run(1,Down);
    run(20,0);
    run(41,Left);
    run(20,0);
    tap(12,11,Left);
    run(1,Left|Attack);
    run(4,Left);
    run(1,Down);
    run(20,0);
    run(50,Left);
    run(20,0);
    tap(13,11,Left);
    run(1,Left|Attack);
    run(1,Left);
    run(1,Up);
    run(20,0);
    run(41,Left);
    run(20,0);
    run(222,Left);
    run(20,0);
    // Normal exit at A-5; no Angel Ring shortcut.
    tap(15,11,Left);
    run(1,Left|Attack);
    run(1,Left);
    run(1,Up);
    run(20,0);
    return input;
}
} // namespace galious::fixtures
