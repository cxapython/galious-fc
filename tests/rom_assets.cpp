#include "rom_assets.hpp"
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
        std::string diagnostic;
        check(!local_art(dir.path,bad,diagnostic)&&!diagnostic.empty(),"bad ROM must fall back");
        check(!std::filesystem::exists(dir.path/"original-art-v1.cache"),"bad ROM produced cache");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
