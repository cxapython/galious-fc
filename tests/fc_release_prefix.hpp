#pragma once
#include "game.hpp"

// Authored remake inputs, not a ROM/TAS recording. Stops in W1; never a
// campaign gate. No saved state or extracted map bytes are part of the test.
namespace fc_release_prefix {
using namespace galious;
struct Hold {int ticks; uint8_t buttons;};
inline constexpr Hold opening_chest[]{
    {1,Start},{28,0},{101,Left},{1,Attack},{15,0},
};
inline constexpr Hold first_key[]{
    {104,Right},{4,Down},{16,Right},{4,Down},{247,Right},{1,Attack},
    {24,0},
};
inline constexpr Hold world_one_entry[]{
    // Repeated short hops through the lower castle passage.
    {4,Left},{4,Left|Jump},{4,Left},{136,Left|Jump},{8,Left},{12,Left|Jump},
    {12,Left},{128,Left|Jump},{16,Left},{8,Left|Jump},{8,Left},{112,Left|Jump},
    {3,Right},{5,0},{8,Jump},{8,Down},{8,Jump},{8,Up},{4,Right},
    {4,Left|Jump},{8,Up},{8,Right},{8,Up},{20,Right},{4,Left},
    {8,0},{16,Right},{4,Right|Jump},{12,Right},{4,Right|Jump},{12,Right},
    {4,Right|Jump},{44,Right},{4,Right|Jump},
    // The harness inserts the repeated hop cycle here, then plays entry_finish.
};
inline constexpr int hop_cycles=18;
inline constexpr Hold entry_finish[]{
    {12,Right},{12,Right|Jump},{12,Right},{120,Right|Jump},{16,Right},{8,Right|Jump},
    {8,Left|Jump},{12,Left},{4,Left|Jump},{16,Left},{36,Up},{48,Left},
    {1,0},{1,Down},{20,0},
};
inline constexpr Hold world_one_contact[]{
    {8,Left},{12,Left|Jump},{36,Up},{120,Right},{4,Right|Jump},{8,Jump},
    {4,Left},{80,Left|Jump},{8,Left},{32,Up},{24,Right},{36,Up},
    {56,Left},{36,Up},{248,Right},{4,Right|Jump},{4,Left},{16,Right},
    {16,Right|Jump},{4,Right},{8,Right|Jump},{16,Right},{64,Right|Jump},{4,Down},
    {64,Left},{4,Down},{8,Left},{84,Left|Jump},{50,Right},
};
} // namespace fc_release_prefix
