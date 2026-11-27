#pragma once

#include "rom_assets.hpp"
#include <array>
#include <optional>

namespace galious::fc {
constexpr int page_width=256, page_height=192, hud_height=48;
constexpr int cell_width=32, columns=8, rows=6;
constexpr rom::Byte empty_page=0xff;

struct Anchor {
    int x{}, row{}, y{};
    bool operator==(const Anchor& rhs) const {return x==rhs.x&&row==rhs.row&&y==rhs.y;}
};  // World x; y includes the HUD offset.
struct Tile { rom::Byte pattern{}, palette{}; };
struct Quadrant { std::array<Tile,4> tiles{}; rom::Byte collision=0x28; };
struct Cover {
    rom::Byte index{};
    // Wire order: exposed base, then overlay phases $01, $02, $03.
    std::array<Quadrant,4> phases{};
};
struct TerrainEdit {
    int col{}, index{};
    rom::Byte page{}, phase{};
    bool operator==(const TerrainEdit& rhs) const {
        return col==rhs.col&&index==rhs.index&&page==rhs.page&&phase==rhs.phase;
    }
};
using TerrainEdits=std::vector<TerrainEdit>; // transient edits for one active row
struct Page {
    std::array<Tile, (page_width/8)*(page_height/8)> tiles{};
    std::array<rom::Byte, (page_width/16)*(page_height/16)> collision{};
    std::array<rom::Byte, columns*rows> metatiles{};
    std::vector<Cover> covers; // sorted by 16 px quadrant, absent in old GFMEDIA2
};
struct Object {
    Anchor at;
    int address{}, id{}, flags{}, arg{}, hp{}, contact_operand{};
};
struct Service {
    rom::Byte page{};
    int address{};
    std::array<rom::Byte,5> parameters{};
    std::array<int,2> prices{};
};
struct Lift {
    // B6:$905C stores a sprite center (raw screen y), not a hero foot point.
    Anchor at;
    bool vertical{}, reverse{};
    std::array<int,2> ends{}; // positive/negative limit, in x or linear row pixels
};
constexpr int lift_row_origin=56, lift_row_span=184, lift_foot_offset=5;
constexpr int lift_ordinate(int row,int y) {return row*lift_row_span+y-lift_row_origin;}
struct Region {
    int width{}, height{}; // matrix size; boss row uses index == height
    Anchor start, arena_lobby, return_to_castle;
    rom::Byte variant_item{}, entry_sector{};
    std::array<rom::Byte,12> chant{};
    rom::Byte chant_size{};
    std::array<rom::Bytes,4> matrices;
    std::array<std::unique_ptr<Page>,256> pages;
    std::vector<Object> objects;
    std::vector<std::array<rom::Byte,2>> lift_slots; // indexed by coarse camera X; IDs are 1-based

    std::vector<Service> services;
    std::vector<std::array<rom::Byte,4>> row_palettes;
    std::vector<bool> animated_rows;
    std::array<rom::Byte,2> animated_palettes{};
    std::array<std::array<rom::Byte,64>,256> patterns{};
    rom::Byte page_id(unsigned variant, int row, int col) const;
    const Page* page_at(unsigned variant, int row, int col) const;
    const Cover* cover_at(unsigned variant,Anchor pos) const;
    rom::Byte collision_at(unsigned variant,Anchor pos,const TerrainEdits& edits={}) const;
    const Service* door_at(unsigned variant,Anchor pos,const TerrainEdits& edits={}) const;
    int centered_camera(int x) const;
};
using AreaPixels=std::array<rom::Byte,page_width*page_height>;
struct Map {
    std::array<Region,6> regions;
    std::vector<Lift> lift_records;
    std::array<std::array<rom::Byte,4>,256> palettes{};
    std::array<rom::Byte,12> castle_torches{};
    std::array<rom::Byte,4> arena_palette{};
    // Resolves both sides of the viewport against the same horizontal strip.
    AreaPixels background(int world,unsigned variant,int row,int camera,unsigned tick,const TerrainEdits& edits={}) const;
};
// Static extraction only; caller supplies the Image returned by rom::read_image.
Map decode(const rom::Image& image);
rom::Bytes pack_map(const Map& map);
std::unique_ptr<Map> unpack_map(const rom::Bytes& bytes,bool covers=true,bool lifts=true);
constexpr std::size_t max_map_payload = 2*1024*1024;
} // namespace galious::fc
