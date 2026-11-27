#include "rom_sound.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <unordered_map>

namespace galious::rom {
namespace {
constexpr int bank=4, max_frames=4096, channels=5;
constexpr char tag[]="GFSCORE3\n";
constexpr std::size_t payload_size=sound_ids.size()*channels*(4+4*max_frames);
void require(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
int le(const Byte* p) {return p[0]+256*p[1];}
int be(const Byte* p) {return p[0]*256+p[1];}

Lane lane(const Image& image,int address,int channel) {
    const auto next=[&](int& p){return *image.at(bank,p++,1);};
    const auto jump=[&](int& p){const int dst=le(image.at(bank,p,2));p+=2;return dst;};
    int p=address, base=0, repeat=0, ret=0, octave=0;
    int control=0, attack=0, hold=0, decay=0, slide=0;
    bool detune=false;
    auto op=*image.at(bank,p,1);
    const bool effect=(op>>4)==2;
    Note n;
    Lane out;
    std::unordered_map<int,std::size_t> seen;
    for(int commands=0;commands<4096;++commands) {
        seen.emplace(p,out.frames.size());
        op=next(p);
        if(op==0xff) {
            if(ret) {p=ret;ret=0;continue;}
            out.loop=out.frames.size();
            return out;
        }
        if(op==0xfd) {
            require(!ret,"nested FC score call");
            const int dst=jump(p);ret=p;p=dst;continue;
        }
        if(op==0xfe) {
            const int count=next(p),dst=jump(p);
            if(count==255) {
                const auto first=seen.find(dst);
                require(first!=seen.end()&&first->second<out.frames.size(),"invalid FC music loop");
                out.loop=first->second;
                return out;
            }
            require(count>0,"invalid FC repeat count");
            if(++repeat<count) p=dst; else repeat=0;
            continue;
        }
        int frames=0;
        if(effect) {
            if((op>>4)==2) {
                base=op&15;control=next(p)&0xf0;continue;
            }
            if(op==0x11) {detune=true;continue;}
            if(op==0x10) { (void)next(p);continue; } // sweep macro: ordinary notes retained
            int value=op;
            if(op==0xf8)value=next(p);
            const int lo=next(p);
            frames=base;
            n.gain=value>>4;
            n.shape=channel==3?(lo>>7):((control>>6)&3);
            n.period=channel==3?lo&15:(((value&7)*256+lo+(detune?1:0))&2047);
        } else {
            if((op>>4)==13) {
                base=op&15;control=next(p);
                if(channel!=2) {const int env=next(p);attack=env>>4;hold=env&15;decay=next(p);}
                continue;
            }
            if((op>>4)==14) {
                if(op<=0xe5)octave=op&15;
                else if(op==0xe8)detune=true;
                else if(op==0xe9||op==0xea||op==0xec)continue; // dispatch a separate sound
                else if(op==0xeb) { // vibrato settings (B4:$843e); retain the base pitch
                    if(next(p)!=0xff) (void)next(p);
                } else if(op==0xee) { // global stop (B4:$848d)
                    out.loop=out.frames.size();return out;
                }
                else throw std::runtime_error("unverified FC octave/control command");
                continue;
            }
            if((op>>4)==15) { (void)next(p);continue; } // sweep setting
            require(octave<=5,"invalid FC octave");
            frames=base*((op&15)+1);
            if((op>>4)==12) {n=Note{};}
            else {
                n.period=static_cast<std::uint16_t>((be(image.at(bank,0x8607+2*(op>>4),2))>>(5-octave))+(detune?1:0));
                n.shape=(control>>6)&3;
                n.gain=channel==2?static_cast<Byte>(control&0x7f):static_cast<Byte>(std::max(0,(control&15)-attack));
            }
            slide=(frames*(op&7))/10;
        }
        require(frames>0&&out.frames.size()+frames<=max_frames,"FC score exceeds duration bound");
        int a=attack,h=hold;
        for(int elapsed=0;elapsed<frames;++elapsed) {
            out.frames.push_back(n);
            if(effect||channel==2||!n.period)continue;
            const int left=frames-elapsed-1;
            if(left>=slide&&a) {--a;if(n.gain<15)++n.gain;continue;}
            bool fade=left<slide;
            if(left>=slide&&h) {--h;fade=true;}
            if(fade&&(!(decay&128)||!(left&3))&&n.gain)--n.gain;
        }
    }
    throw std::runtime_error("FC score exceeds instruction bound");
}
void append_word(Bytes& b,int value) {b.push_back(value&255);b.push_back((value>>8)&255);}
Bytes encode(const SoundBank& bank_data) {
    Bytes b;
    b.reserve(payload_size);
    for(const auto& s:bank_data)for(const auto& l:s.channels) {
        append_word(b,static_cast<int>(l.frames.size()));append_word(b,static_cast<int>(l.loop));
        for(const auto& n:l.frames) {append_word(b,n.period);b.push_back(n.gain);b.push_back(n.shape);}
        b.resize(b.size()+4*(max_frames-l.frames.size()));
    }
    return b;
}
SoundBank decode(const Bytes& b) {
    SoundBank all;
    const Byte* p=b.data();
    for(auto& s:all)for(int ch=0;ch<channels;++ch) {
        auto& l=s.channels[ch];
        const auto count=le(p),loop=le(p+2);p+=4;
        require(count<=max_frames&&loop<=count,"invalid local score size");
        l.loop=loop;
        for(int i=0;i<count;++i) {
            const Note n{static_cast<std::uint16_t>(le(p+4*i)),p[4*i+2],p[4*i+3]};
            require(n.period<=2047&&n.gain<=(ch==2?127:15)&&n.shape<=3,"invalid local note");
            l.frames.push_back(n);
        }
        p+=4*max_frames;
    }
    return all;
}
SoundBank all_scores(const Image& image) {
    SoundBank all;
    for(std::size_t i=0;i<all.size();++i) {
        try {all[i]=score(image,sound_ids[i]);}
        catch(const std::exception& e){throw std::runtime_error("sound ID "+std::to_string(sound_ids[i])+": "+e.what());}
    }
    return all;
}
}

SoundBank extract_scores(const Image& image) {return all_scores(image);}
std::size_t score_payload_size() {return payload_size;}
Bytes pack_scores(const SoundBank& scores) {return encode(scores);}
SoundBank unpack_scores(const Bytes& bytes) {
    require(bytes.size()==payload_size,"invalid score cache size");
    return decode(bytes);
}

Score score(const Image& image,Byte id) {
    require(std::find(sound_ids.begin(),sound_ids.end(),id)!=sound_ids.end(),"sound ID not yet audited");
    const int address=0x87f4+id*3;
    const int count=(*image.at(bank,address,1)>>6)+1;
    Score out;
    for(int i=0;i<count;++i) {
        const auto d=image.at(bank,address+i*3,3);
        const int channel=(d[0]&0x3f)/4;
        require(channel<channels&&out.channels[channel].frames.empty(),"invalid FC track routing");
        out.channels[channel]=lane(image,le(d+1),channel);
    }
    return out;
}
std::optional<SoundBank> local_sound(const std::filesystem::path& support,const std::filesystem::path& source,std::string& diagnostic) {
    if(support.empty())return {};
    const auto path=support/"original-score-v3.cache";
    if(!source.empty()) {
        try {
            require(!std::filesystem::exists(path)||!std::filesystem::equivalent(path,source),"score cache aliases ROM");
            auto all=all_scores(read_image(source));
            write_cache(path,tag,encode(all));
            diagnostic="Original score imported";
            return all;
        }catch(const std::exception& e){diagnostic=e.what();}
    }
    try {
        if(std::filesystem::exists(path))return decode(read_cache(path,tag,payload_size));
    }catch(const std::exception& e){if(diagnostic.empty())diagnostic=e.what();}
    return {};
}
int Oscillator::sample(const Note& n,unsigned ch) {
    if(!n.gain)return 0;
    constexpr unsigned cycle=1u<<22;
    constexpr unsigned rate[16]{4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068};
    // Score pitch uses the FC NTSC clock; the oscillator/resampler is modern.
    const unsigned divider=ch==3?rate[n.period&15]:(ch==2?32:16)*(n.period+1);
    const unsigned inc=static_cast<unsigned>(1789773ull*cycle/(sample_rate*divider));
    phase+=inc;
    if(ch==3) {
        while(phase>=cycle) {
            phase-=cycle;
            const unsigned bit=(lfsr^(lfsr>>(n.shape?6:1)))&1;
            lfsr=(lfsr>>1)|(bit<<14);
        }
        return ((lfsr&1)?-1:1)*n.gain*46;
    }
    phase%=cycle;
    if(ch==2) {
        const int t=phase/(cycle/32);
        return ((t<16?t:31-t)*2-15)*50;
    }
    constexpr unsigned duty[]{1,2,4,6};
    return (phase<(cycle/8)*duty[n.shape&3]?1:-1)*n.gain*72;
}

void export_sound(const std::filesystem::path& source,const std::filesystem::path& dir) {
    require(dir.filename()=="local-assets"&&!std::filesystem::is_symlink(dir),"use a private local-assets directory");
    const auto all=all_scores(read_image(source));
    const auto path=dir/"original-score-v3.cache";
    require(!std::filesystem::exists(path)||!std::filesystem::equivalent(path,source),"score cache aliases ROM");
    write_cache(path,tag,encode(all));
    auto string=[&](Bytes& b,const char* str){b.insert(b.end(),str,str+4);};
    auto dword=[&](Bytes& b,unsigned n){append_word(b,n&65535);append_word(b,n>>16);};
    for(std::size_t id=0;id<all.size();++id) {
        auto out=dir/("score-"+std::to_string(sound_ids[id])+".wav");
        require(!std::filesystem::exists(out)||!std::filesystem::equivalent(out,source),"output aliases ROM");
        std::size_t frames=0;
        for(const auto& track:all[id].channels)frames=std::max(frames,track.frames.size());
        const auto length=static_cast<unsigned>(frames*samples_per_tick*2);
        Bytes wav;
        string(wav,"RIFF");dword(wav,36+length);string(wav,"WAVE");string(wav,"fmt ");dword(wav,16);
        append_word(wav,1);append_word(wav,1);dword(wav,sample_rate);dword(wav,sample_rate*2);
        append_word(wav,2);append_word(wav,16);string(wav,"data");dword(wav,length);
        std::array<Oscillator,channels> phases{};
        for(std::size_t f=0;f<frames;++f)for(int i=0;i<samples_per_tick;++i) {
            int sample=0;
            for(unsigned ch=0;ch<channels;++ch) {
                const auto& tr=all[id].channels[ch];
                if(f<tr.frames.size())sample+=phases[ch].sample(tr.frames[f],ch==4?0:ch);
            }
            append_word(wav,static_cast<std::uint16_t>(sample));
        }
        write_private(out,wav);
    }
}
}
