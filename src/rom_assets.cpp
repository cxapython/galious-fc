#include "rom_assets.hpp"

#include <CommonCrypto/CommonDigest.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <unistd.h>

namespace galious::rom {
namespace {
constexpr char art_tag[]="GFART3\n";
constexpr std::size_t art_size=(1+Art::ending_pages)*Art::title_size+
    Art::skin_count*Art::metatile_capacity*Art::skin_size+(36+Art::hud_tiles)*Art::glyph_size+32*3+
    Art::pose_count*Art::hero_w*Art::hero_h+Art::boss_pose_count*Art::boss_w*Art::boss_h+
    Art::enemy_pose_count*Art::enemy_size*Art::enemy_size;
void require(bool condition, const char* message) {if(!condition)throw std::runtime_error(message);}
int word(const Byte* p) {return p[0]|(p[1]<<8);}
int signed_byte(Byte p) {return p<128?p:p-256;}
Bytes encode(const Art& art) {
    Bytes b;
    b.reserve(art_size);
    const auto add=[&](const auto& a){b.insert(b.end(),a.begin(),a.end());};
    add(art.title);
    for(const auto& a:art.ending)add(a);
    for(const auto& area:art.terrain)for(const auto& a:area)add(a);
    for(const auto& a:art.glyph)add(a);
    for(const auto& a:art.hud)add(a);
    add(art.hud_names);
    for(const auto& a:art.pose)add(a);
    for(const auto& a:art.boss)add(a);
    for(const auto& a:art.enemy)add(a);
    return b;
}
std::unique_ptr<Art> decode(const Bytes& b) {
    require(b.size()==art_size,"invalid art cache size");
    auto result=std::make_unique<Art>();
    auto& art=*result;
    auto at=b.begin();
    const auto read=[&](auto& a, Byte max, bool transparent=false) {
        std::copy_n(at,a.size(),a.begin());at+=a.size();
        require(std::all_of(a.begin(),a.end(),[&](Byte v){return v<=max||(transparent&&v==255);}),"asset cache has invalid color indices");
    };
    read(art.title,63);
    for(auto& a:art.ending)read(a,63);
    for(auto& area:art.terrain)for(auto& a:area)read(a,63);
    for(auto& a:art.glyph)read(a,3);
    for(auto& a:art.hud)read(a,3);
    read(art.hud_names,Art::hud_tiles-1);
    for(auto& a:art.pose)read(a,63,true);
    for(auto& a:art.boss)read(a,63,true);
    for(auto& a:art.enemy)read(a,63,true);
    return result;
}
}
std::size_t art_payload_size() {return art_size;}
Bytes pack_art(const Art& art) {return encode(art);}
std::unique_ptr<Art> unpack_art(const Bytes& bytes) {return decode(bytes);}

std::string sha256(const Bytes& bytes) {
    std::array<unsigned char,CC_SHA256_DIGEST_LENGTH> hash{};
    require(bytes.size()<=UINT32_MAX,"input exceeds SHA-256 buffer limit");
    CC_SHA256(bytes.data(),static_cast<CC_LONG>(bytes.size()),hash.data());
    std::string result;
    for (auto value:hash) {result+="0123456789abcdef"[value>>4];result+="0123456789abcdef"[value&15];}
    return result;
}
const Byte* Image::at(int bank, int addr, std::size_t count) const {
    const int base=bank==7?0xc000:0x8000;
    const int off=addr-base;
    require(bytes.size()==image_size&&bank>=0&&bank<8&&off>=0&&off<0x4000&&count<=std::size_t(0x4000-off),"read crosses PRG bank");
    return bytes.data()+16+bank*0x4000+off;
}
Bytes read_exact(const std::filesystem::path& path, std::size_t length) {
    require(std::filesystem::is_regular_file(path),"input is not a regular file");
    std::ifstream source(path,std::ios::binary);
    require(source.is_open(),"could not read file");
    Bytes result(length+1);
    source.read(reinterpret_cast<char*>(result.data()),static_cast<std::streamsize>(result.size()));
    require(!source.bad()&&source.gcount()==static_cast<std::streamsize>(length),"unexpected file size or read error");
    result.resize(length);
    return result;
}
Image read_image(const std::filesystem::path& path) {
    auto b=read_exact(path,image_size);
    require(sha256(b)==fingerprint,"ROM SHA-256 is not the pinned FC [f1] revision");
    constexpr Byte header[]{'N','E','S',0x1a,8,0,0x21,0,0,0,0,0,0,0,0,0};
    require(std::equal(std::begin(header),std::end(header),b.begin()),"unexpected iNES header");
    return {std::move(b)};
}
void write_private(const std::filesystem::path& path, const Bytes& bytes) {
    require(!path.parent_path().empty(),"missing private output directory");
    std::filesystem::create_directories(path.parent_path());
    auto pattern=(path.parent_path()/".galious-import.XXXXXX").string();
    int fd=mkstemp(pattern.data());
    if(fd<0)throw std::system_error(errno,std::generic_category(),"open private cache");
    const auto fail=[&](const char* message){
        const auto error=errno;
        if(fd>=0)close(fd);
        unlink(pattern.c_str());
        throw std::system_error(error,std::generic_category(),message);
    };
    for(std::size_t i=0;i<bytes.size();) {
        const auto n=write(fd,bytes.data()+i,bytes.size()-i);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)fail("write private cache");
        i+=static_cast<std::size_t>(n);
    }
    if(fsync(fd)<0)fail("sync private cache");
    const auto closed=close(fd);fd=-1;
    if(closed<0||rename(pattern.c_str(),path.c_str())<0)fail("replace private cache");
}
Bytes read_cache(const std::filesystem::path& path,const std::string& tag,std::size_t size) {
    const std::string header=tag+fingerprint+"\n";
    const auto b=read_exact(path,header.size()+64+size);
    require(std::equal(header.begin(),header.end(),b.begin()),"invalid cache version or ROM fingerprint");
    Bytes payload(b.begin()+header.size()+64,b.end());
    const auto digest=sha256(payload);
    require(std::equal(digest.begin(),digest.end(),b.begin()+header.size()),"cache checksum mismatch");
    return payload;
}
void write_cache(const std::filesystem::path& path,const std::string& tag,const Bytes& payload) {
    const std::string header=tag+fingerprint+"\n"+sha256(payload);
    Bytes out(header.begin(),header.end());out.insert(out.end(),payload.begin(),payload.end());
    write_private(path,out);
}
Patterns graphics_set(const Image& image,int set) {
    require(set>=0&&set<graphics_sets,"unknown CHR load set");
    const int address=word(image.at(7,0xc83c+2*set,2));
    Patterns out;
    for(int i=0;i<5;++i) {
        const auto p=image.at(7,address+i*3,1);
        const int bank=*p;
        if(bank==255)return out;
        const int ptr=word(image.at(7,address+i*3+1,2));
        const auto h=image.at(bank,ptr,4);
        const int dest=word(h), length=word(h+2);
        require(length>0&&dest+length<=8192&&((dest|length)&15)==0,"invalid CHR range");
        std::copy_n(image.at(bank,ptr+4,length),length,out.planar.begin()+dest);
        std::fill_n(out.present.begin()+dest/16,length/16,true);
    }
    throw std::runtime_error("unterminated CHR set");
}
std::array<Byte,64> tile_pixels(const Byte* p) {
    std::array<Byte,64> a{};
    for(int y=0;y<8;++y)for(int x=0;x<8;++x) {
        const int bit=7-x;
        a[y*8+x]=((p[y]>>bit)&1)|(((p[y+8]>>bit)&1)<<1);
    }
    return a;
}

