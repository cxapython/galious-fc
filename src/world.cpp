#include "game.hpp"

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
    static_assert(sizeof labels/sizeof *labels==idx(R::Count)-idx(R::W1D1));
    for(size_t i=idx(R::W1D1);i<a.size();++i) {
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
    return a;
}
} // namespace

const RoomSpec& room_spec(Room r) {static const World world=build_world();return world[static_cast<size_t>(r)];}
std::string_view item_name(Item i) {
    constexpr std::string_view names[]{"CASTLE MAP","GREAT KEY","ARROW","DEVIL WING","ANGEL RING","FOREST MAP",
        "MONGOLIAN SWORD","HOLY WATER","MAGICAL ROD","ASTRO SHIELD","MANTLE","NECKLACE","MAGICAL WEAR","BOSS GREAT KEY"};
    static_assert(sizeof names/sizeof *names==ItemCount);
    return i<ItemCount?names[i]:std::string_view{};
}
} // namespace galious
