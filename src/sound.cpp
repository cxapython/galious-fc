#include "sound.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>

namespace galious {
Sound::Sound() {
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return;
    SDL_AudioSpec desired{};
    desired.freq=24000;desired.format=AUDIO_S16SYS;desired.channels=1;desired.samples=512;
    device_=SDL_OpenAudioDevice(nullptr,0,&desired,nullptr,0);
    if(device_)SDL_PauseAudioDevice(device_,0);
}
Sound::~Sound() {if(device_)SDL_CloseAudioDevice(device_);}
void Sound::set_original(std::optional<rom::SoundBank> original) {
    if(device_)SDL_ClearQueuedAudio(device_);
    melody_.start(-1);effects_.start(-1);
    original_=std::move(original);
}
int Sound::VoiceSet::sample(const rom::SoundBank& sound) {
    if(id<0)return 0;
    const auto& score=sound[id];
    int mixed=0;
    for(unsigned ch=0;ch<5;++ch) {
        const auto& lane=score.channels[ch];
        if(frame[ch]<lane.frames.size())mixed+=tones[ch].sample(lane.frames[frame[ch]],ch==4?0:ch);
    }
    if(++subframe==rom::samples_per_tick) {
        subframe=0;
        for(std::size_t ch=0;ch<5;++ch) {
            const auto& lane=score.channels[ch];
            if(frame[ch]<lane.frames.size()&&++frame[ch]==lane.frames.size())frame[ch]=lane.loop;
        }
    }
    return mixed;
}
void Sound::scene(const State& s) {
    if(!original_||!device_)return;
    using rom::Cue;
    const int world=region(s.room);
    Cue cue=Cue::Silent;
    if(s.mode==Mode::Title) cue=Cue::Title;
    else if(s.mode==Mode::Entering) cue=Cue::Opening;
    else if(s.mode==Mode::Dead) cue=Cue::GameOver;
    else if(s.mode==Mode::Ending) cue=Cue::Ending;
    else {
        if(s.boss_intro) cue=Cue::BossIntro;
        else if(s.boss_hp>0) cue=Cue::Boss;
        else if(s.boss_hp<0) cue=Cue::BossClear;
        else if(s.mode==Mode::Travel && region(s.destination)!=world) cue=Cue::Door;
        else if(world>=1 && world<=5) cue=s.has(keys[world])?Cue::WorldCleared:Cue::Dungeon;
        else if(world==6) cue=Cue::Rescue;
        else if(world==0) {
            const auto feature=room_spec(s.room).feature;
            cue=(feature==Feature::Save||feature==Feature::Revive||feature==Feature::Fairy)?Cue::Shrine:Cue::Castle;
        }
    }
    this->cue(cue);
}
void Sound::scene(const fc::Map& map,const fc::Run& s) {
    if(!original_||!device_)return;
    using rom::Cue;
    Cue scene=Cue::Castle;
    if(s.mode==Mode::Title)scene=Cue::Title;
    else if(s.mode==Mode::Entering)scene=Cue::Opening;
    else if(s.mode==Mode::Dead)scene=Cue::GameOver;
    else if(s.mode==Mode::Ending)scene=Cue::Ending;
    else if(s.mode==Mode::Travel&&s.here.world!=s.target.world)scene=Cue::Door;
    else if(s.service>=0)scene=Cue::Shrine;
    else if(fc::is_rescue(map,s))scene=Cue::Rescue;
    else if(s.boss_intro)scene=Cue::BossIntro;
    else if(s.reward||s.key_visible)scene=Cue::BossClear;
    else if(s.arena)scene=Cue::Boss;
    else if(s.here.world)scene=s.has(fc::great_key(s.here.world))?Cue::WorldCleared:Cue::Dungeon;
    cue(scene);
}
void Sound::cue(rom::Cue cue) {
    const int desired=static_cast<int>(cue);
    if(desired!=melody_.id) {
        SDL_ClearQueuedAudio(device_);
        melody_.start(desired);
        if(cue==rom::Cue::Ending) effects_.start(static_cast<int>(rom::Cue::RescueTouch));
    }
}
void Sound::pump() {
    if(!original_||!device_)return;
    std::array<Sint16,rom::samples_per_tick> wave{};
    for(int count=0;count<3&&SDL_GetQueuedAudioSize(device_)<wave.size()*sizeof(Sint16)*2;++count) {
        for(auto& sample:wave) {
            int mixed=melody_.sample(*original_)+effects_.sample(*original_);
            sample=static_cast<Sint16>(std::clamp(mixed,-32768,32767));
        }
        if(SDL_QueueAudio(device_,wave.data(),sizeof wave)!=0)break;
    }
}
bool Sound::play(Event e) {
    if(!device_||e==Event::None)return false;
    if(original_) {
        using rom::Cue;
        Cue cue=Cue::Silent;
        switch(e) {
            case Event::Jumped: cue=Cue::Jump;break;
            case Event::Sword: cue=Cue::Sword;break;
            case Event::ArrowShot: cue=Cue::Arrow;break;
            case Event::Hit: cue=Cue::Impact;break;
            case Event::Hurt: cue=Cue::Hurt;break;
            case Event::Pickup: cue=Cue::Pickup;break;
            case Event::Save: cue=Cue::ShrineConfirm;break;
            // The underlying scenes already start the door, death, summon and
            // ending tracks. Don't overlay unrelated chirps over their cues.
            default: break;
        }
        if(cue!=Cue::Silent) effects_.start(static_cast<int>(cue));
        return true;
    }
    struct Chirp {int first,last,ms;};
    constexpr Chirp tunes[]{{0,0,0},{320,570,55},{190,780,42},{730,420,48},{180,125,65},
        {225,78,115},{470,970,130},{174,244,62},{285,65,245},{87,157,225},{350,600,150},{550,1350,210}};
    const auto p=tunes[static_cast<unsigned>(e)];
    std::array<Sint16,6000> wave{};
    const int count=p.ms*24;
    int phase=0;
    for(int i=0;i<count;++i) {
        phase=(phase+p.first+(p.last-p.first)*i/count)%24000;
        const int envelope=std::min(i*6,count-i);
        const int tri=12000-2*std::abs(static_cast<int>(phase)-12000);
        wave[i]=static_cast<Sint16>((tri*envelope/count)/4);
    }
    if(SDL_GetQueuedAudioSize(device_)>4800) SDL_ClearQueuedAudio(device_);
    return SDL_QueueAudio(device_,wave.data(),static_cast<Uint32>(count*sizeof(Sint16)))==0;
}

bool Sound::verify_output() {
    if(!device_)return false;
    // Pause before measuring; otherwise the audio callback can drain the queue first.
    SDL_PauseAudioDevice(device_,1);
    SDL_ClearQueuedAudio(device_);
    if(!play(Event::Save))return false;
    pump();
    const Uint32 queued=SDL_GetQueuedAudioSize(device_);
    if(!queued)return SDL_SetError("Generated save tone did not reach audio queue"),false;
    SDL_PauseAudioDevice(device_,0);
    for(int i=0;i<200;++i) {
        if(!SDL_GetQueuedAudioSize(device_))return true;
        SDL_Delay(10);
    }
    return SDL_SetError("Audio output did not consume the save tone"),false;
}
} // namespace galious
