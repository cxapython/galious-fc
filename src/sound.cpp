#include "sound.hpp"
#include <algorithm>
#include <array>

namespace galious {
Sound::Sound() {
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return;
    SDL_AudioSpec desired{};
    desired.freq=24000;desired.format=AUDIO_S16SYS;desired.channels=1;desired.samples=512;
    device_=SDL_OpenAudioDevice(nullptr,0,&desired,nullptr,0);
    if(device_)SDL_PauseAudioDevice(device_,0);
}
Sound::~Sound() {if(device_)SDL_CloseAudioDevice(device_);}
void Sound::play(Event e) {
    if(!device_||e==Event::None)return;
    struct Chirp {int first,last,ms;};
    constexpr Chirp tunes[]{{0,0,0},{320,570,55},{190,780,42},{730,420,48},{180,125,65},
        {225,78,115},{470,970,130},{174,244,62},{285,65,245},{87,157,225},{350,600,150},{550,1350,210}};
    const auto p=tunes[static_cast<unsigned>(e)];
    std::array<Sint16,6000> wave{};
    const int count=p.ms*24;
    unsigned phase=0;
    for(int i=0;i<count;++i) {
        phase=(phase+p.first+(p.last-p.first)*i/count)%24000;
        const int envelope=std::min(i*6,count-i);
        const int tri=12000-2*std::abs(static_cast<int>(phase)-12000);
        wave[i]=static_cast<Sint16>((tri*envelope/count)/4);
    }
    if(SDL_GetQueuedAudioSize(device_)>4800) SDL_ClearQueuedAudio(device_);
    SDL_QueueAudio(device_,wave.data(),static_cast<Uint32>(count*sizeof(Sint16)));
}
} // namespace galious
