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
struct Page {
    std::array<Tile, (page_width/8)*(page_height/8)> tiles{};
    std::array<rom::Byte, (page_width/16)*(page_height/16)> collision{};
    std::array<rom::Byte, columns*rows> metatiles{};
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
struct Region {
    int width{}, height{}; // matrix size; boss row uses index == height
    Anchor start, arena_lobby, return_to_castle;
    rom::Byte variant_item{}, entry_sector{};
    std::array<rom::Byte,12> chant{};
    rom::Byte chant_size{};
    std::array<rom::Bytes,4> matrices;
    std::array<std::unique_ptr<Page>,256> pages;
    std::vector<Object> objects;
    std::vector<Service> services;
    std::vector<std::array<rom::Byte,4>> row_palettes;
    std::vector<bool> animated_rows;
    std::array<rom::Byte,2> animated_palettes{};
    std::array<std::array<rom::Byte,64>,256> patterns{};
    rom::Byte page_id(unsigned variant, int row, int col) const;
    const Page* page_at(unsigned variant, int row, int col) const;
    rom::Byte collision_at(unsigned variant, Anchor pos) const;
    const Service* door_at(unsigned variant, Anchor pos) const;
    int centered_camera(int x) const;
};
using AreaPixels=std::array<rom::Byte,page_width*page_height>;
struct Map {
    std::array<Region,6> regions;
    std::array<std::array<rom::Byte,4>,256> palettes{};
    std::array<rom::Byte,12> castle_torches{};
    std::array<rom::Byte,4> arena_palette{};
    // Resolves both sides of the viewport against the same horizontal strip.
    AreaPixels background(int world,unsigned variant,int row,int camera,unsigned tick) const;
};
// Static extraction only; caller supplies the Image returned by rom::read_image.
Map decode(const rom::Image& image);
rom::Bytes pack_map(const Map& map);
std::unique_ptr<Map> unpack_map(const rom::Bytes& bytes);
constexpr std::size_t max_map_payload = 2*1024*1024;
} // namespace galious::fc
