#include "fc_map.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace galious;
namespace {
void check(bool result,const char* msg) {if(!result) {std::cerr<<msg<<'\n';std::exit(1);}}
}
int main() {
    auto map=std::make_unique<fc::Map>();
    auto& region=map->regions[1];
    region.width=3;
    region.height=1;
    region.matrices[0]={5,6,255,255,7};
    region.matrices[1]={5,7,255,255,7};
    check(region.page_id(0,0,2)==255&&region.page_id(0,1,2)==255,"truncated extra-row tail must read as void");
    check(region.page_id(0,1,1)==7&&region.page_id(1,0,1)==7,"native ID / variant index mismatch");
    for(int id:{5,6,7}) {
        auto p=std::make_unique<fc::Page>();
        p->tiles.fill({static_cast<rom::Byte>(id-4),0});
        p->collision.fill(0x28);
        region.patterns[id-4].fill(static_cast<rom::Byte>(id-4));
        region.pages[id]=std::move(p);
    }
    region.row_palettes.push_back({0,0,0,0});
    region.animated_rows.push_back(false);
    map->palettes[0]={15,0x21,0x25,0x28};
    const auto panorama=map->background(1,0,0,248,0);
    for(int y=0;y<fc::page_height;++y) {
        const auto begin=panorama.begin()+y*fc::page_width, middle=begin+8;
        check(std::all_of(begin,middle,[](auto x){return x==0x21;})&&
              std::all_of(middle,begin+256,[](auto x){return x==0x25;}),"scroll seam changed adjacency or pixels");
    }
    const auto variant=map->background(1,1,0,511,0);
    check(variant[0]==0x28&&variant[1]==0x0f,"variant and void must render independently of adjacent page");
    check(region.centered_camera(-2)==0&&region.centered_camera(200)==72&&region.centered_camera(1000)==512,"camera clamp");
    region.pages[6]->collision[2*16+2]=0x20;
    region.pages[6]->collision[2*16+3]=0x20;
    region.services.push_back({6,0x9000,{0x14,0,0,0,0}});
    check(!region.door_at(0,{256+43,0,112})&&region.door_at(0,{256+44,0,112})&&
          region.door_at(0,{256+51,0,97})&&!region.door_at(0,{256+52,0,97})&&
          !region.door_at(1,{256+48,0,112})&&!region.door_at(0,{256+44,0,113}),"door samples are not an entire sector");
    fc::Cover cover{2*16+2};
    cover.phases[0].collision=0x20;
    cover.phases[1].collision=0xf8;
    region.pages[6]->collision[cover.index]=0xf8;
    region.pages[6]->covers.push_back(cover);
    check(!region.door_at(0,{256+48,0,112})&&
          region.door_at(0,{256+48,0,112},{{1,cover.index,6,0}}),"door probe sees edited collision");
    check(region.collision_at(0,{44,0,47})==0xe8&&region.collision_at(0,{512,0,97})==0xe8,"invalid sample must be blocked");
}
