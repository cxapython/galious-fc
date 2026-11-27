#include "rom_import.hpp"
#include <fstream>
#include <stdexcept>

namespace galious::rom {
namespace {
constexpr char old_tag[]="GFMEDIA1\n", map_tag[]="GFMEDIA2\n", cover_tag[]="GFMEDIA3\n", tag[]="GFMEDIA4\n";
constexpr auto cache_header_size=sizeof(tag)-1+sizeof(fingerprint)-1+1+64;
std::filesystem::path cache_path(const std::filesystem::path& support) {return support/"original-media.cache";}
}
LocalMedia import_media(const std::filesystem::path& support,const std::filesystem::path& source) {
    if(support.empty())throw std::runtime_error("Application Support is unavailable");
    const auto path=cache_path(support);
    if(std::filesystem::exists(path)&&std::filesystem::equivalent(path,source))
        throw std::runtime_error("ROM input aliases the application cache");
    const auto image=read_image(source);
    LocalMedia media{extract_art_owned(image),extract_scores(image),std::make_unique<fc::Map>(fc::decode(image))};
    auto payload=pack_art(*media.art);
    const auto score=pack_scores(*media.sound);
    payload.insert(payload.end(),score.begin(),score.end());
    const auto map=fc::pack_map(*media.map);
    payload.insert(payload.end(),map.begin(),map.end());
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
        return {std::move(art),std::move(sound),nullptr};
    }
    const auto base=art_payload_size()+score_payload_size();
    if(!std::filesystem::is_regular_file(path))throw std::runtime_error("media cache is not a regular file");
    const auto size=std::filesystem::file_size(path);
    if(size<cache_header_size+base||size>cache_header_size+base+fc::max_map_payload)
        throw std::runtime_error("invalid media cache size");
    const bool old=size==cache_header_size+base;
    std::ifstream file(path,std::ios::binary);
    std::string prefix(sizeof(tag)-1,'\0');
    if(!file.read(prefix.data(),prefix.size()))throw std::runtime_error("media cache header unavailable");
    const bool lifts=prefix==tag, covers=lifts||prefix==cover_tag;
    const auto payload=read_cache(path,old?old_tag:lifts?tag:covers?cover_tag:map_tag,static_cast<std::size_t>(size)-cache_header_size);
    const auto split=payload.begin()+art_payload_size(), end_scores=payload.begin()+base;
    return {unpack_art(Bytes(payload.begin(),split)),unpack_scores(Bytes(split,end_scores)),
        old?nullptr:fc::unpack_map(Bytes(end_scores,payload.end()),covers,lifts)};
}
}