std::unique_ptr<Art> extract_art_owned(const Image& image) {
    const auto title=graphics_set(image,6), castle=graphics_set(image,0);
    auto pixels=[](const Patterns& set,int index) {
        if(index<0||index>=Patterns::tile_count||!set.present[index])
            throw std::runtime_error("tile not written by this set: "+std::to_string(index));
        return tile_pixels(set.planar.data()+index*16);
    };
    auto result=std::make_unique<Art>();
    auto& out=*result;
    std::array<Byte,960> names{};
    auto rows=[&](int addr,int x,int y,int count) {
        for(int i=0;i<count;++i)std::copy_n(image.at(6,addr+15*i,15),15,names.begin()+32*(y+i)+x);
    };
    rows(0xb426,9,7,3);
    rows(0xb3db,1,11,5);
    rows(0xb4ef,16,11,6);
    std::array<Byte,64> attrs{};
    std::copy_n(image.at(6,0xb477,30),30,attrs.begin()+10);
    std::array<Byte,16> tpal{};
    std::copy_n(image.at(4,0xb876,tpal.size()),tpal.size(),tpal.begin());
    std::copy_n(image.at(7,0xcffd,3),3,tpal.begin()+1);
    std::copy_n(image.at(7,0xd000,3),3,tpal.begin()+5);
    std::copy_n(image.at(7,0xcff1,3),3,tpal.begin()+13);
    for(int y=0;y<30;++y)for(int x=0;x<32;++x) {
        const int k=(attrs[(y/4)*8+x/4]>>((y&2)*2+(x&2)))&3;
        const auto tile=pixels(title,names[y*32+x]);
        for(int r=0;r<8;++r)for(int c=0;c<8;++c) {
            const int p=tile[r*8+c];
            out.title[(y*8+r)*256+x*8+c]=tpal[p?k*4+p:0];
        }
    }
    for(int i=0;i<36;++i)out.glyph[i]=pixels(title,i<10?'0'+i:'A'+i-10);
    // B4:$B4A4 HUD nametable commands; only the top three rows belong to this panel.
    for(int i=0;i<Art::hud_tiles;++i)out.hud[i]=pixels(castle,i);
    // Command starts and payload lengths are checked below using the original
    // $FD/$FE delimiters rather than copying HUD bytes into the executable.
    for(int p=0xb4a5;p<0xb4e5;) {
        const int destination=word(image.at(4,p,2))-0x2000;p+=2;
        for(int x=destination;;++x) {
            const int tile=*image.at(4,p++,1);
            if(tile>=0xfd)break;
            require(x>=0&&x<96&&tile<Art::hud_tiles,"unexpected HUD command");
            out.hud_names[x]=tile;
        }
    }
    // B4:$AF80/$ADEF/$AEA2: ending text and the leading credits window.
    // Preserve their tile positions. The remake paginates rather than duplicating
    // the original hardware scroll and palette animation.
    for(int i=0;i<Art::ending_pages;++i) {
        const int row_table=0xaf98+8*i;
        const int start=word(image.at(4,row_table,2))-0x2000;
        const int source=word(image.at(4,row_table+2,2));
        const int rows=i==0?13:12;
        const int columns=i==0?28:16;
        auto& page=out.ending[i];page.fill(0x0f);
        for(int row=0;row<rows;++row)for(int x=0;x<columns;++x) {
            const int target=start+row*64+x;
            const int t=*image.at(4,source+row*columns+x,1);
            const auto pix=pixels(title,t);
            for(int py=0;py<8;++py)for(int px=0;px<8;++px) {
                const auto index=pix[py*8+px];
                page[((target/32)*8+py)*256+(target%32)*8+px]=index?tpal[index]:0x0f;
            }
        }
    }
    const int palette_base=word(image.at(7,0xcf41,2));
    std::array<std::array<int,4>,Art::skin_count> enemy_colors{};
    for(int world=0;world<Art::skin_count;++world) {
        const auto set=world?graphics_set(image,world):castle;
        const int profile=word(image.at(7,0xc2c7+world*2,2));
        const int defs=word(image.at(6,profile+4,2)),attrs=word(image.at(6,profile+6,2));
        const int entry=word(image.at(6,profile+16,2));
        const int sector=*image.at(6,entry+5,1);
        const int pal_table=word(image.at(6,profile+14,2));
        const auto* ids=image.at(6,pal_table+sector*5,5);
        enemy_colors[world]={0xcf43,palette_base+ids[3]*3,palette_base+ids[4]*3,palette_base+3*3};
        require(attrs-defs==16*metatile_counts[world],"unexpected metatile table span");
        for(int block=0;block<metatile_counts[world];++block) {
            const auto* blocks=image.at(3,defs+16*block,16);
            const int attribute=*image.at(3,attrs+block,1);
            for(int i=0;i<16;++i) {
                const auto tile=pixels(set.present[blocks[i]]?set:castle,blocks[i]);
                const int pal=(attribute>>((i/8)*4+(i%4)/2*2))&3;
                const auto* palette=image.at(7,palette_base+(pal?ids[pal-1]:2)*3,3);
                for(int y=0;y<8;++y)for(int x=0;x<8;++x) {
                    const auto p=tile[y*8+x];
                    out.terrain[world][block][((i/4)*8+y)*32+(i%4)*8+x]=p?palette[p-1]:0x0f;
                }
            }
        }
    }
    const auto sprite=[&](auto& dst,int w,int h,int origin_x,int origin_y,
                          const Patterns& set,int bank,int p,const std::array<int,4>& palette_addr) {
        int attr=0;
        const int meta=*image.at(bank,p++,1),count=meta&63,flags=meta&0xc0;
        require(count>0&&count<24,"unsupported metasprite size");
        dst.fill(255);
        for(int j=0;j<count;++j) {
            int y=*image.at(bank,p++,1);
            if(y==0x80) {
                p=word(image.at(bank,p,2));
                y=*image.at(bank,p++,1);
                require(y!=0x80,"nested sprite link");
            }
            const int tile=*image.at(bank,p++,1);
            if(!(y&1))attr=*image.at(bank,p++,1);
            int x=signed_byte(*image.at(bank,p++,1));
            if(flags&64)x=-x-8;
            y=y<128?y/2:y/2-128;
            const int base=(tile&1)*256+(tile&254),bits=attr^flags;
            const auto* palette=image.at(7,palette_addr[bits&3],3);
            const auto t1=pixels(set,base),t2=pixels(set,base+1);
            for(int r=0;r<16;++r)for(int c=0;c<8;++c) {
                const int a=(bits&128)?15-r:r,b=(bits&64)?7-c:c;
                const int color=(a<8?t1:t2)[(a%8)*8+b];
                const int dx=origin_x+x+c,dy=origin_y+y+r;
                if(color&&dx>=0&&dx<w&&dy>=0&&dy<h) {
                    auto& v=dst[dy*w+dx];
                    if(v==255)v=palette[color-1]; // first OAM sprite wins overlaps
                }
            }
        }
    };
    constexpr int poses[]{0x8893,0x88a1,0x88af,0x88c0};
    for(int i=0;i<Art::pose_count;++i) {
        const std::array<int,4> addresses{i<4?0xcf43:0xcf46,0xcf58,0xcf5b,0xcf4c};
        sprite(out.pose[i],Art::hero_w,Art::hero_h,Art::hero_w/2,Art::hero_h+1,castle,5,poses[i%4],addresses);
    }
    const auto object_pose=[&](int object,int stage) {
        const int base=word(image.at(6,0x7fff+2*object,2));
        return word(image.at(6,base+2*stage,2));
    };
    int pose=0;
    for(const auto actor:enemy_art) {
        const auto set=graphics_set(image,actor.world<6?actor.world:9);
        const auto ids=image.at(4,0xaba3+4,4);
        const std::array<int,4> rescue{palette_base+ids[0]*3,palette_base+ids[1]*3,palette_base+ids[2]*3,palette_base+ids[3]*3};
        const auto& colors=actor.world<6?enemy_colors[actor.world]:rescue;
        for(int stage=0;stage<actor.stages;++stage)
            sprite(out.enemy.at(pose++),Art::enemy_size,Art::enemy_size,32,32,set,6,object_pose(actor.object,stage),colors);
    }
    pose=0;
    for(const auto actor:boss_art) {
        auto set=graphics_set(image,actor.world);
        const auto extra=graphics_set(image,actor.world+9);
        for(int t=0;t<Patterns::tile_count;++t)if(extra.present[t]) {
            const auto begin=16*t;
            std::copy_n(extra.planar.data()+begin,16,set.planar.data()+begin);
            set.present[t]=true;
        }
        const std::array<int,4> addresses{palette_base,palette_base+30*3,palette_base+31*3,palette_base+3*3};
        for(int stage=0;stage<actor.stages;++stage)
            sprite(out.boss.at(pose++),Art::boss_w,Art::boss_h,Art::boss_w/2,Art::boss_h/2,set,6,
                object_pose(actor.object,stage),addresses);
    }
    return result;
}

