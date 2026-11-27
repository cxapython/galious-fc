#pragma once
#include "rom_sound.hpp"
#include "fc_map.hpp"
#include <memory>

namespace galious::rom {
struct LocalMedia {
    std::unique_ptr<Art> art;
    std::optional<SoundBank> sound;
    std::unique_ptr<fc::Map> map;
};
// All sections are derived from the same verified image. Publish atomically.
LocalMedia import_media(const std::filesystem::path& support,const std::filesystem::path& source);
LocalMedia load_media(const std::filesystem::path& support);
}
