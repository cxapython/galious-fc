#pragma once
#include <SDL.h>
#include "game.hpp"
#include "fc_game.hpp"
#include "rom_sound.hpp"

namespace galious {
class Sound {
public:
    Sound();
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    void set_original(std::optional<rom::SoundBank> original);
    void scene(const State& state);
    void scene(const fc::Map& map,const fc::Run& run);
    void pump();
    bool play(Event event);
    bool verify_output();
private:
    struct VoiceSet {
        int id=-1;
        unsigned subframe=0;
        std::array<std::size_t,5> frame{};
        std::array<rom::Oscillator,5> tones{};
        void start(int i) { *this=VoiceSet{}; id=i; }
        int sample(const rom::SoundBank& sound);
    };
    void cue(rom::Cue desired);
    SDL_AudioDeviceID device_=0;
    std::optional<rom::SoundBank> original_;
    VoiceSet melody_,effects_;
};
} // namespace galious
