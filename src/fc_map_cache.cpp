#include "fc_map.hpp"
#include <algorithm>
#include <stdexcept>

namespace galious::fc {
namespace {
using rom::Byte;
using rom::Bytes;
void check(bool ok) {if(!ok)throw std::runtime_error("invalid native map cache");}
struct Writer {
    Bytes data;
    void byte(int value) {data.push_back(static_cast<Byte>(value));}
    void word(int value) {byte(value);byte(value>>8);}
    void anchor(Anchor a) {word(a.x);byte(a.row);byte(a.y);}
    template<class T> void bytes(const T& values) {data.insert(data.end(),values.begin(),values.end());}
};
struct Reader {
    const Bytes& data;
    std::size_t i=0;
    Byte byte() {check(i<data.size());return data[i++];}
    int word() {const int low=byte();return low+256*byte();}
    Anchor anchor() {return {word(),byte(),byte()};}
    template<class T> void bytes(T& values,int max=255) {
        for(auto& v:values) {v=byte();check(v<=max);}
    }
};
bool valid_anchor(const Region& z,Anchor p) {
    return p.x>=0&&p.x<z.width*page_width&&p.row>=0&&p.row<=z.height&&
        p.y>=hud_height&&p.y<hud_height+page_height;
}
}

// Explicit wire format; no structs, pointers, or raw ROM banks are persisted.
rom::Bytes pack_map(const Map& map) {
    Writer w;
    for(const auto& p:map.palettes)w.bytes(p);
    w.bytes(map.castle_torches);w.bytes(map.arena_palette);
    for(const auto& z:map.regions) {
        w.byte(z.width);w.byte(z.height);w.anchor(z.start);w.anchor(z.arena_lobby);w.anchor(z.return_to_castle);
        w.byte(z.variant_item);w.byte(z.entry_sector);w.byte(z.chant_size);w.bytes(z.chant);
        for(const auto& matrix:z.matrices) {w.word(static_cast<int>(matrix.size()));w.bytes(matrix);}
        for(const auto& ptr:z.pages) {
            w.byte(ptr!=nullptr);
            if(!ptr)continue;
            w.bytes(ptr->metatiles);w.bytes(ptr->collision);
            for(auto tile:ptr->tiles) {w.byte(tile.pattern);w.byte(tile.palette);}
            w.byte(static_cast<int>(ptr->covers.size()));
            for(const auto& cover:ptr->covers) {
                w.byte(cover.index);
                for(const auto& q:cover.phases) {
                    w.byte(q.collision);
                    for(auto t:q.tiles) {w.byte(t.pattern);w.byte(t.palette);}
                }
            }
        }
        w.word(static_cast<int>(z.objects.size()));
        for(const auto& o:z.objects) {
            w.anchor(o.at);w.word(o.address);w.byte(o.id);w.byte(o.flags);w.byte(o.arg);w.byte(o.hp);w.byte(o.contact_operand);
        }
        w.byte(static_cast<int>(z.services.size()));
        for(const auto& s:z.services) {w.byte(s.page);w.word(s.address);w.bytes(s.parameters);for(int price:s.prices)w.word(price);}
        w.byte(static_cast<int>(z.row_palettes.size()));
        for(std::size_t i=0;i<z.row_palettes.size();++i) {w.bytes(z.row_palettes[i]);w.byte(z.animated_rows[i]);}
        w.bytes(z.animated_palettes);
        for(const auto& p:z.patterns)w.bytes(p);
    }
    w.byte(static_cast<int>(map.lift_records.size()));
    for(const auto& d:map.lift_records) {
        w.anchor(d.at);w.byte(d.vertical|(d.reverse<<1));
        for(int endpoint:d.ends)w.word(endpoint);
    }
    for(const auto& z:map.regions) {
        w.byte(static_cast<int>(z.lift_slots.size()));
        for(const auto& ids:z.lift_slots)w.bytes(ids);
    }
    check(w.data.size()<=max_map_payload);
    return std::move(w.data);
}

std::unique_ptr<Map> unpack_map(const rom::Bytes& bytes,bool covers,bool lifts) {
    check(bytes.size()<=max_map_payload);
    Reader r{bytes};
    auto map=std::make_unique<Map>();
    for(auto& p:map->palettes)r.bytes(p,63);
    r.bytes(map->castle_torches);r.bytes(map->arena_palette);
    for(int area=0;area<6;++area) {
        auto& z=map->regions[area];
        z.width=r.byte();z.height=r.byte();
        check(z.width>0&&z.width<=16&&z.height>0&&z.height<=16&&z.width*z.height<256);
        z.start=r.anchor();z.arena_lobby=r.anchor();z.return_to_castle=r.anchor();
        z.variant_item=r.byte();z.entry_sector=r.byte();z.chant_size=r.byte();r.bytes(z.chant);
        check(valid_anchor(z,z.start)&&z.start.row<z.height&&z.variant_item<128&&z.chant_size<=z.chant.size());
        if(area)check(valid_anchor(z,z.arena_lobby)&&z.arena_lobby.row==z.height&&valid_anchor(map->regions[0],z.return_to_castle));
        for(auto& m:z.matrices) {
            const int size=r.word();check(size==z.width*z.height+(area?(area==5?5:3):0));
            m.resize(size);r.bytes(m);
        }
        for(auto& ptr:z.pages) {
            const int present=r.byte();check(present<=1);
            if(!present)continue;
            ptr=std::make_unique<Page>();
            r.bytes(ptr->metatiles,rom::metatile_counts[area]-1);r.bytes(ptr->collision);
            for(auto& t:ptr->tiles) {t={r.byte(),r.byte()};check(t.palette<4);}
            if(!covers)continue;
            const int count=r.byte();check(count<=192);
            int last=-1;
            for(int i=0;i<count;++i) {
                Cover cover{r.byte()};
                check(cover.index>last&&cover.index<192);
                last=cover.index;
                for(auto& q:cover.phases) {
                    q.collision=r.byte();
                    for(auto& t:q.tiles) {t={r.byte(),r.byte()};check(t.palette<4);}
                }
                check(cover.phases[1].collision==ptr->collision[cover.index]);
                ptr->covers.push_back(cover);
            }
        }
        check(!z.pages[empty_page]);
        for(const auto& m:z.matrices)for(Byte id:m)check(id==empty_page||z.pages[id]!=nullptr);
        check(z.page_at(0,z.start.row,z.start.x/page_width));
        if(area)check(z.page_at(0,z.height,1)&&z.page_at(0,z.height,2));
        const int count=r.word();check(count<=4096);
        for(int i=0;i<count;++i) {
            const auto at=r.anchor();const int address=r.word(),id=r.byte(),flags=r.byte(),arg=r.byte(),hp=r.byte(),operand=r.byte();
            check(at.x<z.width*page_width&&at.row<z.height+(area!=0)&&address>=0x8000&&address<0xc000&&id<128&&(flags==0||flags==128));
            z.objects.push_back({at,address,id,flags,arg,hp,operand>=128?operand-256:operand});
        }
        const int services=r.byte();check(services<24);
        for(int i=0;i<services;++i) {
            Service door{r.byte(),r.word()};r.bytes(door.parameters);
            for(auto& price:door.prices) {price=r.word();check(price<=9999);}
            check(door.page<empty_page&&door.address>=0x8000&&door.address<0xc000);
            z.services.push_back(door);
        }
        check(r.byte()==z.height+(area!=0));
        for(int row=0;row<z.height+(area!=0);++row) {
            std::array<Byte,4> p{};r.bytes(p);z.row_palettes.push_back(p);
            const auto animated=r.byte();check(animated<=1);z.animated_rows.push_back(animated!=0);
        }
        r.bytes(z.animated_palettes);
        for(auto& pattern:z.patterns)r.bytes(pattern,3);
    }
    if(lifts) {
        const int count=r.byte();check(count<=10);
        for(int i=0;i<count;++i) {
            const auto at=r.anchor();const int flags=r.byte(),far=r.word(),near=r.word();
            const bool vertical=(flags&1)!=0;
            const int start=vertical?lift_ordinate(at.row,at.y):at.x;
            const int limit=vertical?16*lift_row_span:16*page_width;
            check(flags<4&&at.x<16*page_width&&at.row<16&&at.y>=lift_row_origin&&at.y<240&&((flags&2)?near<=start:start<=far)&&near<far&&far<limit);
            map->lift_records.push_back({at,vertical,(flags&2)!=0,{far,near}});
        }
        for(auto& z:map->regions) {
            const int count=r.byte();check(count<=z.width);
            for(int i=0;i<count;++i) {
                std::array<rom::Byte,2> ids{};r.bytes(ids,static_cast<int>(map->lift_records.size()));
                z.lift_slots.push_back(ids);
            }
        }
    }
    check(r.i==bytes.size());
    return map;
}
} // namespace galious::fc
