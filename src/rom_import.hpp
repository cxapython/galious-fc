#pragma once
#include "rom_sound.hpp"
#include <memory>

namespace galious::rom {
struct LocalMedia {
    std::unique_ptr<Art> art;
    std::optional<SoundBank> sound;
};
// Both formats are derived from the same verified image. Publish atomically.
LocalMedia import_media(const std::filesystem::path& support,const std::filesystem::path& source);
LocalMedia load_media(const std::filesystem::path& support);
}
