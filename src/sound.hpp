#pragma once
#include <SDL.h>
#include "game.hpp"

namespace galious {
// Original procedural one-shot tones. SDL's queue owns copies of generated samples.
class Sound {
public:
    Sound();
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    bool play(Event event);
    bool verify_output();
private:
    SDL_AudioDeviceID device_=0;
};
} // namespace galious
