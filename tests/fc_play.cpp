#include "fc_game.hpp"
#include "rom_import.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

using namespace galious;
using namespace galious::fc;
namespace {
void expect(bool value,const char* what) {if(!value)throw std::runtime_error(what);}
struct Scratch {
    std::filesystem::path dir;
    Scratch() {
        auto name=(std::filesystem::temp_directory_path()/"galious-native.XXXXXX").string();
        if(!mkdtemp(name.data()))throw std::runtime_error("could not make private test directory");
        dir=name;
    }
    ~Scratch() {std::error_code ec;std::filesystem::remove_all(dir,ec);}
};
std::unique_ptr<Map> fixture() {
    auto m=std::make_unique<Map>();
    for(int w=0;w<6;++w) {
        auto& z=m->regions[w];
        z.width=5;z.height=2;z.start={128,0,80};z.entry_sector=0xff;z.variant_item=16;
        if(w) {z.arena_lobby={320,2,80};z.return_to_castle={128,0,80};}
        for(int id=0;id<5;++id) {
            auto p=std::make_unique<Page>();
            p->collision.fill(0x28);
            for(int y:{2,5,8,11})std::fill_n(p->collision.begin()+y*16,16,0xe8);
            z.pages[id]=std::move(p);
        }
        auto basic=rom::Bytes{0,1,1,1,1,2,1,1,1,1};
        if(w) {
            basic.insert(basic.end(),{255,3,4});
            if(w==5)basic.insert(basic.end(),{255,4});
        }
        z.matrices.fill(basic);
        z.row_palettes.resize(w?3:2);
        z.animated_rows.resize(w?3:2);
    }
    return m;
}
void ticks(const Map& m,Run& s,int count,uint8_t bits=0) {for(int i=0;i<count;++i)fc::step(m,s,bits);}
void start(const Map& m,Run& s) {
    ticks(m,s,1,Start);ticks(m,s,28);
    expect(s.mode==Mode::Castle&&s.here==(Location{0,m.regions[0].start}),"native cold start");
}
void door_tile(Region& z,int page,int x=8,int y=0) {
    z.pages[page]->collision[y*16+x-1]=z.pages[page]->collision[y*16+x]=0x20;
}
void ladder_test(Map& m) {
    auto& z=m.regions[0];
    z.start={136,1,80};
    auto& down=z.pages[2]->collision;
    down[8]=down[16+8]=down[48+8]=down[64+8]=8;
    Run s;
    start(m,s);
    ticks(m,s,3,Down);
    expect(s.climbing&&s.here.at.y==97,"ladder initial $11 downward offset");
    ticks(m,s,32,Down);
    expect(s.here.at.y==128&&!s.climbing,"ladder lower platform exit");
    s=Run{};start(m,s);
    ticks(m,s,39,Up);
    expect(s.here.at==(Anchor{136,0,224}),"ladder upward row cut and wrap");
}
void doors_test(Map& m) {
    auto& z=m.regions[0];
    z.services={{2,0x8000,{8,0,0,0,0}}, {0,0x8005,{0x14,0,0,0,0}}};
    door_tile(z,0);
    Run s;
    start(m,s);
    ticks(m,s,1,Down);
    expect(s.mode==Mode::Castle&&s.notice=="GREAT KEY REQUIRED","lock without exact inventory bit");
    s.gain(0x21);ticks(m,s,1);ticks(m,s,1,Down);
    expect(s.mode==Mode::Travel&&s.target.world==1,"world slot with Great Key");
    ticks(m,s,transition_ticks);
    expect(s.here==(Location{1,m.regions[1].start}),"door enters decoded world anchor");
    auto& w=m.regions[1];w.services={{0,0x800a,{0x14,0,0,0,0}}};door_tile(w,0);
    ticks(m,s,1,Down);ticks(m,s,transition_ticks);
    expect(s.here==(Location{0,w.return_to_castle}),"door returns to decoded castle anchor");
}
void actors_test(Map& m) {
    auto& z=m.regions[0];
    z.objects={{{144,0,80},0x8000,2,128,0x19,1,0},{{152,0,80},0x8004,0x11,0,0,2,-4},
               {{144,1,80},0x8008,0x18,0,0,1,-2},{{600,0,80},0x800c,0x18,0,0,1,-4}};
    Run s;start(m,s);
    expect(s.actors.size()==2&&s.actors[1].hp==2,"visible native record roster, source HP");
    ticks(m,s,1,Attack);
    expect(s.actors[0].open&&s.actors[1].hp==2,"sword hit opens exact chest record");
    ticks(m,s,8,Right);
    expect(s.has(0x19),"chest argument collected within contact range");
    ticks(m,s,350,Right);
    expect(s.actors.size()==1&&s.actors[0].record==3,"actor scroll cull and reactivation window");
    ticks(m,s,350,Left);
    expect(s.actors.size()==1&&s.actors[0].record==1,"picked chest persists across scroll");
}
void arena_test(Map& m) {
    auto& z=m.regions[1];
    door_tile(z,0);
    z.services={{0,0x8000,{0x1a,0,0,0,0}}};
    z.chant[0]=0x80;z.chant[1]=0x40;z.chant_size=2;
    z.objects={{{544,2,80},0x8000,0x2f,0,0,1,-4}};
    Run s;
    s.mode=Mode::Castle;s.here={1,z.start};
    ticks(m,s,1,Down);ticks(m,s,transition_ticks);
    expect(s.here==(Location{1,z.arena_lobby})&&!s.arena,"appended lobby from service");
    ticks(m,s,1,Attack);ticks(m,s,1,Jump);ticks(m,s,1,Attack);
    expect(s.mode==Mode::Travel&&s.arena&&s.boss_intro==192,"decoded summon chant / reject wrong start");
    ticks(m,s,transition_ticks+191);
    expect(s.actors.empty()&&s.boss_intro==1,"native Boss held during intro");
    ticks(m,s,1,Attack);
    expect(s.reward==boss_reward_ticks&&!s.key_visible,"Boss defeat starts reward delay");
    ticks(m,s,boss_reward_ticks);
    expect(s.key_visible&&!s.has(great_key(1)),"Boss key after exact countdown");
    ticks(m,s,128,Right);
    expect(s.has(great_key(1)),"Boss key physically picked up");

    auto& five=m.regions[5];
    five.objects={{{1152,2,80},0x8000,0x0f,0,0,1,0}};
    Run rescue;
    rescue.mode=Mode::Castle;rescue.here={5,{1152,2,80}};rescue.camera=five.centered_camera(1152);
    ticks(m,rescue,1);expect(rescue.mode!=Mode::Ending,"rescue final key required");
    rescue.gain(great_key(5));ticks(m,rescue,1);
    expect(rescue.mode==Mode::Ending,"native rescue object drives ending");
}
void saves_test(Map& m) {
    Run s;start(m,s);
    ticks(m,s,180,Right);s.gain(0x21);s.gain(0x47);s.coins=14;
    Scratch tmp;
    const auto f=tmp.dir/"checkpoint.fc1";
    expect(fc::can_save(s),"native checkpoint can be written");
    fc::write_save(f,fc::checkpoint(s));
    const auto data=fc::read_save(f);
    Run restored;
    expect(data&&fc::restore(m,restored,*data)&&restored.here==s.here&&restored.inventory==s.inventory&&restored.coins==14,
           "wire checkpoint round trip on native page and inventory");
    auto invalid=*data;invalid.location.world=6;
    expect(!fc::restore(m,restored,invalid)&&restored.here==s.here,"invalid location cannot change running session");
    rom::write_private(f,{10,20,30});
    expect(!fc::read_save(f),"truncated native checkpoint rejected");
}
void cache_test(Map& m) {
    auto data=pack_map(m);
    expect(pack_map(*unpack_map(data))==data,"map serialization round trip");
    data.pop_back();
    bool rejected=false;
    try {unpack_map(data);}catch(const std::runtime_error&) {rejected=true;}
    expect(rejected,"map decoder rejected truncated payload");
}
void opening(const std::filesystem::path& path) {
    Scratch tmp;
    const auto imported=rom::import_media(tmp.dir,path);
    const auto cached=rom::load_media(tmp.dir);
    expect(imported.map&&cached.map&&cached.art&&cached.sound,"source-less native cache load");
    expect(pack_map(*imported.map)==pack_map(*cached.map),"media cache round trip with pinned map");
    const auto& m=*cached.map;
    int nonempty=0;
    for(const auto& z:m.regions)nonempty+=std::count_if(z.matrices[0].begin(),z.matrices[0].begin()+z.width*z.height,[](auto id){return id!=empty_page;});
    expect(nonempty==266,"mapped pages in base matrices");
    const auto& castle=m.regions[0];
    expect(castle.services.at(2).page==0x2e&&castle.services.at(5).page==0x28,"W2/W5 use pinned FC door selectors");
    auto& start_at=castle.start;
    expect(start_at==(Anchor{1408,4,80})&&castle.page_id(0,start_at.row,start_at.x/256)==0x12,"opening native page ID");
    Run a,b;
    const auto add=[&](int count,uint8_t bits) {
        for(int i=0;i<count;++i) {
            fc::step(*imported.map,a,bits);fc::step(*cached.map,b,bits);
            expect(a.fields()==b.fields(),"native opening input diverged per tick");
        }
    };
    add(1,Start);add(28,0);
    expect(a.here==(Location{0,start_at})&&a.camera==1280,"new game camera on $12");
    expect(std::any_of(a.actors.begin(),a.actors.end(),[&](const Actor& actor){return castle.objects[actor.record].address==0x9254;}),
           "opening chest is the exact $9254 record");
    add(101,Left);add(1,Attack);add(15,0);
    expect(a.has(0x3a),"opening chest pickup");
    add(27,Left);
    expect(a.here.at.x==1280&&a.camera==1152,"pixel before $12/$11 seam");
    add(1,Left);
    expect(a.here.at.x==1279&&a.camera==1151&&a.mode==Mode::Castle&&a.here.at.row==4,"$12 to $11 one pixel without travel");
    add(1,Right);
    expect(a.here.at.x==1280&&a.camera==1152&&a.mode==Mode::Castle,"$11 to $12 one pixel without travel");
    add(136,Right);add(39,Up);
    expect(a.here.at==(Anchor{1416,3,224}),"pinned top ladder crosses to row 3");
    add(1,0);add(1,Start);add(menu_ticks,0);add(1,Right);add(1,Jump);add(switch_ticks,0);
    expect(a.hero==Hero::Aphrodite&&a.mode==Mode::Castle,"swap hero on native layout");
    std::cout<<"native opening: "<<a.tick<<" ticks across two independently loaded maps; chest, bidirectional seam, ladder, hero swap\n";
}
}
int main(int argc,char** argv) {
    try {
        if(argc==3&&std::string_view(argv[1])=="opening") {opening(argv[2]);return 0;}
        expect(argc==2,"usage: galious_fc_play_test [ladder|doors|actors|arena|save|cache|opening ROM]");
        auto m=fixture();const std::string_view name=argv[1];
        if(name=="ladder")ladder_test(*m);
        else if(name=="doors")doors_test(*m);
        else if(name=="actors")actors_test(*m);
        else if(name=="arena")arena_test(*m);
        else if(name=="save")saves_test(*m);
        else if(name=="cache")cache_test(*m);
        else throw std::runtime_error("unknown test");
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
