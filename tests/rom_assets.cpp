#include "rom_import.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <unistd.h>
using namespace galious::rom;
namespace {
void check(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(const F& fn) {try {fn();}catch(const std::exception&) {return;} throw std::runtime_error("expected rejection");}
}
int main() {
    try {
        std::array<Byte,16> planar{}; planar[0]=0x90; planar[8]=0x50;
        const auto tile=tile_pixels(planar.data());
        check(tile[0]==1&&tile[1]==2&&tile[2]==0&&tile[3]==3&&tile[8]==0,"incorrect bitplanes");
        Image stub{Bytes(image_size)};
        rejects([&]{stub.at(7,0xbfff,1);});
        rejects([&]{stub.at(3,0xbfff,2);});
        rejects([&]{graphics_set(stub,0);});
        // Synthetic two-note effect fixture; no bytes from the pinned game.
        auto put=[&](int address,std::initializer_list<Byte> values) {
            std::copy(values.begin(),values.end(),stub.bytes.begin()+16+4*0x4000+address-0x8000);
        };
        put(0x8800,{0,0x00,0x90});
        put(0x9000,{0x22,0x70,0x40,0x93,0xf8,0x30,0x54,0xff});
        const auto melody=score(stub,0x04).channels[0];
        check(melody.frames.size()==4&&melody.loop==4&&melody.frames[0].period==0x93&&
              melody.frames[2].period==0x54&&melody.frames[2].gain==3,"incorrect note timeline");
        Oscillator oscillator;
        check(oscillator.sample({0,0,0},0)==0&&oscillator.sample(melody.frames[0],0)!=0,"silent oscillator");
        put(0x9000,{0x20,0x70,0x40,0xff});
        rejects([&]{score(stub,0x04);});
        // Vibrato command operands are skipped; pitch and duration stay intact.
        put(0x8607,{0x01,0x23});
        put(0x9000,{0xd2,0x0f,0,0,0xe5,0xeb,0x01,0x02,0,0xeb,0xff,0,0xee});
        const auto vibrato=score(stub,0x04).channels[0];
        check(vibrato.frames.size()==4&&vibrato.loop==4&&vibrato.frames.back().period==0x123,
              "vibrato operands or stop shifted score timing");
        check(sha256({})=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","incorrect SHA-256");
        auto path=(std::filesystem::temp_directory_path()/"galious-assets.XXXXXX").string();
        check(mkdtemp(path.data())!=nullptr,"cannot create private test directory");
        struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code ec;std::filesystem::remove_all(path,ec);}} dir{path};
        const auto file=dir.path/"test.cache";
        write_cache(file,"test1\n",{2,3,1});
        check(read_cache(file,"test1\n",3)==Bytes({2,3,1}),"cache round trip");
        rejects([&]{read_cache(file,"test2\n",3);});
        rejects([&]{read_cache(file,"test1\n",4);});
        const auto bad=dir.path/"bad.nes";
        write_private(bad,stub.bytes);
        rejects([&]{read_image(bad);});
        check(!load_media(dir.path).art,"empty support must fall back");
        const auto combined=dir.path/"original-media.cache";
        auto art=std::make_unique<Art>();
        auto media=pack_art(*art);
        const auto tracks=pack_scores(SoundBank{});
        media.insert(media.end(),tracks.begin(),tracks.end());
        write_cache(combined,"GFMEDIA1\n",media);
        check(load_media(dir.path).art&&load_media(dir.path).sound,"combined cache did not reload");
        rejects([&]{import_media(dir.path,bad);});
        check(read_cache(combined,"GFMEDIA1\n",media.size())==media,"bad ROM overwrote the cache");
        rejects([&]{import_media(dir.path,combined);});
        write_cache(combined,"stale\n",media);
        rejects([&]{load_media(dir.path);});
        std::string diagnostic;
        check(!local_art(dir.path,bad,diagnostic)&&!diagnostic.empty(),"bad ROM must fall back");
        check(!std::filesystem::exists(dir.path/"original-art-v3.cache"),"bad ROM produced cache");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
