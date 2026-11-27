#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace galious::rom {
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
inline constexpr std::size_t image_size = 16 + 8 * 0x4000;
inline constexpr char fingerprint[] = "4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a";
struct Image {
    Bytes bytes;
    // B7 is fixed at $C000; the others are addressed via the bank window.
    const Byte* at(int bank, int addr, std::size_t count) const;
};
std::string sha256(const Bytes& bytes);
Image read_image(const std::filesystem::path& path);
Bytes read_exact(const std::filesystem::path& path, std::size_t length);
// Versioned local files carry the source fingerprint, size and payload checksum.
Bytes read_cache(const std::filesystem::path& path, const std::string& tag, std::size_t size);
void write_cache(const std::filesystem::path& path, const std::string& tag, const Bytes& payload);
void write_private(const std::filesystem::path& path, const Bytes& bytes);

inline constexpr int graphics_sets = 15;
struct Patterns {
    static constexpr int tile_count = 512;
    std::array<Byte, 8192> planar{};
    std::array<bool, tile_count> present{};
};
Patterns graphics_set(const Image& image, int set);
std::array<Byte,64> tile_pixels(const Byte* planar);
// Local runtime cache stores decoded palette indices (0xff = transparent).
struct Art {
    static constexpr int title_size = 256*240, skin_size = 32*32, skin_count = 6, glyph_size = 64;
    static constexpr int hero_w = 40, hero_h = 40, pose_count = 8;
    std::array<Byte,title_size> title{};
    std::array<std::array<Byte,skin_size>,skin_count> skin{};
    std::array<std::array<Byte,glyph_size>,36> glyph{};
    std::array<std::array<Byte,hero_w*hero_h>,pose_count> pose{};
    static constexpr int boss_w=128, boss_h=96, boss_pose_count=11;
    std::array<std::array<Byte,boss_w*boss_h>,boss_pose_count> boss{};
    static constexpr int flier_size=32;
    std::array<std::array<Byte,flier_size*flier_size>,2> castle_flier{};
};
std::unique_ptr<Art> extract_art_owned(const Image& image);
std::size_t art_payload_size();
Bytes pack_art(const Art& art);
std::unique_ptr<Art> unpack_art(const Bytes& bytes);
std::optional<Art> local_art(const std::filesystem::path& support,
                             const std::filesystem::path& source, std::string& diagnostic);
void export_art(const std::filesystem::path& source, const std::filesystem::path& dir);
std::uint32_t rgb(Byte palette_index);
}
