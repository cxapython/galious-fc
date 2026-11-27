#include "fc_map.hpp"
#include <algorithm>
#include <stdexcept>

namespace galious::fc {
namespace {
using rom::Byte;
void require(bool ok,const char* message) {if (!ok) throw std::runtime_error(message);}
int word(const rom::Image& image,int bank,int at) {
    const auto* p=image.at(bank,at,2); return p[0]+256*p[1];
}
Byte byte(const rom::Image& image,int bank,int at) {return *image.at(bank,at,1);}
std::array<Byte,columns*rows> cells(const rom::Image& image,int start,int bound) {
    std::array<Byte,columns*rows> out{};
    auto src=start;
    auto take=[&] {require(src<bound&&src-start<2*int(out.size()),"FC page stream overflow");return byte(image,3,src++);};
    std::size_t i=0;
    while(i<out.size()) {
        const Byte op=take();
        if(op<128)out[i++]=op;
        else if(op<240) {
            const Byte tile=take();
            for(int n=op&127;n>0&&i<out.size();--n)out[i++]=tile;
        } else {
            std::size_t from=(op&15)*columns;
            for(int n=0;n<columns&&i<out.size();++n) {
                require(from<i,"FC page stream has uninitialized backreference");
                out[i++]=out[from++];
            }
        }
    }
    return out;
}
void decode_page(Region& region,const rom::Image& image,int id,int layout,int definitions,int attrs,int limits,int overlays) {
    const int ptr=word(image,3,layout+2*(id&127));
    require(ptr>layout&&ptr<definitions,"bad FC page pointer");
    auto result=std::make_unique<Page>();
    auto& page=*result;
    page.metatiles=cells(image,ptr,definitions);
    std::array<bool,16*12> covered{};
    if(id<128) {
        const auto ptr=word(image,6,overlays+2*id);
        int i=0;
        for(;i<256;++i) {
            const Byte packed=byte(image,6,ptr+i);
            if(packed>=0xfc)break;
            if((packed&15)<12)covered[(packed&15)*16+(packed>>4)]=true;
        }
        require(i!=256,"unterminated FC overlay");
    }
    const auto* thresholds=image.at(6,limits,16);
    const auto* flags=image.at(7,0xcd96,16);
    const auto classify=[&](Byte p) {
        const auto* limit=std::find_if(thresholds,thresholds+16,[&](Byte b){return p<b;});
        require(limit!=thresholds+16,"unclassified FC floor tile");
        return flags[limit-thresholds];
    };
    for(int j=0;j<columns*rows;++j) {
        const int id=page.metatiles[j];
        require(id<(attrs-definitions)/16,"bad FC metatile index");
        const auto* metatile=image.at(3,definitions+16*id,16);
        const auto pal=byte(image,3,attrs+id);
        const int base_x=j%columns,base_y=j/columns;
        for(int q=0;q<4;++q) {
            const int qx=base_x*2+q%2,qy=base_y*2+q/2,qi=qy*16+qx;
            Cover cover{static_cast<Byte>(qi)};
            const bool replacement=covered[qi];
            for(int sy=0;sy<2;++sy)for(int sx=0;sx<2;++sx) {
                const int k=sy*2+sx;
                cover.phases[0].tiles[k]={metatile[(q%2)*2+(q/2)*8+4*sy+sx],Byte((pal>>(q*2))&3)};
                if(replacement)for(int phase=1;phase<=3;++phase) {
                    // B7:$CCB8–CCDC: four patterns per overlay phase, column-major.
                    const auto p=Byte(thresholds[2]+4*(phase-1)+2*sx+sy);
                    cover.phases[phase].tiles[k]={p,1};
                }
                page.tiles[(qy*2+sy)*32+qx*2+sx]=cover.phases[replacement?1:0].tiles[k];
            }
            page.collision[qi]=classify(cover.phases[replacement?1:0].tiles[0].pattern);
            if(replacement) {
                for(auto& phase:cover.phases)phase.collision=classify(phase.tiles[0].pattern);
                page.covers.push_back(cover);
            }
        }
    }
    std::sort(page.covers.begin(),page.covers.end(),[](const Cover& a,const Cover& b){return a.index<b.index;});
    region.pages[id]=std::move(result);
}
} // namespace

rom::Byte Region::page_id(unsigned variant,int row,int col) const {
    if(variant>=matrices.size()||row<0||row>height||col<0||col>=width)return empty_page;
    const auto i=std::size_t(row*width+col);
    const auto& grid=matrices[variant];
    return i<grid.size()?grid[i]:empty_page;
}
const Page* Region::page_at(unsigned variant,int row,int col) const {return pages[page_id(variant,row,col)].get();}
namespace {
int quadrant_index(Anchor p) {return ((p.y-hud_height)/16)*16+(p.x%page_width)/16;}
const Cover* find_cover(const Page& page,int index) {
    const auto it=std::lower_bound(page.covers.begin(),page.covers.end(),index,
                                  [](const Cover& q,int i){return q.index<i;});
    return it!=page.covers.end()&&it->index==index?&*it:nullptr;
}
const Quadrant* edited_quadrant(const Page& p,rom::Byte id,int col,int index,const TerrainEdits& edits) {
    for(const auto& e:edits)if(e.col==col&&e.index==index&&e.page==id) {
        const auto* cover=find_cover(p,index);
        return cover&&e.phase<cover->phases.size()?&cover->phases[e.phase]:nullptr;
    }
    return nullptr;
}
}
const Cover* Region::cover_at(unsigned variant,Anchor pos) const {
    if(pos.x<0||pos.y<hud_height||pos.y>=hud_height+page_height)return nullptr;
    const auto* p=page_at(variant,pos.row,pos.x/page_width);
    return p?find_cover(*p,quadrant_index(pos)):nullptr;
}
rom::Byte Region::collision_at(unsigned variant,Anchor pos,const TerrainEdits& edits) const {
    if(pos.x<0||pos.y<hud_height||pos.y>=hud_height+page_height)return 0xe8;
    const auto col=pos.x/page_width;
    const auto id=page_id(variant,pos.row,col);
    const auto* p=pages[id].get();
    if(!p)return 0xe8;
    const auto qi=quadrant_index(pos);
    if(const auto* q=edited_quadrant(*p,id,col,qi,edits))return q->collision;
    return p->collision[qi];
}
const Service* Region::door_at(unsigned variant,Anchor pos,const TerrainEdits& edits) const {
    if(pos.x<0)return nullptr;
    const auto id=page_id(variant,pos.row,pos.x/page_width);
    if(id==empty_page||(collision_at(variant,{pos.x-12,pos.row,pos.y-17},edits)|
                        collision_at(variant,{pos.x+12,pos.row,pos.y-17},edits))!=0x20)return nullptr;
    const auto found=std::find_if(services.begin(),services.end(),[&](const auto& d){return d.page==id;});
    return found==services.end()?nullptr:&*found;
}
int Region::centered_camera(int x) const {return std::clamp(x-page_width/2,0,std::max(0,(width-1)*page_width));}

Map decode(const rom::Image& image) {
    Map output;
    const auto* table=image.at(6,0x905c,10*9); // ten records referenced by $900C–$905B
    for(int i=0;i<10;++i) {
        const auto* p=table+9*i;
        const bool vertical=(p[0]&1)!=0;
        const auto ordinal=[vertical](int hi,int lo) {return vertical?lift_ordinate(hi,lo):hi*256+lo;};
        output.lift_records.push_back({{p[1]*256+p[2],p[3],p[4]},vertical,(p[0]&2)!=0,
                                       {ordinal(p[5],p[6]),ordinal(p[7],p[8])}});
    }
    const auto castle=rom::graphics_set(image,0);
    const int palette=word(image,7,0xcf41);
    // $CE5F selects a row palette. Only referenced slots are materialized.
    auto palette_entry=[&](int id) {
        require(id>=0&&id<256,"bad FC palette ID");
        output.palettes[id][0]=0x0f;
        const auto* p=image.at(7,palette+id*3,3);
        std::copy_n(p,3,output.palettes[id].begin()+1);
    };
    for(int w=0;w<6;++w) {
        auto& z=output.regions[w];
        const int d=word(image,7,0xc2c7+2*w);
        const int index=word(image,6,d),layout=word(image,6,d+2),definitions=word(image,6,d+4),attrs=word(image,6,d+6);
        const int limits=word(image,6,d+8),overlays=word(image,6,d+10),doors=word(image,6,d+12);
        const int color=word(image,6,d+14),entry=word(image,6,d+16);
        z.width=byte(image,6,index);z.height=byte(image,6,index+1);
        require(z.width>0&&z.width<=16&&z.height>0&&z.height<=16&&z.width*z.height<256,"bad FC map dimensions");
        if(w!=1&&w!=5) {
            const int slots=word(image,6,0x9000+2*w);
            const int bound=w==0?0x902c:w==4?0x905c:word(image,6,0x9000+2*(w+1));
            require(slots>=0x900c&&slots<bound&&bound<=0x905c,"bad FC lift slot span");
            for(int x=0;x<z.width&&slots+2*x+1<bound;++x) {
                const auto* p=image.at(6,slots+2*x,2);
                require(p[0]<=output.lift_records.size()&&p[1]<=output.lift_records.size(),"bad FC lift record ID");
                z.lift_slots.push_back({p[0],p[1]});
            }
        }
        require(attrs-definitions==16*rom::metatile_counts[w],"bad FC metatile table span");
        const auto* data=image.at(6,entry,w?8:6);
        z.start={data[1]+256*data[2],data[5],data[4]+hud_height};
        z.variant_item=byte(image,7,0xc33e + w);
        z.entry_sector=byte(image,6,doors);
        if(w) {
            const int chant=word(image,7,0xe73c+2*w);
            while(byte(image,7,chant+z.chant_size)!=0xff) {
                require(z.chant_size<z.chant.size(),"oversized FC summon chant");
                z.chant[z.chant_size]=byte(image,7,chant+z.chant_size);
                ++z.chant_size;
            }
            z.arena_lobby={256+data[6],z.height,data[7]+hud_height}; // $E5FC–$E613
            z.return_to_castle={word(image,7,0xd7a6+2*w),byte(image,7,0xd7b3+2*w),
                                byte(image,7,0xd7b2+2*w)+hud_height};
        }
        const int count=z.width*z.height+(w?(w==5?5:3):0);
        for(int variant=0;variant<4;++variant) {
            const int at=variant?word(image,7,0xc344+6*w+2*(variant-1)):index+2;
            const auto* start=image.at(6,at,count);
            z.matrices[variant].assign(start,start+count);
            for(Byte p:z.matrices[variant])if(p!=empty_page&&!z.pages[p])decode_page(z,image,p,layout,definitions,attrs,limits,overlays);
        }
        const auto pattern=w?rom::graphics_set(image,w):castle;
        for(int i=0;i<256;++i) {
            const auto& set=pattern.present[i]?pattern:castle;
            if(set.present[i])z.patterns[i]=rom::tile_pixels(set.planar.data()+i*16);
        }
        int slot=0;
        for(;slot<24;++slot) {
            const Byte page=byte(image,6,doors+slot);
            if(page==empty_page)break;
            const int at=word(image,7,0xfb5c+2*w)+slot*5;
            Service service{page,at};
            std::copy_n(image.at(3,at,5),5,service.parameters.begin());
            if(service.parameters[0]==7) {
                const int selector=service.parameters[4];
                const int second=byte(image,7,0xfba2 + selector);
                for(unsigned hero=0;hero<2;++hero) {
                    const int encoded=word(image,7,0xfb8f+2*(hero?second:selector));
                    int bcd=0;
                    for(int shift=12;shift>=0;shift-=4) {
                        const int digit=(encoded>>shift)&15;
                        require(digit<10,"invalid FC service price");bcd=10*bcd+digit;
                    }
                    service.prices[hero]=(10000-bcd)%10000;
                }
            }
            z.services.push_back(service);
        }
        require(slot<24,"unterminated FC door list");
        const int objects=word(image,6,0x8e30+2*w);
        for(int row=0;row<z.height+(w!=0);++row) {
            const int at=word(image,6,objects+2*row);
            int i=0;
            for(;i<256;++i) {
                const int addr=at+4*i;
                if((w==1&&row==z.height&&addr==word(image,6,0x8e34))||byte(image,6,addr)==0xff)break;
                const auto* p=image.at(6,addr,4);
                const int id=p[2]&127, x=p[0]*16;
                require(x<z.width*page_width,"FC object outside region width");
                const auto contact=byte(image,7,0xe902+id);
                z.objects.push_back({{x,row,p[1]},addr,id,p[2]&128,p[3],byte(image,6,0x8f3a+id),
                                     contact>=128?contact-256:contact});
            }
            require(i<256,"unterminated FC object row");
        }
        for(int row=0;row<z.height+(w!=0);++row) {
            const auto* p=image.at(6,color+row*5,3);
            z.row_palettes.push_back({2,p[0],p[1],p[2]});
            const bool animated=row<z.height&&byte(image,7,0xcef4+byte(image,7,0xceee + w)+row);
            z.animated_rows.push_back(animated);
            for(auto id:z.row_palettes.back())palette_entry(id);
        }
        std::copy_n(image.at(7,0xcf29+2*w,2),2,z.animated_palettes.begin());
        for(auto id:z.animated_palettes)palette_entry(id);
    }
    std::copy_n(image.at(7,0xcf35,12),12,output.castle_torches.begin());
    for(int id:output.castle_torches)palette_entry(id);
    output.arena_palette={2,byte(image,7,0xce3a),byte(image,7,0xce3f),byte(image,7,0xce44)};
    for(auto id:output.arena_palette)palette_entry(id);
    return output;
}
AreaPixels Map::background(int world,unsigned variant,int row,int camera,unsigned tick,const TerrainEdits& edits) const {
    AreaPixels out;
    out.fill(0x0f);
    if(world<0||world>=int(regions.size()))return out;
    const auto& z=regions[world];
    if(row<0||row>=int(z.row_palettes.size())||camera<0||camera>=z.width*page_width)return out;
    auto colors=z.row_palettes[row];
    if(z.animated_rows[row])colors[3]=z.animated_palettes[(tick>>4)&1];
    if((variant&1)&&row==z.height)colors=arena_palette;
    if(world==0) {
        // Indexing $CF35: floor bands 0–2, 3–5, 6–8, four phases each.
        colors[2]=castle_torches[std::min(2,row/3)*4+((tick>>3)&3)];
    }
    const int first=camera/page_width;
    for(int col=first;col<=first+1;++col) {
        const auto id=z.page_id(variant,row,col);
        const auto* page=z.pages[id].get();
        if(!page)continue;
        // Resolve edits once per page, not once per pixel.
        auto tiles=page->tiles;
        for(const auto& e:edits)if(e.col==col&&e.page==id&&e.phase<4)if(const auto* q=find_cover(*page,e.index)) {
            const int tx=(e.index%16)*2,ty=(e.index/16)*2;
            for(int k=0;k<4;++k)tiles[(ty+k/2)*32+tx+k%2]=q->phases[e.phase].tiles[k];
        }
        const int dx=col*page_width-camera;
        for(int y=0;y<page_height;++y)for(int x=std::max(-dx,0);x<std::min(page_width,page_width-dx);++x) {
            const auto t=tiles[(y/8)*32+x/8];
            const auto color=z.patterns[t.pattern][(y%8)*8+x%8];
            out[y*page_width+dx+x]=palettes[colors[t.palette]][color];
        }
    }
    return out;
}
} // namespace galious::fc
