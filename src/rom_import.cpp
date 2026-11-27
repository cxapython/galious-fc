#include "rom_import.hpp"
#include <stdexcept>

namespace galious::rom {
namespace {
constexpr char tag[]="GFMEDIA1\n";
std::filesystem::path cache_path(const std::filesystem::path& support) {return support/"original-media.cache";}
}
LocalMedia import_media(const std::filesystem::path& support,const std::filesystem::path& source) {
    if(support.empty())throw std::runtime_error("Application Support is unavailable");
    const auto path=cache_path(support);
    if(std::filesystem::exists(path)&&std::filesystem::equivalent(path,source))
        throw std::runtime_error("ROM input aliases the application cache");
    const auto image=read_image(source);
    LocalMedia media{extract_art_owned(image),extract_scores(image)};
    auto payload=pack_art(*media.art);
    const auto score=pack_scores(*media.sound);
    payload.insert(payload.end(),score.begin(),score.end());
    write_cache(path,tag,payload);
    return media;
}
LocalMedia load_media(const std::filesystem::path& support) {
    if(support.empty())return {};
    const auto path=cache_path(support);
    if(!std::filesystem::exists(path)) {
        std::string diagnostic;
        // RE1 caches still work when their versions match; reimport upgrades them.
        auto art=local_art(support,{},diagnostic);
        auto sound=local_sound(support,{},diagnostic);
        return {art?std::make_unique<Art>(std::move(*art)):nullptr,std::move(sound)};
    }
    const auto payload=read_cache(path,tag,art_payload_size()+score_payload_size());
    const auto split=payload.begin()+art_payload_size();
    return {unpack_art(Bytes(payload.begin(),split)),unpack_scores(Bytes(split,payload.end()))};
}
}
