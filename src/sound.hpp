#pragma once
#include <SDL.h>
#include "game.hpp"
#include "rom_sound.hpp"

namespace galious {
class Sound {
public:
    Sound();
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    void import(const std::filesystem::path& support,const std::filesystem::path& source);
    void scene(const State& state);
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
    SDL_AudioDeviceID device_=0;
    std::optional<rom::SoundBank> original_;
    VoiceSet melody_,effects_;
    std::vector<Sint16> chirp_;
    std::size_t chirp_pos_=0;
};
} // namespace galious
