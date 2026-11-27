#include "fc_map.hpp"
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace galious;
namespace {
int number(const char* s) {
    const std::string_view a(s);
    int value=0;
    const auto out=std::from_chars(a.begin(),a.end(),value);
    if(out.ec!=std::errc{}||out.ptr!=a.end())throw std::runtime_error("expected a decimal integer");
    return value;
}
void audit(const fc::Map& map) {
    for(const auto& region:map.regions) {
        rom::Bytes layout, matrix;
        for(const auto& variant:region.matrices)matrix.insert(matrix.end(),variant.begin(),variant.end());
        for(int id=0;id<255;++id)if(const auto& p=region.pages[id]) {
            layout.push_back(id);
            layout.insert(layout.end(),p->metatiles.begin(),p->metatiles.end());
            layout.insert(layout.end(),p->collision.begin(),p->collision.end());
        }
        std::cout<<rom::sha256(matrix)<<' '<<rom::sha256(layout)<<'\n';
    }
}

}
int main(int argc,char** argv) {
    const bool indices=argc>=2&&std::string_view(argv[1])=="--indices";
    const bool hashes=argc>=2&&std::string_view(argv[1])=="--audit";
    if(indices||hashes) {--argc; ++argv;}
    if(argc!=2 && (argc!=7||hashes)) {
        std::cerr<<"usage: galious_render_fc_map [--indices] ROM [WORLD VARIANT ROW CAMERA_X TICK] > private.ppm\n"
                   "       galious_render_fc_map --audit ROM\n";
        return 2;
    }
    try {
        const auto map=fc::decode(rom::read_image(argv[1]));
        if(hashes) {audit(map); return std::cout?0:1;}
        int w=0, variant=0, row=map.regions[0].start.row;
        int camera=map.regions[0].centered_camera(map.regions[0].start.x), tick=106;
        if(argc==7) {
            w=number(argv[2]); variant=number(argv[3]); row=number(argv[4]);
            camera=number(argv[5]); tick=number(argv[6]);
        }
        if(w<0||w>=int(map.regions.size())||variant<0||variant>=4||row<0||
           row>=int(map.regions[w].row_palettes.size())||camera<0||camera>=map.regions[w].width*256||tick<0)
            throw std::runtime_error("world / variant / row / camera / tick outside the valid range");
        const auto area=map.background(w,variant,row,camera,tick);
        if(indices) {
            std::cout.write(reinterpret_cast<const char*>(area.data()),area.size());
        } else {
            std::cout<<"P6\n256 192\n255\n";
            for(auto px:area) {
                const auto color=rom::rgb(px);
                const char rgb[]={char(color>>16),char(color>>8),char(color)};
                std::cout.write(rgb,3);
            }
        }
        if(!std::cout)throw std::runtime_error("image write failed");
    } catch(const std::exception& e) {
        std::cerr<<"galious_render_fc_map: "<<e.what()<<'\n';
        return 1;
    }
}
