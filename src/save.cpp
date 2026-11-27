#include "save.hpp"

#include <array>
#include <fstream>
#include <system_error>

namespace galious {
namespace {
constexpr std::string_view alphabet="0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr size_t legacy_size=13;
using Packet=std::array<uint8_t,18>;
uint8_t crc(const uint8_t* data,size_t size) {
    uint8_t c=0xa7;
    for(size_t byte=0;byte<size;++byte) {
        c^=data[byte];
        for(int bit=0;bit<8;++bit)c=static_cast<uint8_t>((c<<1)^((c&0x80)?0x07:0));
    }
    return c;
}
size_t digit(char c) {
    return alphabet.find(c>='a'&&c<='z'?char(c-'a'+'A'):c);
}
bool valid(const Checkpoint& c) {
    if(c.items>>ItemCount||c.coins<0||c.coins>999||c.arrows<0||c.arrows>255||
       (c.hero!=Hero::Popolon&&c.hero!=Hero::Aphrodite)||static_cast<unsigned>(c.weapon)>=static_cast<unsigned>(Weapon::Count)||
       (c.visited&~0x3e)||c.experience<0||c.experience>7||c.hp[0]<0||c.hp[0]>max_hp||c.hp[1]<0||c.hp[1]>max_hp||
       !c.hp[static_cast<unsigned>(c.hero)])return false;
    bool anchor=c.room==Room::E5||c.room==Room::D6;
    for(int w=1;w<=5;++w) {
        if((c.items&flag(keys[w]))&&!(c.items&flag(keys[w-1])))return false;
        if((c.visited&(1<<w))&&!(c.items&flag(keys[w-1])))return false;
        if(c.room==entries[w]||c.room==gates[w])anchor|=(c.items&flag(keys[w-1]))!=0;
    }
    if(c.puppet_bridge&&!(c.items&flag(Puppet)))return false;
    if(c.ending&&!(c.items&flag(Key5)))return false;
    return anchor;
}
std::optional<Checkpoint> legacy(std::string_view code) {
    if(code.size()!=legacy_size||code.substr(0,3)!="G2-")return {};
    uint64_t value=0;
    for(char c:code.substr(3)) {
        auto d=digit(c);if(d==alphabet.npos)return {};
        value=(value<<5)|d;
    }
    const uint8_t bytes[]{uint8_t(value),uint8_t(value>>8),uint8_t(value>>16),uint8_t(value>>24),0};
    if((value>>32)!=crc(bytes,std::size(bytes)))return {};
    const unsigned room=(value>>30)&3;
    if(room==3)return {};
    Checkpoint c;
    c.items=value&0x3fff;c.coins=(value>>14)&1023;c.arrows=(value>>24)&31;
    c.hero=(value&(1u<<29))?Hero::Aphrodite:Hero::Popolon;
    c.room=room==2?Room::W1A5:room==1?Room::F7:Room::E5;
    if(c.arrows>20||(c.arrows&&!(c.items&flag(Arrow))))return {};
    if(c.room==Room::W1A5||c.items&flag(BossKey))c.visited|=2;
    return valid(c)?std::optional<Checkpoint>(c):std::nullopt;
}
} // namespace

Checkpoint checkpoint(const State& s) {
    const int w=region(s.room);
    Room r=Room::E5;
    if(w>0&&w<6)r=entries[w];
    else if(w==6)r=entries[5];
    else if(s.room==Room::D6)r=Room::D6;
    else for(int n=5;n>0;--n)if(s.has(keys[n])) {r=gates[n];break;}
    return {s.items,s.coins,s.arrows,s.hero,r,s.visited,s.weapon,s.experience,s.puppet_bridge,s.ending,s.hp};
}
void resume(State& s,const Checkpoint& c) {
    s=State{};
    s.items=c.items;s.coins=c.coins;s.arrows=c.arrows;s.hero=c.hero;s.selected=c.hero;
    s.visited=c.visited;s.weapon=c.weapon;s.experience=c.experience;s.puppet_bridge=c.puppet_bridge;s.ending=c.ending;s.hp=c.hp;
    if(c.ending) {s.mode=Mode::Ending;s.timer=0;}
    else enter_checkpoint(s,c.room);
}
std::string password(const Checkpoint& c) {
    if(!valid(c))return {};
    Packet p{};
    for(size_t i=0;i<9;++i)p[i]=static_cast<uint8_t>(c.items>>(8*i));
    p[9]=static_cast<uint8_t>(c.coins);p[10]=static_cast<uint8_t>(c.coins>>8);
    p[11]=static_cast<uint8_t>(c.arrows);p[12]=static_cast<uint8_t>(c.room);p[13]=c.visited;
    p[14]=static_cast<uint8_t>(static_cast<unsigned>(c.weapon)|(c.hero==Hero::Aphrodite?8:0)|(c.puppet_bridge?16:0)|(c.ending?32:0));
    p[15]=static_cast<uint8_t>(c.hp[0]|(c.hp[1]<<4));p[16]=static_cast<uint8_t>(c.experience);
    p[17]=crc(p.data(),17);
    std::string code="G3-";
    unsigned buf=0, bits=0;
    for(uint8_t byte:p) {
        buf=(buf<<8)|byte;bits+=8;
        while(bits>=5){bits-=5;code+=alphabet[(buf>>bits)&31];}
    }
    code+=alphabet[(buf<<(5-bits))&31];
    return code;
}
std::optional<Checkpoint> decode_password(std::string_view code) {
    if(code.substr(0,3)=="G2-")return legacy(code);
    if(code.size()!=password_size||code.substr(0,3)!="G3-")return {};
    Packet p{};size_t i=0;unsigned buf=0,bits=0;
    for(char ch:code.substr(3)) {
        const auto d=digit(ch);if(d==alphabet.npos)return {};
        buf=(buf<<5)|static_cast<unsigned>(d);bits+=5;
        if(bits>=8){bits-=8;p[i++]=static_cast<uint8_t>(buf>>bits);}
    }
    if(i!=p.size()||(buf&1)||p[17]!=crc(p.data(),17)||(p[14]&0xc0))return {};
    Checkpoint c;
    for(size_t j=0;j<9;++j)c.items|=Inventory(p[j])<<(8*j);
    c.coins=p[9]|(p[10]<<8);c.arrows=p[11];c.room=static_cast<Room>(p[12]);c.visited=p[13];
    c.weapon=static_cast<Weapon>(p[14]&7);c.hero=p[14]&8?Hero::Aphrodite:Hero::Popolon;
    c.puppet_bridge=(p[14]&16)!=0;c.ending=(p[14]&32)!=0;
    c.hp={p[15]&15,p[15]>>4};c.experience=p[16];
    return valid(c)?std::optional<Checkpoint>(c):std::nullopt;
}
bool write_checkpoint(const std::filesystem::path& path,const Checkpoint& c) {
    const auto code=password(c);
    if(code.empty())return false;
    std::error_code ec;
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),ec);
    if(ec)return false;
    auto temp=path;temp+=".tmp";
    {
        std::ofstream f(temp,std::ios::binary|std::ios::trunc);
        f<<code<<'\n';f.close();
        if(!f){std::filesystem::remove(temp,ec);return false;}
    }
    std::filesystem::rename(temp,path,ec);
    if(ec){std::filesystem::remove(temp,ec);return false;}
    return true;
}
std::optional<Checkpoint> read_checkpoint(const std::filesystem::path& path) {
    std::ifstream f(path,std::ios::binary);
    if(!f)return {};
    std::array<char,password_size+2> bytes{};
    f.read(bytes.data(),bytes.size());
    const size_t n=static_cast<size_t>(f.gcount());
    if(f.bad()||(n!=password_size+1&&n!=legacy_size+1)||bytes[n-1]!='\n')return {};
    return decode_password(std::string_view(bytes.data(),n-1));
}
} // namespace galious
