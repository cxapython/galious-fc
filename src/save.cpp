#include "save.hpp"

#include <array>
#include <fstream>
#include <system_error>

namespace galious {
namespace {
constexpr std::string_view prefix="G2-";
constexpr char alphabet[]="0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr size_t digits=10, code_size=prefix.size()+digits;
uint8_t crc(uint64_t v) {
    uint8_t c=0xa7;
    for(int byte=0;byte<5;++byte) {
        c^=static_cast<uint8_t>(v>>(byte*8));
        for(int bit=0;bit<8;++bit) c=static_cast<uint8_t>((c<<1)^((c&0x80)?0x07:0));
    }
    return c;
}
bool valid(const Checkpoint& c) {
    if(c.items>=(1u<<ItemCount)||c.coins<0||c.coins>999||c.arrows<0||c.arrows>20) return false;
    if(c.room!=Room::E5&&c.room!=Room::F7&&c.room!=Room::W1A5) return false;
    if(c.hero!=Hero::Popolon&&c.hero!=Hero::Aphrodite) return false;
    const bool key=(c.items&flag(CastleKey))!=0;
    return (!c.arrows||(c.items&flag(Arrow)))&&
           (key||(!(c.items&(~(flag(ForestMap)-1)))&&c.room!=Room::W1A5));
}
} // namespace

Checkpoint checkpoint(const State& s) {
    return {s.items,s.coins,s.arrows,s.hero,in_forest(s.room)?Room::W1A5:
            s.has(BossKey)?Room::F7:Room::E5};
}
void resume(State& s,const Checkpoint& c) {
    s=State{};
    s.items=c.items;s.coins=c.coins;s.arrows=c.arrows;s.hero=c.hero;s.selected=c.hero;
    enter_checkpoint(s,c.room);
}
std::string password(const Checkpoint& c) {
    if(!valid(c))return {};
    const uint64_t room=c.room==Room::W1A5?2:c.room==Room::F7?1:0;
    const uint64_t data=c.items|(uint64_t(c.coins)<<14)|(uint64_t(c.arrows)<<24)|
        (uint64_t(c.hero==Hero::Aphrodite)<<29)|(room<<30);
    uint64_t pack=data|(uint64_t(crc(data))<<32);
    std::string code(prefix);code.resize(code_size);
    for(size_t i=code_size;i>prefix.size();) {code[--i]=alphabet[pack&31];pack>>=5;}
    return code;
}
std::optional<Checkpoint> decode_password(std::string_view code) {
    if(code.size()!=code_size||code.substr(0,prefix.size())!=prefix)return {};
    constexpr std::string_view chars{alphabet};
    uint64_t v=0;
    for(char c:code.substr(prefix.size())) {
        if(c>='a'&&c<='z')c=char(c-'a'+'A');
        const auto n=chars.find(c); if(n==chars.npos)return {};
        v=(v<<5)|n;
    }
    const uint64_t data=v&0xffffffffu;
    if((v>>32)!=crc(data))return {};
    const int r=static_cast<int>(data>>30);
    if(r==3)return {};
    Checkpoint c{static_cast<uint32_t>(data&0x3fff),static_cast<int>((data>>14)&1023),
        static_cast<int>((data>>24)&31),(data&(1u<<29))?Hero::Aphrodite:Hero::Popolon,
        r==2?Room::W1A5:r==1?Room::F7:Room::E5};
    return valid(c)?std::optional<Checkpoint>(c):std::nullopt;
}
bool write_checkpoint(const std::filesystem::path& path,const Checkpoint& c) {
    const auto code=password(c);
    if(code.empty()) return false;
    std::error_code ec;
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),ec);
    if(ec)return false;
    auto temp=path;temp+=".tmp";
    {
        std::ofstream f(temp,std::ios::binary|std::ios::trunc);
        f<<code<<'\n'; f.close();
        if(!f) {std::filesystem::remove(temp,ec);return false;}
    }
    std::filesystem::rename(temp,path,ec);
    if(ec) {std::filesystem::remove(temp,ec);return false;}
    return true;
}
std::optional<Checkpoint> read_checkpoint(const std::filesystem::path& path) {
    std::ifstream f(path,std::ios::binary);
    if(!f)return {};
    std::array<char,code_size+2> bytes{};
    f.read(bytes.data(),bytes.size());
    if(f.bad()||f.gcount()!=code_size+1||bytes[code_size]!='\n')return {};
    return decode_password(std::string_view(bytes.data(),code_size));
}
} // namespace galious
