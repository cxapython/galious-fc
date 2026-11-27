#pragma once
#include "game.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace galious {
constexpr size_t password_size=32;
struct Checkpoint {
    Inventory items=0;
    int coins=0, arrows=0;
    Hero hero=Hero::Popolon;
    Room room=Room::E5;
    uint8_t visited=0;
    Weapon weapon=Weapon::Arrow;
    int experience=0;
    bool puppet_bridge=false,ending=false;
    std::array<int,2> hp{{max_hp,max_hp}};
    auto fields() const {return std::tie(items,coins,arrows,hero,room,visited,weapon,experience,puppet_bridge,ending,hp);}
};
Checkpoint checkpoint(const State& s);
void resume(State& s,const Checkpoint& data);
std::string password(const Checkpoint& data);
std::optional<Checkpoint> decode_password(std::string_view code);
bool write_checkpoint(const std::filesystem::path& path,const Checkpoint& data);
std::optional<Checkpoint> read_checkpoint(const std::filesystem::path& path);
} // namespace galious