std::unique_ptr<Art> local_art(const std::filesystem::path& support,const std::filesystem::path& source,std::string& diagnostic) {
    if(support.empty())return {};
    const auto path=support/"original-art-v3.cache";
    if(!source.empty()) {
        try {
            if(!std::filesystem::exists(path)||!std::filesystem::equivalent(source,path)) {
                auto art=extract_art_owned(read_image(source));
                write_cache(path,art_tag,encode(*art));
                diagnostic="Original artwork imported";
                return art;
            }
            diagnostic="Artwork import source aliases cache";
        }catch(const std::exception& e) {diagnostic=e.what();}
    }
    try {
        if(std::filesystem::exists(path))return decode(read_cache(path,art_tag,art_size));
    }catch(const std::exception& e) {if(diagnostic.empty())diagnostic=e.what();}
    return {};
}
void export_art(const std::filesystem::path& source,const std::filesystem::path& dir) {
    require(dir.filename()=="local-assets"&&!std::filesystem::is_symlink(dir),"use a private local-assets directory");
    const auto image=read_image(source);
    auto write=[&](const std::string& name,const Bytes& b) {
        const auto path=dir/name;
        require(!std::filesystem::exists(path)||!std::filesystem::equivalent(source,path),"output aliases ROM");
        write_private(path,b);
    };
    const auto data=extract_art_owned(image);
    const auto& art=*data;
    write("title-256x240.index",Bytes(art.title.begin(),art.title.end()));
    write("hud-layout.index",Bytes(art.hud_names.begin(),art.hud_names.end()));
    for(int i=0;i<Art::ending_pages;++i) {
        const auto& page=art.ending[i];
        write("ending-"+std::to_string(i)+".index",Bytes(page.begin(),page.end()));
    }
    for(int i=0;i<Art::skin_count;++i) {
        Bytes area;
        for(int tile=0;tile<metatile_counts[i];++tile) {
            const auto& block=art.terrain[i][tile];
            area.insert(area.end(),block.begin(),block.end());
        }
        write("terrain-"+std::to_string(i)+".index",area);
    }
    for(int i=0;i<Art::pose_count;++i)
        write("pose-"+std::to_string(i)+".index",Bytes(art.pose[i].begin(),art.pose[i].end()));
    const auto export_actors=[&](const auto& actors,const auto& frames,std::string prefix) {
        int i=0;
        for(auto actor:actors)for(int stage=0;stage<actor.stages;++stage) {
            const auto& f=frames[i++];
            const auto stem=prefix+std::to_string(actor.world)+"-"+std::to_string(actor.object)+"-"+std::to_string(stage);
            write(stem+".index",Bytes(f.begin(),f.end()));
        }
    };
    export_actors(enemy_art,art.enemy,"enemy-");
    export_actors(boss_art,art.boss,"boss-");
    for(int set=0;set<graphics_sets;++set) {
        const auto atlas=graphics_set(image,set);
        Bytes indices;
        indices.reserve(512*64);
        for(int t=0;t<512;++t) {
            const auto pix=tile_pixels(atlas.planar.data()+16*t);
            if(atlas.present[t])indices.insert(indices.end(),pix.begin(),pix.end());
            else indices.insert(indices.end(),64,255);
        }
        write("set-"+std::to_string(set)+".index",indices);
    }
}

std::uint32_t rgb(Byte index) {
    // Nominal NTSC display RGB, not an attempt to reproduce composite artifacts.
    constexpr std::uint32_t palette[]{
        0x626262,0x001fb2,0x2404c8,0x5200b2,0x730076,0x800024,0x730b00,0x522800,
        0x244400,0x005700,0x005c00,0x005324,0x003c76,0,0,0,
        0xababab,0x0d57ff,0x4b30ff,0x8a13ff,0xbc08d6,0xd21269,0xc72e00,0x9d5400,
        0x607b00,0x209800,0x00a300,0x009942,0x007db4,0,0,0,
        0xffffff,0x53aeff,0x9085ff,0xd365ff,0xff57ff,0xff5dcf,0xff7757,0xfa9e00,
        0xbdc700,0x7ae700,0x43f611,0x26ef7e,0x2cd5f4,0x4e4e4e,0,0,
        0xffffff,0xb6e1ff,0xceccff,0xe9bdff,0xffb8ff,0xffbaf0,0xffc5c0,0xffd59a,
        0xe9e681,0xcef481,0xb6fb9a,0xa9fac0,0xa9f0f0,0xb8b8b8,0,0};
    return 0xff000000u|palette[index&63];
}
}
