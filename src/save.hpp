#pragma once
#include "game.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace galious {
struct Checkpoint {
    uint32_t items=0;
    int coins=0, arrows=0;
    Hero hero=Hero::Popolon;
    Room room=Room::E5;
    auto fields() const {return std::tie(items,coins,arrows,hero,room);}
};
Checkpoint checkpoint(const State& s);
void resume(State& s,const Checkpoint& data);
std::string password(const Checkpoint& data);
std::optional<Checkpoint> decode_password(std::string_view code);
bool write_checkpoint(const std::filesystem::path& path,const Checkpoint& data);
std::optional<Checkpoint> read_checkpoint(const std::filesystem::path& path);
} // namespace galious
