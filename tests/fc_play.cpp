#include "fc_game.hpp"
#include "rom_import.hpp"
#include "fc_release_prefix.hpp"
#include "fc_route_replay.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <fstream>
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
    expect(s.mode==Mode::Castle,"adjacent bit must not unlock the world slot");
    s.gain(0x22);ticks(m,s,1);ticks(m,s,1,Down);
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
    z.objects={{{604,2,80},0x8000,0x2f,0,0,1,-4}};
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
    ticks(m,s,64,Right);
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
    expect(data->subweapon==0,"old checkpoint selection byte stays zero by default");
    s.gain(fc::balloon_item);s.gain(fc::mine_item);s.subweapon=fc::mine_item;
    fc::write_save(f,fc::checkpoint(s));
    const auto equipped=fc::read_save(f);
    expect(equipped&&fc::restore(m,restored,*equipped)&&restored.subweapon==fc::mine_item,
           "native checkpoint keeps selected owned tool");
    auto corrupt=*data;corrupt.subweapon=fc::mine_item;
    expect(!fc::restore(m,restored,corrupt),"invalid checkpoint cannot equip an unowned tool");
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
void release_prefix(const std::filesystem::path& path) {
    using namespace fc_release_prefix;
    Scratch first,second;
    const auto a_media=rom::import_media(first.dir,path);
    const auto b_media=rom::load_media(first.dir);
    expect(a_media.map&&b_media.map,"prefix needs real cached [f1] map");
    const auto& m=*a_media.map;
    Run a,b;
    int blocked=0,deaths=0;
    uint32_t death_tick=0;
    auto add=[&](int count,uint8_t mask) {
        while(count--) {
            const auto before=a.here;
            fc::step(m,a,mask);fc::step(*b_media.map,b,mask);
            expect(a.fields()==b.fields(),"cold/import vs cache prefix diverged per tick");
            if((mask&(Left|Right))&&a.mode==Mode::Castle&&a.here==before)++blocked;
            if(a.mode==Mode::Dead&&a.event==Event::Defeat) {++deaths;death_tick=a.tick;}
        }
    };
    const auto play=[&](const auto& route){for(const auto& h:route)add(h.ticks,h.buttons);};
    play(opening_chest);
    expect(a.has(0x3a),"natural opening pickup");
    play(first_key);
    expect(a.has(great_key(0))&&a.hp==(std::array<int,2>{16,16}),"native first Great Key and vitality effect");
    play(world_one_entry);
    for(int i=0;i<hop_cycles;++i){add(12,Right);add(4,Right|Jump);}
    play(entry_finish);
    expect(a.here==(Location{1,m.regions[1].start})&&fc::can_save(a),"first Great Key opens W1 from new game");
    const auto a_path=first.dir/"checkpoint.fc1",b_path=second.dir/"checkpoint.fc1";
    const auto read_bytes=[](const auto& file){
        std::ifstream in(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    fc::write_save(a_path,fc::checkpoint(a));fc::write_save(b_path,fc::checkpoint(b));
    const auto save_bytes=read_bytes(a_path);
    expect(!save_bytes.empty()&&save_bytes==read_bytes(b_path),"deterministic on-disk checkpoint bytes");
    play(world_one_contact);
    add(4000,0);
    expect(deaths==1&&a.mode==Mode::Dead&&a.hp[0]==0,"real W1 contact eventually kills Popolon");
    add(1,Start);
    expect(a.mode==Mode::Title,"normal continue path returns to title");
    const auto x=fc::read_save(a_path), y=fc::read_save(b_path);
    expect(x&&y,"cold checkpoint wire read");
    expect(fc::restore(m,a,*x)&&fc::restore(*b_media.map,b,*y),"cold checkpoint restore");
    expect(a.fields()==b.fields()&&a.here==(Location{1,m.regions[1].start})&&read_bytes(a_path)==save_bytes,
           "same resumed anchor/state and checkpoint not rewritten on load");
    add(1,0);add(1,Start);add(menu_ticks,0);add(1,Right);add(1,Jump);add(switch_ticks,0);
    expect(a.hero==Hero::Aphrodite&&a.mode==Mode::Castle&&a.has(great_key(0)),"after retry change hero with original key intact");
    add(100,Left);
    const auto boundary=a.here;
    add(10,Left);
    expect(a.here==boundary&&a.mode==Mode::Castle&&blocked>=10,"left geometry blocks held horizontal input");
    std::cout<<"native prefix: "<<a.tick<<" ticks equal, W1 entered, two initial chests, death at "<<death_tick
             <<", checkpoint/retry, hero swap, "<<blocked<<" stationary horizontal input ticks; no Boss or ending\n";
}
void native_stage_probes(const std::filesystem::path& path) {
    const auto m=decode(rom::read_image(path));
    const auto& z=m.regions[5];
    expect(z.services[4].page==0x25&&z.services[5].page==0x27,"native W5 door selectors");
    // Staged at the genuine decoded door, not an end-to-end replay.
    const Anchor gate{304,z.height,80};
    Run r;r.mode=Mode::Castle;r.here={5,gate};r.lobby_return={5,z.start};
    r.camera=z.centered_camera(r.here.at.x);
    expect(z.door_at(layout_variant(m,r),r.here.at)==&z.services[4],"pre-key lobby geometry");
    ticks(m,r,1,Down);ticks(m,r,transition_ticks);
    expect(r.here==(Location{5,z.start}),"pre-key W5 door exits lobby instead of no-op");
    r.here={5,gate};r.lobby_return={5,z.start};r.gain(great_key(5));
    expect(z.door_at(layout_variant(m,r),r.here.at)==&z.services[5],"key switches to final door");
    const auto expected_y=r.here.at.y;
    ticks(m,r,1,Down);ticks(m,r,transition_ticks);
    expect(r.here==(Location{5,{1152,z.height,expected_y}})&&r.camera==1024&&is_rescue(m,r),
           "final door sends the player to the real rescue page and retains y");
    expect(z.page_id(layout_variant(m,r),r.here.at.row,4)==0x2c,"native rescue sector ID");
    const auto o=std::find_if(z.objects.begin(),z.objects.end(),[](const auto& o){return o.id==0x0f;});
    expect(o!=z.objects.end()&&o->address==0x9c39&&o->at==(Anchor{1136,z.height,223})&&r.mode!=Mode::Ending,
           "rescue object is decoded below the entrance; no coordinate bypass");
    const Anchor wall{1152,z.height,90};
    const auto* cover=z.cover_at(layout_variant(m,r),wall);
    expect(cover&&cover->phases[0].collision==0xe8&&cover->phases[1].collision==0xf8&&
           cover->phases[2].collision==0xf8&&cover->phases[3].collision==0xf8,"four W5 collision phases against ROM trace");
    const TerrainEdits revealed{{4,cover->index,0x2c,0}};
    expect(z.collision_at(layout_variant(m,r),wall,revealed)==0xe8&&z.collision_at(layout_variant(m,r),wall)==0xf8,
           "a destroyed cover reveals solid ROM base; shared map remains unmodified");
    const auto bg=m.background(5,layout_variant(m,r),z.height,1024,0),
        edit=m.background(5,layout_variant(m,r),z.height,1024,0,revealed);
    int changed=0;
    for(int i=0;i<int(bg.size());++i)if(bg[i]!=edit[i]) {
        expect(i/width>=32&&i/width<48&&i%width>=128&&i%width<144,"dynamic background confined to the one quadrant");
        ++changed;
    }
    expect(changed,"dynamic renderer uses the edited graphic");
    // Use input to alter one genuinely breakable quadrant at the rescue
    // entrance. The equipment bit belongs to this isolated test setup.
    const Anchor clearable{1199,z.height,70};
    const auto* q=z.cover_at(layout_variant(m,r),clearable);
    expect(q&&q->phases[0].collision==0x28,"clearable rescue quadrant");
    ticks(m,r,23,Right);
    expect(r.here.at.x==1175,"approach the right edge of W5 $2C entrance");
    ticks(m,r,1,Attack);ticks(m,r,15);
    expect(r.terrain.empty(),"default sword does not break the cover");
    r.gain(1);
    for(int phase:{2,3,0}) {
        ticks(m,r,1,Attack);ticks(m,r,15);
        expect(r.terrain.size()==1&&r.terrain[0]==(TerrainEdit{4,q->index,0x2c,static_cast<rom::Byte>(phase)}),
               "powered sword advances one cover phase per pulse");
    }
    expect(z.collision_at(layout_variant(m,r),clearable,r.terrain)==0x28&&
           z.collision_at(layout_variant(m,r),clearable)==0xf8,"powered sword opens the local strip without mutating decoded page");
    std::cout<<"native staged W5: pre-/post-key doors, decoded rescue entrance and four collision phases; not a rescue playthrough\n";
}
void native_balloon(const std::filesystem::path& path) {
    const auto m=decode(rom::read_image(path));
    const auto& castle=m.regions[0];
    constexpr Anchor launch{2384,3,224}, first{2392,3,184}, second{2392,3,168};
    Run r;
    r.mode=Mode::Castle;r.here={0,launch};r.camera=castle.centered_camera(launch.x);
    const auto tile=[&](Anchor a){return castle.collision_at(layout_variant(m,r),a,r.terrain);};
    expect(castle.page_id(0,3,9)==0x0f&&(tile(first)&0x10)&&(tile(second)&0x10),"real castle $0F cover");
    // Test prerequisites staged on real geometry; not a campaign input tape.
    r.arrows=2;
    ticks(m,r,1,Shoot);
    expect(r.arrows==2&&r.tools[0].kind==ToolShot::None,"cannot fire an unowned tool");
    r.gain(balloon_item);
    ticks(m,r,1);
    ticks(m,r,1,Up|Attack);
    expect(r.arrows==1&&!r.swing&&r.tools[0]==(ToolProjectile{ToolShot::Balloon,2387,200*256,0,0}),
        "B7:$F004/B7:$F09C consumes ammo and places balloon");
    constexpr int fractions[]{254,250,244,236,226,214};
    for(int i=0;i<6;++i) {
        ticks(m,r,1,Up|Attack);
        expect(r.arrows==1&&r.tools[0].y256==199*256+fractions[i],"original B7:$F19B fixed-point samples (held attack does not refire)");
    }
    ticks(m,r,254);
    expect(!(tile(first)&0x80)&&(tile(second)&0x80),"blast opens first solid overlay without changing the next floor");
    ticks(m,r,1,Shoot);ticks(m,r,260);
    expect(r.arrows==0&&!(tile(second)&0x80),"second shot traverses altered collision and opens next layer");
    std::cout<<"native castle $0F: two ammo, six original ballistic samples, two exposed collision layers\n";
}
void native_campaign(const std::filesystem::path& path,const std::filesystem::path& tape) {
    Scratch tmp;
    const auto cold=rom::import_media(tmp.dir,path),cached=rom::load_media(tmp.dir);
    expect(cold.map&&cached.map,"complete campaign requires independently loaded native maps");
    const auto run=route::verify(*cold.map,*cached.map,route::read(tape),tmp.dir);
    route::print_report(run);
    expect(route::complete(run),"native campaign must play all five fights, use the final door, and rescue from a new game");
    expect(run.recoils&&run.mines>=10,"native campaign exercises the castle water ledge, floor Mine, and rescue Mines");
    expect(run.run.has(0x3a),"native campaign must visit first chest");
}

void native_rescue_path(const std::filesystem::path& path,const std::filesystem::path& tape) {
    Scratch tmp;
    const auto cold=rom::import_media(tmp.dir,path),cached=rom::load_media(tmp.dir);
    expect(cold.map&&cached.map,"staged rescue needs independent native maps");
    const auto& a=*cold.map;
    const auto& b=*cached.map;
    Run x;
    // Start at the decoded $FC75 arrival point, with requirements staged.
    // This is deliberately not a test of arriving from a new game.
    x.mode=Mode::Castle;x.here={5,{1152,a.regions[5].height,80}};x.target=x.here;x.camera=4*page_width;
    x.hp={34,34};x.gain(1);x.gain(great_key(5));x.gain(mine_item);x.subweapon=mine_item;x.arrows=9;
    Run y=x;
    unsigned rescued=0;
    for(auto op:route::read(tape)) {
        expect(op<256,"staged rescue uses only real input masks");
        fc::step(a,x,static_cast<uint8_t>(op));fc::step(b,y,static_cast<uint8_t>(op));
        expect(x.fields()==y.fields(),"staged rescue diverged on the cached map");
        if(x.mode==Mode::Ending&&x.event==Event::Chime)rescued=x.tick;
    }
    expect(x.tick==5373&&x.mode==Mode::Ending&&x.here.at==(Anchor{1148,a.regions[5].height,224})&&x.arrows==0&&rescued,
           "$2C right shaft consumes nine mines before actual rescue contact and ending");
    std::cout<<"staged native $2C: "<<x.tick<<" equal ticks, rescue contact at "<<rescued<<"; nine mines\n";
}
void native_mine(const std::filesystem::path& path) {
    const auto m=decode(rom::read_image(path));
    const auto& z=m.regions[5];
    Run s;
    s.mode=Mode::Castle;s.here={5,{1232,z.height,80}};s.camera=4*page_width;
    s.gain(great_key(5));s.gain(mine_item);s.subweapon=mine_item;s.arrows=1;
    const auto tile=[&] {return z.collision_at(layout_variant(m,s),{1240,z.height,88},s.terrain);};
    expect(is_rescue(m,s)&&(tile()&0x10),"native $2C floor is a breakable cover");
    ticks(m,s,1);ticks(m,s,1,Shoot);
    expect(s.arrows==0&&s.tools[0]==(ToolProjectile{ToolShot::Mine,1235,76*256,0,0}),
           "B7:$F084/F0F7: grounded Mine consumes one ammo and spawns just below hero");
    ticks(m,s,255);
    expect(s.tools[0].kind==ToolShot::Mine&&s.tools[0].age==255,"B7:$F33B fuse has not wrapped");
    ticks(m,s,1);
    expect(s.tools[0].kind==ToolShot::Blast&&s.tools[0].age==0,"fuse wraps after 256 updates");
    ticks(m,s,128);
    expect(s.tools[0].kind==ToolShot::None&&!(tile()&0x80),"blast cuts a real $2C floor cover");
    std::cout<<"staged native $2C: Mine fuse, blast and floor collision\n";
}
void native_two_worlds(const std::filesystem::path& path,const std::filesystem::path& tape) {
    Scratch tmp;
    const auto a=rom::import_media(tmp.dir,path);
    const auto b=rom::load_media(tmp.dir);
    expect(a.map&&b.map,"native replay needs independent maps");
    const auto r=route::verify(*a.map,*b.map,route::read(tape),tmp.dir);
    expect(r.run.tick==28524&&r.run.mode==Mode::Castle&&r.run.here==(Location{0,{384,3,80}}),"prefix stops at native W2 castle return");
    expect(r.gained[0]&&r.returned[1]&&r.returned[2]&&r.defeats[1]&&r.defeats[2]&&r.gained[1]&&r.gained[2],
           "W1 and W2 entered, beaten, rewards collected, then returned to castle");
    expect(r.run.has(1)&&r.changes>=3&&r.retries==1&&r.saves==1&&r.loads==1&&r.deaths==1&&r.blocked&&r.terrain_hits,
           "sword purchase, overlays, wall, hero swaps, death and disk continue all replay");
    expect(!route::complete(r),"two-world tape must never satisfy the five-world gate");
    route::print_report(r);
}
void native_w3_mine(const std::filesystem::path& path,const std::filesystem::path& tape) {
    Scratch tmp;
    const auto a=rom::import_media(tmp.dir,path);
    const auto b=rom::load_media(tmp.dir);
    expect(a.map&&b.map,"native replay needs independent maps");
    const auto r=route::verify(*a.map,*b.map,route::read(tape),tmp.dir);
    expect(r.run.tick==64148&&r.run.mode==Mode::Castle&&r.run.here==(Location{3,{1150,8,128}}),
           "prefix reaches native W3 Mine and returns to the entry strip");
    expect(r.returned[1]&&r.returned[2]&&r.entered[3]==60024&&r.gained[1]&&r.gained[2]&&r.retries==1,
           "both prior worlds and the freeze-to-W3 route replay from new game");
    expect(r.balloons==4&&r.mines==0&&r.mine_pickup_tick==63439&&r.ammo_purchases==1&&
           r.run.has(balloon_item)&&r.run.has(mine_item)&&r.run.subweapon==mine_item&&r.run.arrows==26,
           "buy ammo and Balloon, open the real W3 route, collect the Mine chest");
    expect(!route::complete(r),"W3 Mine prefix is not a completed campaign");
    route::print_report(r);
}
void native_lift(const std::filesystem::path& path) {
    Scratch tmp;
    const auto cold=rom::import_media(tmp.dir,path);
    const auto restored=rom::load_media(tmp.dir);
    expect(cold.map&&restored.map,"native lift requires cold and cached maps");
    const auto& a=*cold.map;
    const auto& b=*restored.map;
    const auto& z=a.regions[0];
    expect(a.lift_records.size()==10&&z.lift_slots.at(2)==(std::array<rom::Byte,2>{1,2}),
           "B6:$9000/$905C records and camera slots");
    Run x,y;
    x.mode=Mode::Castle;x.here={0,{640,4,131}};x.camera=2*page_width;
    y=x;
    for(int i=0;i<=16;++i) {
        fc::step(a,x,0);fc::step(b,y,0);
        expect(x.fields()==y.fields(),"lift trajectory changed in the cached map");
        expect(x.lifts[0].at==(Anchor{640,4,136+i})&&x.lifts[1].at==(Anchor{560+i,6,184}),
               "B5:$8EFF 16-tick lift trace");
        expect(x.here.at==(Anchor{640,4,131+i})&&x.grounded&&!can_save(x),"rider stays attached; no unstable checkpoint");
    }
    ticks(a,x,1,Jump);
    expect(x.jump_frame>=0,"jump releases lift contact");
    ticks(a,x,5,Jump);
    expect(x.here.at.y<x.lifts[0].at.y-lift_foot_offset,"feet leave lift surface under normal jump input");
    std::cout<<"native castle lifts: two ROM records move 16 px, rider snaps and can jump, cold/cache trajectories match\n";
}
void native_special_gate(const std::filesystem::path& path) {
    const auto m=decode(rom::read_image(path));
    const auto& z=m.regions[2];
    const Anchor wall{2031,1,160};
    expect(z.collision_at(0,wall)==0xe2,"W2 entrance-side barrier is an actual $E2 quadrant");
    Run a;
    a.here={2,{2038,1,176}};a.mode=Mode::Castle;a.grounded=true;
    a.camera=z.centered_camera(a.here.at.x);
    ticks(m,a,128,Left);
    expect(a.here.at.x==2038&&!a.gate_ticks,"Popolon without $0E cannot cross W2 gate");
    a.hero=Hero::Aphrodite;
    ticks(m,a,40,Left);ticks(m,a,1);ticks(m,a,59,Left);
    expect(a.here.at.x==2038&&a.gate_contact==59&&!a.gate_ticks,"release resets gate contact count");
    ticks(m,a,1,Left);
    expect(a.gate_ticks==64&&a.here.at.x==2038&&!can_save(a),"gate starts the original $40 countdown");
    ticks(m,a,16,Right);
    expect(a.here.at.x==2038,"first 16 gate frames are stationary");
    ticks(m,a,32,Right);
    expect(a.here.at.x==2006,"next 32 frames force left even when right is held");
    ticks(m,a,15,Right);
    expect(a.gate_ticks==1&&a.here.at.x==2006,"15 trailing ticks still override input");
    ticks(m,a,1,Right);
    expect(!a.gate_ticks&&a.here.at.x==2007&&can_save(a),"final tick releases requested input on other side");
    expect(z.collision_at(0,wall)==0xe2,"crossing never rewrites shared ROM-derived geometry");
    a.here.world=3;
    expect(!can_pass_gate(a,0xe2)&&!can_pass_gate(a,0xe1),"W3 Aphrodite requires $0D for E2 and cannot pass E1");
    a.gain(0x0d);
    expect(can_pass_gate(a,0xe2),"W3 gate recognizes its decoded item bit");
    std::cout<<"native W2 E2 barrier: restrictions, 60 holds, 16+32+16 forced crossing ticks\n";
}

void native_boss_entries(const std::filesystem::path& path) {
    const auto m=decode(rom::read_image(path));
    constexpr int seeds[]{0,20,140,160,140,128};
    for(int w=1;w<=5;++w) {
        const auto& z=m.regions[w];
        Run r;r.mode=Mode::Castle;r.here={w,z.arena_lobby};r.camera=z.centered_camera(r.here.at.x);
        r.lobby_return={w,z.start};
        for(int i=0;i<w;++i)r.gain(great_key(i));
        const int cap=vitality_capacity(r.inventory);
        r.hp={cap,cap};
        // A wrong first command must not activate the arena. Deliberately
        // test on the decoded level, but do not claim we reached it from Title.
        constexpr std::pair<uint8_t,uint8_t> keys[]{{0x80,Jump},{0x40,Attack},{0x10,Start},
                                                   {0x08,Up},{0x04,Down},{0x02,Left},{0x01,Right}};
        const uint8_t wrong=z.chant[0]!=0x40?Attack:Jump;
        ticks(m,r,1,wrong);
        expect(!r.arena&&!r.chant_index,"wrong chant input leaves real lobby inactive");
        for(int i=0;i<z.chant_size;++i) {
            uint8_t button=0;
            for(const auto [nes,port]:keys)if(z.chant[i]&nes)button|=port;
            ticks(m,r,1);ticks(m,r,1,button);
        }
        expect(r.mode==Mode::Travel&&r.arena&&r.boss_intro==192,"decoded chant enters appended arena");
        expect(r.target.at==(Anchor{512+r.here.at.x%256,z.height,r.here.at.y}),"arena switch only changes high X byte");
        ticks(m,r,transition_ticks+191);
        expect(r.boss_intro==1&&r.camera==512,"boss still in original-map intro");
        ticks(m,r,1);
        const auto actor=[&] {
            const auto it=std::find_if(r.actors.begin(),r.actors.end(),[&](const auto& a){return is_boss(w,z.objects[a.record].id);});
            expect(it!=r.actors.end(),"boss is loaded from real object stream");
            return *it;
        };
        const auto first=actor();
        const auto& object=z.objects[first.record];
        expect(r.boss_intro==0&&r.boss_age==1&&first.hp==seeds[w]&&object.at.row==z.height,"decoded Boss HP at activation");
        ticks(m,r,32);
        const auto later=actor();
        expect(later.age==33&&(later.x!=first.x||later.y!=first.y),"boss updates on actual map geometry");
        std::cout<<"staged native W"<<w<<" boss object "<<object.id<<" HP "<<first.hp
                 <<"; wrong chant, intro, and active motion\n";
        if(w==1) {
            uint32_t defeated=0,rewarded=0;
            for(int i=0;i<1600&&!r.has(great_key(w))&&r.mode==Mode::Castle;++i) {
                ticks(m,r,1,i%14==0?Attack:0);
                if(r.event==Event::Defeat)defeated=r.tick;
                if(r.event==Event::Chime&&r.key_visible)rewarded=r.tick;
            }
            expect(defeated&&rewarded-defeated==boss_reward_ticks&&r.has(great_key(w)),
                   "staged real W1 fight and physical Great Key pickup");
            ticks(m,r,transition_ticks);
            expect(r.here==(Location{w,z.start}),"staged W1 exit returns to saved outside position");
            std::cout<<"staged W1 defeated; reward after "<<rewarded-defeated<<" ticks, pickup and return\n";
        }
    }
}

}
int main(int argc,char** argv) {
    try {
        if(argc==4&&std::string_view(argv[1])=="native-campaign") {native_campaign(argv[2],argv[3]);return 0;}
        if(argc==4&&std::string_view(argv[1])=="rescue-path") {native_rescue_path(argv[2],argv[3]);return 0;}
        if(argc==4&&std::string_view(argv[1])=="w3-mine") {native_w3_mine(argv[2],argv[3]);return 0;}
        if(argc==4&&std::string_view(argv[1])=="two-worlds") {native_two_worlds(argv[2],argv[3]);return 0;}
        if(argc==3) {
            const std::string_view name=argv[1];
            if(name=="opening") {opening(argv[2]);return 0;}
            if(name=="release-prefix") {release_prefix(argv[2]);return 0;}
            if(name=="stage-probes") {native_stage_probes(argv[2]);return 0;}
            if(name=="lift") {native_lift(argv[2]);return 0;}
            if(name=="special-gate") {native_special_gate(argv[2]);return 0;}
            if(name=="mine") {native_mine(argv[2]);return 0;}
            if(name=="balloon") {native_balloon(argv[2]);return 0;}
            if(name=="boss-entries") {native_boss_entries(argv[2]);return 0;}
        }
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
