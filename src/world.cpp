#include "game.hpp"
#include <cstdlib>
#include <initializer_list>

namespace galious {
namespace {
using R=Room;
constexpr size_t idx(R r) {return static_cast<size_t>(r);}
using World=std::array<RoomSpec,idx(R::Count)>;
constexpr int floor_y=207, left=24, right=232;

World build_world() {
    World a{};
    auto& row=a[idx(R::E5)];
    row.label="E-5";
    row.blocks={{0,96,548,16},{578,96,190,16},{0,150,485,11},{470,163,298,12},
                {0,210,768,17},{0,112,14,98},{754,112,14,98},{90,123,64,7},{355,127,46,7}};
    row.hazards={{192,90,17,6}};
    row.loot={{CastleMap,302,96,0},{CastleKey,602,163,0}};
    row.exits={{Down,R::F6,676,163,56,floor_y,Lock::None},
               {Up,R::F5,713,163,712,96,Lock::None},{Down,R::F5,713,96,712,163,Lock::None},
               {Up,R::F4,666,96,188,floor_y,Lock::None},{Down,R::D6,123,96,195,floor_y,Lock::None}};
    a[idx(R::D5)].label="D-5";
    a[idx(R::F5)].label="F-5";
    a[idx(R::F4)].label="F-4";
    a[idx(R::F6)].label="F-6";
    a[idx(R::F7)].label="F-7";
    a[idx(R::D6)].label="D-6";
    a[idx(R::D7)].label="D-7";
    for (auto r : {R::F4,R::F6,R::F7,R::D6,R::D7}) {
        auto& spec=a[idx(r)];
        spec.blocks={{0,floor_y,256,33},{104,149,48,8}};
    }
    a[idx(R::F4)].exits={{Down,R::F5,188,floor_y,666,96,Lock::None}};
    a[idx(R::F4)].loot={{Arrow,110,floor_y,0}};
    a[idx(R::F6)].exits={{Up,R::F5,56,floor_y,674,163,Lock::None},
                        {Down,R::F7,200,floor_y,56,floor_y,Lock::None}};
    a[idx(R::F6)].loot={{Wing,110,floor_y,0}};
    a[idx(R::F6)].enemies={{EnemyKind::Slime,156,134,185,floor_y,1}};
    a[idx(R::F7)].exits={{Up,R::F6,56,floor_y,198,floor_y,Lock::None},
                        {Down,R::W1A5,200,floor_y,50,floor_y,Lock::Key}};
    a[idx(R::D6)].exits={{Up,R::D5,195,floor_y,123,96,Lock::None},
                       {Down,R::D7,224,floor_y,224,floor_y,Lock::None}};
    a[idx(R::D6)].inscription="ATHENA / UP TO SAVE"; a[idx(R::D6)].marker_x=120;
    a[idx(R::D7)].exits={{Up,R::D6,224,floor_y,224,floor_y,Lock::None}};
    a[idx(R::D7)].loot={{Ring,110,floor_y,0}};

    constexpr std::string_view labels[]{"D-1","E-1","F-1","C-2","D-2","F-2","G-2","B-3","C-3","E-3",
        "G-3","H-3","A-4","B-4","D-4","E-4","F-4","H-4","I-4","A-5","B-5","C-5","E-5","G-5",
        "H-5","I-5","B-6","C-6","D-6","E-6","F-6","G-6","H-6","C-7","D-7","E-7","F-7","G-7"};
    static_assert(sizeof labels/sizeof *labels==idx(R::CA4)-idx(R::W1D1));
    for(size_t i=idx(R::W1D1);i<idx(R::CA4);++i) {
        auto& s=a[i]; s.label=labels[i-idx(R::W1D1)];
        s.blocks={{0,floor_y,256,33}};
        switch(i%4) {
            case 0: s.blocks.insert(s.blocks.end(),{{76,146,36,7},{174,118,64,8}}); break;
            case 1: s.blocks.insert(s.blocks.end(),{{156,146,45,7},{28,111,60,8}}); break;
            case 2: s.blocks.insert(s.blocks.end(),{{64,153,38,8},{154,124,66,9},{18,97,37,7}}); break;
            case 3: s.blocks.insert(s.blocks.end(),{{88,160,70,8},{174,111,52,8}}); break;
        }
        if(i%3==0) s.enemies.push_back({EnemyKind::Bat,124,90,190,162,1});
        else s.enemies.push_back({EnemyKind::Slime,124,92,164,floor_y,1});
        if(i%6==1) s.enemies.push_back({EnemyKind::Bat,190,160,206,150,1});
    }
    auto link=[&](R from,R to,Button via,int x,int to_x,Lock lock=Lock::None){
        const Button back=via==Left?Right:via==Right?Left:via==Up?Down:Up;
        a[idx(from)].exits.push_back({via,to,x,floor_y,to_x,floor_y,lock});
        a[idx(to)].exits.push_back({back,from,to_x,floor_y,x,floor_y,Lock::None});
    };
    auto east=[&](R l,R r,Lock lock=Lock::None){link(l,r,Right,right,left,lock);};
    auto down=[&](R u,R d,int x=74,Lock lock=Lock::None){link(u,d,Down,x,x,lock);};
    east(R::W1D1,R::W1E1); east(R::W1E1,R::W1F1);
    east(R::W1C2,R::W1D2); east(R::W1F2,R::W1G2);
    east(R::W1B3,R::W1C3); east(R::W1G3,R::W1H3);
    east(R::W1A4,R::W1B4); east(R::W1D4,R::W1E4,Lock::Sword); east(R::W1E4,R::W1F4); east(R::W1H4,R::W1I4);
    east(R::W1A5,R::W1B5); east(R::W1B5,R::W1C5); east(R::W1G5,R::W1H5); east(R::W1H5,R::W1I5);
    east(R::W1B6,R::W1C6); east(R::W1C6,R::W1D6); east(R::W1D6,R::W1E6); east(R::W1E6,R::W1F6);
    east(R::W1F6,R::W1G6); east(R::W1G6,R::W1H6);
    east(R::W1C7,R::W1D7); east(R::W1D7,R::W1E7,Lock::Mine); east(R::W1F7,R::W1G7);
    down(R::W1D1,R::W1D2); down(R::W1F1,R::W1F2);
    down(R::W1C2,R::W1C3); down(R::W1G2,R::W1G3);
    down(R::W1B3,R::W1B4); down(R::W1E3,R::W1E4,74); down(R::W1H3,R::W1H4,178);
    down(R::W1A4,R::W1A5,156); down(R::W1B4,R::W1B5); down(R::W1E4,R::W1E5,182);
    down(R::W1H4,R::W1H5,178); down(R::W1I4,R::W1I5);
    down(R::W1B5,R::W1B6,152); down(R::W1C5,R::W1C6); down(R::W1E5,R::W1E6,182);
    down(R::W1G5,R::W1G6,78); down(R::W1H5,R::W1H6,178);
    down(R::W1C6,R::W1C7,184); down(R::W1D6,R::W1D7); down(R::W1D4,R::W1D6,83);
    down(R::W1F6,R::W1F7,184); down(R::W1G6,R::W1G7);
    a[idx(R::W1A5)].exits.push_back({Up,R::F7,50,floor_y,196,floor_y,Lock::None});
    a[idx(R::W1A5)].enemies.clear();
    auto loot=[&](R r,Item i,int x,int cost=0){a[idx(r)].loot.push_back({i,x,floor_y,cost});};
    loot(R::W1C3,ForestMap,121); loot(R::W1C6,MongolianSword,119,20); loot(R::W1D1,HolyWater,119);
    loot(R::W1E5,Rod,119); loot(R::W1G5,Shield,119,20); loot(R::W1I5,Mantle,119);
    loot(R::W1H6,Necklace,119,180); loot(R::W1E7,Wear,119); loot(R::W1E3,BossKey,168);
    a[idx(R::W1B6)].inscription="BOSS RITE / A A A B B B"; a[idx(R::W1B6)].marker_x=123;
    a[idx(R::W1D2)].inscription="WAIT BY THE WATER"; a[idx(R::W1D2)].marker_x=123;
    auto& water=a[idx(R::W1F2)];
    water.blocks={{0,floor_y,98,33},{158,floor_y,98,33},{98,225,60,15}};
    water.hazards={{98,217,60,8}};
    water.enemies.clear();
    auto& gate=a[idx(R::W1D4)];
    gate.breakable={155,164,15,43}; gate.enemies.clear();
    auto& boss=a[idx(R::W1E3)];
    boss.inscription="UP / INVOKE AT THE SEAL"; boss.marker_x=99;
    boss.enemies.clear(); boss.blocks={{0,floor_y,256,33}};
    // All geometry below is authored for the remake; labels index the FC guide.
    auto basic=[&](R r,std::string_view label,int pattern,EnemyKind kind) {
        auto& s=a[idx(r)];s.label=label;s.blocks={{0,floor_y,256,33}};
        switch(pattern%5) {
            case 0:s.blocks.insert(s.blocks.end(),{{40,161,64,8},{151,118,67,8}});break;
            case 1:s.blocks.insert(s.blocks.end(),{{22,118,91,8},{100,167,57,8},{177,146,55,8}});break;
            case 2:s.blocks.insert(s.blocks.end(),{{56,145,31,8},{111,109,42,8},{168,164,51,9}});break;
            case 3:s.blocks.insert(s.blocks.end(),{{91,148,74,8},{202,113,54,8}});break;
            case 4:s.blocks.insert(s.blocks.end(),{{18,153,44,8},{99,173,56,8},{185,132,56,8}});break;
        }
        if(pattern%3!=0) {
            const bool airborne=kind==EnemyKind::Bat||kind==EnemyKind::Wraith||kind==EnemyKind::Icicle;
            s.enemies={{kind,134,96,166,airborne?154:floor_y,static_cast<uint8_t>(1+(pattern%4==1))}};
        }
    };
    constexpr std::string_view extra_castle[]{"A-4","C-4","C-5","B-7","C-7","A-9","D-2","E-3","I-4","K-4","E-1","F-1","H-7","I-7","J-7","H-8","E-8","F-8","B-3","H-2","J-6"};
    constexpr std::string_view w2[]{"H-2","I-1","G-1","B-1","B-2","D-2","E-1","E-3","E-4","G-4","D-5","B-5","A-6","D-6","G-6","H-6","I-6"};
    constexpr std::string_view w3[]{"D-9","D-8","B-8","C-3","C-5","D-5","E-5","F-4","F-6","D-2","E-3","D-7","A-9","G-9","C-1"};
    constexpr std::string_view w4[]{"E-11","D-10","C-10","C-9","A-11","B-8","C-8","D-8","C-7","C-6","D-5","A-4","D-3","B-1","E-2","E-1"};
    constexpr std::string_view w5[]{"F-5","G-5","G-4","G-3","F-4","F-3","E-3","E-4","E-5","D-5","A-5","H-4","I-4","K-6","F-1"};
    auto zone=[&](R first,R end,const auto& names,EnemyKind kind){
        if(std::size(names)!=idx(end)-idx(first)) std::abort();
        for(size_t i=0;i<std::size(names);++i) basic(static_cast<R>(idx(first)+i),names[i],static_cast<int>(i),kind);
    };
    zone(R::CA4,R::W2H2,extra_castle,EnemyKind::Bat);
    zone(R::W2H2,R::W3D9,w2,EnemyKind::Ember);
    zone(R::W3D9,R::W4E11,w3,EnemyKind::Wraith);
    zone(R::W4E11,R::W5F5,w4,EnemyKind::Icicle);
    zone(R::W5F5,R::RescueGate,w5,EnemyKind::Sentinel);
    basic(R::RescueGate,"A-1",0,EnemyKind::Wraith);
    basic(R::RescueStair,"A-2",1,EnemyKind::Wraith);
    basic(R::RescueVault,"A-3",3,EnemyKind::Wraith);
    auto chain=[&](std::initializer_list<R> path){auto it=path.begin();R prev=*it++;for(;it!=path.end();++it){east(prev,*it);prev=*it;}};
    auto shrine=[&](R r,Feature f,std::string_view text,int x=120){
        auto& s=a[idx(r)];s.feature=f;s.inscription=text;s.marker_x=x;s.enemies.clear();
    };
    auto hint=[&](R r,std::string_view text){auto& s=a[idx(r)];s.inscription=text;s.marker_x=120;};
    // A connected castle with optional resource branches and independent world seals.
    a[idx(R::F7)].exits.push_back({Down,R::D6,111,207,55,207,Lock::None});
    a[idx(R::D6)].exits.push_back({Up,R::F7,55,207,111,207,Lock::None});
    chain({R::D6,R::CC5,R::CC4,R::CA4}); down(R::CC4,R::CB3,160);
    chain({R::D7,R::CC7,R::CB7,R::CA9});
    chain({R::F4,R::CE3,R::CD2,R::CF1,R::CE1});
    down(R::CF1,R::CH2,170);
    chain({R::F7,R::CH2,R::CI4,R::CK4});
    link(R::F7,R::CH7,Left,left,48); a[idx(R::CH7)].exits.back().button=Up; east(R::CH7,R::CI7,Lock::Puppet); east(R::CI7,R::CJ7); down(R::CI7,R::CH8,168);
    down(R::CH7,R::CF8,76); east(R::CE8,R::CF8); down(R::CJ6,R::CJ7,174);
    const std::array<Lock,6> seal{{Lock::None,Lock::Key,Lock::Key2,Lock::Key3,Lock::Key4,Lock::Key5}};
    for(int w=2;w<=5;++w) link(gates[w],entries[w],Down,200,50,seal[w]);
    shrine(R::D6,Feature::Save,"ATHENA / UP TO SAVE");
    shrine(R::CC7,Feature::Revive,"DEATH / UP TO REVIVE");
    // Allow passing outside the shrine to collect salt, but gate its service.
    shrine(R::CC5,Feature::Fairy,"FAIRY / WAIT AT THE ALTAR");
    shrine(R::CJ6,Feature::Fairy,"FAIRY / WAIT AT THE ALTAR");
    shrine(R::CH7,Feature::Bridge,"UP / USE PUPPET");
    a[idx(R::CF1)].feature=Feature::NoJump;
    a[idx(R::CK4)].feature=Feature::FallingRock;
    loot(R::CC4,Ceramic,110); loot(R::CB7,Salt,111); loot(R::CA9,Boots,119); loot(R::CK4,Sabre,113);
    loot(R::CD2,Lamp,120); loot(R::CE3,Quiver1,119,40); loot(R::CH2,Quiver2,119,40);
    loot(R::CJ7,Bottle,116); loot(R::CB3,Cache1,120); loot(R::CF8,Cache2,120); loot(R::CE8,Quiver3,119);

    chain({R::W2H2,R::W2G1,R::W2E1}); east(R::W2I1,R::W2H2);
    down(R::W2E1,R::W2E3,112); down(R::W2E3,R::W2E4,171);
    east(R::W2E4,R::W2G4,Lock::Women); chain({R::W2G4,R::W2G6,R::W2H6});
    down(R::W2H6,R::W2I6,200,Lock::Balloon);
    a[idx(R::W2H6)].breakable={146,150,13,34};
    a[idx(R::W1D7)].breakable={181,135,14,72};
    chain({R::W2B1,R::W2B2,R::W2D2,R::W2E3});
    down(R::W2E4,R::W2D5,120); chain({R::W2A6,R::W2B5,R::W2D5,R::W2D6});
    loot(R::W2I1,VolcanoMap,120);loot(R::W2G1,VolcanoMantle,125);loot(R::W2B2,Water2Rod,119);
    loot(R::W2E3,Balloon,119,20);loot(R::W2D5,Bracelet,154,220);loot(R::W2D2,Candle,119);
    loot(R::W2D6,VolcanoWater,119);loot(R::W2I6,Onion,52);loot(R::W2A6,Quiver4,117,60);
    hint(R::W2B1,"BRING BALLOON BOMBER");hint(R::W2G4,"RITE / < UP > DN > UP");
    a[idx(R::W2G6)].feature=Feature::Steam;a[idx(R::W2G6)].hazards={{175,189,14,18}};
    a[idx(R::W2H6)].feature=Feature::Steam;a[idx(R::W2H6)].hazards={{96,189,24,18}};

    chain({R::W3D9,R::W3D8,R::W3B8,R::W3C5,R::W3D5,R::W3E5,R::W3F4});
    down(R::W3C3,R::W3C5,81);down(R::W3F4,R::W3F6,172);
    east(R::W3F4,R::W3D2,Lock::Men);east(R::W3D2,R::W3C1,Lock::Oar);
    loot(R::W3D8,GraveMap,118);loot(R::W3B8,Mine,118);loot(R::W3C3,Pendant,119,60);
    a[idx(R::W3E3)].blocks.push_back({97,157,45,8});
    down(R::W3D8,R::W3A9,175);east(R::W3A9,R::W3G9);down(R::W3E3,R::W3E5,175);down(R::W3D5,R::W3D7,177);
    loot(R::W3E3,GraveRod,115);loot(R::W3A9,GraveMantle,117);loot(R::W3G9,GraveWater,118);hint(R::W3D7,"THE WATER HIDES A RITE");
    loot(R::W3C5,Earring,119);loot(R::W3E5,Oar,119);loot(R::W3F4,RollingFire,119,40);
    hint(R::W3F6,"RITE / A > B < B B B B B");
    auto& river=a[idx(R::W3D2)];river.feature=Feature::Water;river.blocks={{0,207,107,33},{149,207,107,33},{107,224,42,16}};
    river.hazards={{108,217,40,10}};river.enemies.clear();

    chain({R::W4E11,R::W4D10,R::W4C10,R::W4C9,R::W4B8,R::W4C8,R::W4D8,R::W4C7,R::W4C6,R::W4D5,R::W4D3,R::W4E2,R::W4E1});
    down(R::W4C10,R::W4A11,160);down(R::W4A4,R::W4D5,152);down(R::W4B1,R::W4D3,164);
    loot(R::W4C9,IceMap,121);loot(R::W4A11,Puppet,111);loot(R::W4C8,Muramasa,119,500);
    loot(R::W4D3,GreatShield,119,450);loot(R::W4A4,Parasol,119,240);loot(R::W4B8,Belt,117);
    loot(R::W4B1,IceWater,118);loot(R::W4E2,IceFire,117);loot(R::W4D5,IceMantle,119);
    loot(R::W4D8,IceRod,119);loot(R::W4A11,IceQuiver,184,180);hint(R::W4C10,"FIND THE CANDLE IN VOLCANO");
    a[idx(R::W4C6)].feature=Feature::Dark;a[idx(R::W4C7)].feature=Feature::Dark;
    hint(R::W4D10,"RITE / A B A A B B A DN B UP");

    chain({R::W5F5,R::W5G5,R::W5G4,R::W5G3,R::W5F4,R::W5F3,R::W5E3,R::W5E4,R::W5E5,R::W5D5,R::W5A5});
    down(R::W5E5,R::W5F5,65);down(R::W5F4,R::W5H4,166);chain({R::W5H4,R::W5I4,R::W5K6});
    link(R::W5F3,R::W5F1,Up,183,68,Lock::Harp);
    loot(R::W5F5,Bible,105);loot(R::W5I4,RuinMap,119);loot(R::W5A5,Cross,119);
    loot(R::W5D5,RuinRod,119);loot(R::W5K6,Harp,119,380);
    loot(R::W5E4,RuinMantle,116);loot(R::W5H4,RuinWater,119);
    hint(R::W5D5,"RITE / > A B < A B UP UP DN B A A");
    link(R::W5F1,R::RescueGate,Right,right,left,Lock::FinalKey);
    down(R::RescueGate,R::RescueStair,171);down(R::RescueStair,R::RescueVault,183);
    hint(R::RescueVault,"PAMPERS / APPROACH THE CRADLE");
    for(int w=1;w<=5;++w) {
        a[idx(entries[w])].enemies.clear();
        auto& s=a[idx(arenas[w])]; s.enemies.clear();s.blocks={{0,207,256,33}}; s.hazards.clear();
        s.marker_x=99;s.inscription="UP / INVOKE AT THE SEAL";
        if(w>1) loot(arenas[w],keys[w],168);
    }
    // W1: continuous bottom and separated upper runs observed in 2192M.
    // Coordinates and dimensions remain original, not a decoded collision map.
    boss.blocks.insert(boss.blocks.end(),{{0,76,70,8},{99,76,61,8},{194,76,62,8},{226,146,30,8}});
    a[idx(R::W2I6)].blocks.insert(a[idx(R::W2I6)].blocks.end(),{{0,57,82,8},{179,57,77,8}});
    a[idx(R::W3C1)].blocks.insert(a[idx(R::W3C1)].blocks.end(),{{28,160,66,8},{160,160,71,8},{92,113,60,8},{24,67,43,8}});
    a[idx(R::W4E1)].blocks.insert(a[idx(R::W4E1)].blocks.end(),{{0,76,62,8},{197,109,59,8}});
    a[idx(R::W5F1)].blocks.insert(a[idx(R::W5F1)].blocks.end(),{{18,129,57,8},{91,155,44,8},{175,122,58,8}});
    return a;
}
} // namespace

const RoomSpec& room_spec(Room r) {static const World world=build_world();return world[static_cast<size_t>(r)];}
const BossSpec& boss_spec(int w) {
    // Native actor HP seeds indexed via B6:$8F3A. Attack geometry is separate.
    static constexpr BossSpec roster[]{
        {},
        {"BONE DRAGON","A A A B B B",{Jump,Jump,Jump,Attack,Attack,Attack},6,20,192},
        {"SEA ANEMONE","< UP > DN > UP",{Left,Up,Right,Down,Right,Up},6,140,192},
        {"MONSTER","A > B < B B B B B",{Jump,Right,Attack,Left,Attack,Attack,Attack,Attack,Attack},9,160,192},
        {"KING DRAGON","A B A A B B A DN B UP",{Jump,Attack,Jump,Jump,Attack,Attack,Jump,Down,Attack,Up},10,140,192},
        {"GALIOUS","> A B < A B UP UP DN B A A",{Right,Jump,Attack,Left,Jump,Attack,Up,Up,Down,Attack,Jump,Jump},12,128,192}
    };
    return roster[w];
}
std::string_view item_name(Item i) {
    constexpr std::string_view names[]{"CASTLE MAP","GREAT KEY","ARROW","DEVIL WING","ANGEL RING","FOREST MAP",
        "MONGOLIAN SWORD","HOLY WATER","MAGICAL ROD","ASTRO SHIELD","MANTLE","NECKLACE","MAGICAL WEAR","BOSS GREAT KEY","LAMP","CERAMIC ARROW","SALT","BOOTS","SABRE","BOTTLE","VOLCANO MAP","BALLOON BOMBER",
        "BLACK ONION","BRACELET","CANDLE","HOLY WATER","VOLCANO GREAT KEY","GRAVE MAP","MINE","PENDANT","EARRING","ROLLING FIRE","OAR",
        "GRAVE GREAT KEY","ICE MAP","GREAT SHIELD","MURAMASA","PUPPET","PARASOL","BELT","ICE GREAT KEY","RUIN MAP","CROSS","BIBLE","HARP",
        "RUIN GREAT KEY","QUIVER","QUIVER","QUIVER","QUIVER","COIN CACHE","COIN CACHE","VOLCANO ROD","RUIN ROD","VOLCANO MANTLE","GRAVE ROD","GRAVE MANTLE","HOLY WATER","HOLY WATER",
        "ICE MANTLE","ICE ROD","FIRE","QUIVER","RUIN MANTLE","HOLY WATER"};
    static_assert(sizeof names/sizeof *names==ItemCount);
    return i<ItemCount?names[i]:std::string_view{};
}
} // namespace galious
