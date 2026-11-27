#pragma once
#include "rom_assets.hpp"

namespace galious::rom {
// Offline score frames. Period is a tone divider (or a noise-rate index);
// the frontend synthesizes sound from these musical parameters, not CPU/APU code.
struct Note {
    std::uint16_t period=0;
    Byte gain=0, shape=0; // pulse duty 0..3 (or noise mode 0..1)
};
struct Lane {
    std::vector<Note> frames;
    std::size_t loop=0; // frames.size() denotes a one-shot
};
struct Score { std::array<Lane,5> channels; };
enum class Cue : int { Silent=-1, Title, Opening, Castle, Jump, Sword, Hurt, Chest, Pickup,
                       Dungeon, BossIntro, Boss, BossClear, WorldCleared, Shrine, Door, GameOver, Rescue, Ending, Arrow, Impact, ShrineConfirm, RescueTouch, Count };
inline constexpr std::array<Byte,static_cast<std::size_t>(Cue::Count)> sound_ids{
    0x04,0x59,0x61,0x0e,0x1f,0x38,0x41,0x42,0x64,0x4f,0x6d,0x51,0x6a,0x67,0x47,0x78,0x75,0x7b,0x23,0x2c,0x44,0x0d
};
inline constexpr int sample_rate=24000, samples_per_tick=sample_rate/60;
struct Oscillator {
    unsigned phase=0, lfsr=1;
    int sample(const Note& note, unsigned channel);
};
using SoundBank=std::array<Score,sound_ids.size()>;
Score score(const Image& image, Byte id);
SoundBank extract_scores(const Image& image);
std::size_t score_payload_size();
Bytes pack_scores(const SoundBank& scores);
SoundBank unpack_scores(const Bytes& bytes);
std::optional<SoundBank> local_sound(const std::filesystem::path& support,
                                    const std::filesystem::path& source, std::string& diagnostic);
void export_sound(const std::filesystem::path& source, const std::filesystem::path& dir);
}
