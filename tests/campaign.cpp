#include "art.hpp"
#include "game.hpp"
#include "m3_route.hpp"
#include "save.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <queue>

using namespace galious;
namespace {
void check(bool ok,const char* message) {if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
void ticks(State& s,int n,uint8_t b=0){while(n--)step(s,b);}
void tap(State& s,uint8_t b){step(s,0);step(s,b);}
State at(Room r,int x){State s;s.mode=Mode::Travel;s.timer=1;s.destination=r;s.arrival_x=x;s.arrival_y=207;step(s,0);return s;}
void frame(const std::filesystem::path& path,const State& s) {
    Canvas c;draw(c,s);std::ofstream f(path,std::ios::binary);
    f<<"P6\n256 240\n255\n";
    for(auto p:c){f.put(char(p>>16));f.put(char(p>>8));f.put(char(p));}
    check(bool(f),"write evidence");
}
void graph() {
    constexpr auto count=static_cast<size_t>(Room::Count);
    std::array<bool,count> seen{};std::array<int,7> totals{};std::array<int,ItemCount> items{};
    std::queue<Room> q;q.push(Room::E5);q.push(Room::D5);q.push(Room::F5);
    while(!q.empty()) {
        const auto r=q.front();q.pop();const auto i=static_cast<size_t>(r);
        if(seen[i])continue;
        seen[i]=true;++totals[region(r)];
        const auto& spec=room_spec(r);
        check(!spec.label.empty()&&spec.enemies.size()<=2,"room missing label / exceeds enemy slots");
        for(const auto& e:spec.enemies)check(e.lo<=e.x&&e.x<=e.hi&&e.lo<e.hi,"invalid patrol bounds");
        for(auto e:spec.exits) {
            check(e.to<Room::Count&&e.x>=0&&e.x<(shared_castle(r)?castle_width:width),"invalid room edge");q.push(e.to);
            if(r!=Room::W5F1&&e.to!=Room::D5&&e.to!=Room::F5) {
                const auto& other=room_spec(e.to);
                bool returns=false;for(auto f:other.exits)if(f.to==r||(shared_castle(r)&&shared_castle(f.to)))returns=true;
                // E-5 owns the shared row's exits, although F-5 owns some reverse labels.
                check(returns,"missing reverse exit");
            }
        }
        for(auto i:spec.loot)++items[i.item];
    }
    for(bool present:seen)check(present,"disconnected room");
    for(int n:items)check(n==1,"missing or duplicated persistent item flag");
    std::cout<<"room counts Castle/W1/W2/W3/W4/W5/Rescue:";for(int n:totals)std::cout<<' '<<n;std::cout<<'\n';
}
void rules() {
    auto gate=at(Room::CA4,200);step(gate,Down);
    check(gate.mode==Mode::Castle&&gate.notice=="FOREST GREAT KEY REQUIRED","W2 key required");
    gate.items=flag(CastleKey)|flag(BossKey);tap(gate,Down);check(gate.destination==Room::W2H2&&gate.mode==Mode::Travel,"W2 gate accepts key");
    auto w5=at(Room::CH8,200);step(w5,Down);check(w5.mode==Mode::Castle,"W5 requires King Dragon key");
    w5.items=flag(Key4);tap(w5,Down);check(w5.destination==Room::W5F5&&w5.mode==Mode::Travel,"W5 gate accepts key");
    auto w2=at(Room::W2I6,99);tap(w2,Up);check(!w2.chanting,"missing Onion must block W2 rite");
    w2.items=flag(Onion)|flag(Balloon);tap(w2,Up);
    for(auto b:{Jump,Jump,Jump,Attack,Attack,Attack})tap(w2,b);
    check(w2.chanting&&!w2.boss_intro&&!w2.chant,"W1 sequence must not summon W2");
    for(auto b:{Left,Up,Right,Down,Right,Up})tap(w2,b);
    check(w2.boss_intro==192&&w2.arena_lock(),"W2 direction-only sequence");
    ticks(w2,191);check(!w2.boss_hp,"arena reveal too early");step(w2,0);check(w2.boss_hp==140,"arena reveal missing");
    auto reward=at(Room::W1E3,100);
    reward.boss_hp=-1;reward.boss_reward=boss_reward_ticks;
    ticks(reward,boss_reward_ticks-1);
    check(reward.arena_lock()&&!reward.boss_key_visible(),"boss key appeared early");
    ticks(reward,1);
    check(!reward.arena_lock()&&reward.boss_key_visible(),"boss key missing at countdown expiry");
    auto cross=at(Room::W5F1,120);cross.y=201*unit;cross.boss_age=12;cross.boss_hp=128;cross.items=flag(Arrow);cross.arrows=2;
    tap(cross,Shoot);ticks(cross,11);check(cross.boss_hp==128&&cross.arrows==1,"ordinary arrow cannot hit Galious without Cross");
    cross.items|=flag(Cross);tap(cross,Shoot);ticks(cross,11);check(cross.boss_hp==127,"Cross enables ordinary arrow against Galious");
    auto shield=at(Room::W1E3,99);shield.items=flag(Shield);shield.bones[0]={111*unit,195*unit,-3*unit,0,50,1};
    ticks(shield,5);check(shield.hp[0]==max_hp&&shield.bones[0].vx>0&&shield.bones[0].split<0,"shield reflects frontal bone");
    auto ice=at(Room::W4E11,85);step(ice,Right);check(ice.x==84*unit,"W4 reverses directions");
    ice.items=flag(Wear);step(ice,Right);check(ice.x==85*unit,"Wear restores W4 controls");
    auto ruin=at(Room::W5F5,60);step(ruin,Right);check(ruin.x==60*unit+unit/2,"W5 reduced movement");
    ruin.items=flag(Bible);step(ruin,Right);check(ruin.x==61*unit+unit/2,"Bible restores W5 movement");
    auto salt=at(Room::CC7,120);salt.hp={8,0};salt.coins=100;salt.arrows=100;tap(salt,Up);
    check(!salt.hp[1]&&salt.coins==100,"Death rejects unpurified hero");salt.items=flag(Salt);tap(salt,Up);
    check(salt.hp[1]==max_hp&&!salt.coins&&!salt.arrows,"Death revives for exact fee");
    auto fairy=at(Room::CC5,120);fairy.hp[0]=1;ticks(fairy,60);
    check(fairy.hp[0]==max_hp,"fairy wait restores current hero");
    auto wing=at(Room::CA4,200);wing.items=flag(Wing)|flag(Ring);wing.visited=(1<<1)|(1<<2)|(1<<4);
    tap(wing,Start);ticks(wing,menu_ticks);step(wing,Up|Shoot);check(wing.destination==Room::F7&&wing.mode==Mode::Travel,"descending Wing visits past gate");
    const auto old=decode_password("G2-00Q9N18R06");
    check(old&&old->room==Room::F7&&old->hero==Hero::Aphrodite&&old->coins==81&&old->arrows==10&&(old->items&flag(BossKey)),"G2 migration");
    const auto updated=password(*old);
    const auto migrated=decode_password(updated);
    check(updated.size()==password_size&&migrated&&migrated->fields()==old->fields(),"G3 migration preserves fields");
    auto bad=updated;bad[15]=bad[15]=='0'?'1':'0';check(!decode_password(bad),"G3 CRC must reject corruption");
}
struct Session {
    State s;
    std::optional<Checkpoint> data;
    std::filesystem::path file;
    int saves=0,loads=0;
    void input(uint8_t buttons) {
        // Same persistent boundary as the SDL frontend: save event and Continue edge.
        if((buttons&Down)&&!(s.previous&Down)&&(s.mode==Mode::Title||(s.mode==Mode::Dead&&!s.timer))) {
            data=read_checkpoint(file);check(bool(data),"checkpoint missing at Continue");
            resume(s,*data);s.previous=buttons;++loads;return;
        }
        step(s,buttons);
        if(s.event==Event::Save) {
            data=checkpoint(s);check(write_checkpoint(file,*data),"Athena failed to write checkpoint");++saves;
        }
    }
};
} // namespace
int main(int argc,char** argv) {
    graph();rules();
    const auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir=std::filesystem::temp_directory_path()/("galious-m3-"+std::to_string(nonce));
    Session a{{},{},dir/"a.g3"},b{{},{},dir/"b.g3"};
    const auto input=fixtures::five_world_inputs();
    std::array<int,6> awakened{},hits{},intro{},rewards{},returns{};
    int deaths=0,switches=0,loads=0,resets=0,clamped=0,cleared_mine=0;
    for(auto mask:input) {
        const auto prev=a.s;
        a.input(mask);b.input(mask);
        const auto& s=a.s;
        check(s.fields()==b.s.fields(),"identical input yielded different complete state");
        check(a.saves==b.saves&&a.loads==b.loads&&bool(a.data)==bool(b.data)&&(!a.data||a.data->fields()==b.data->fields()),"save trace divergence");
        if(s.mode==Mode::Dead&&prev.mode!=s.mode)++deaths;
        if(s.mode==Mode::Castle&&prev.mode==Mode::SelectClosing&&s.hero!=prev.hero)++switches;
        if(s.mode==Mode::Castle&&prev.mode==Mode::Travel) {
            ++loads;check(s.age==0&&!s.chant&&!s.boss_hp&&!s.boss_intro&&!s.shots[0].ttl&&!s.bones[0].ttl,"hard room reset regression");
            const int from=region(prev.room);
            if(from>0&&from<=5&&s.room==gates[from]&&s.has(keys[from]))++returns[from];
        }
        if(s.room==Room::CA4&&s.mode==Mode::Castle&&s.x==(width-player_half)*unit&&s.x==prev.x&&(mask&Right))++clamped;
        if(s.room==Room::W1D7&&s.mode==Mode::Castle&&prev.block_hp&&!s.block_hp)++cleared_mine;
        if(s.chanting&&s.notice=="RITE RESET / REENTER SEQUENCE"&&s.notice_ticks==130)++resets;
        if(const auto w=boss_at(s.room)) {
            if(s.boss_intro==192&&prev.boss_intro!=192)++intro[w];
            if(s.event==Event::BossAwake) {
                ++awakened[w];if(argc==2)frame(std::filesystem::path(argv[1])/("boss-"+std::to_string(w)+".ppm"),s);
            }
            if(prev.boss_hp>0&&s.boss_hp<prev.boss_hp)++hits[w];
            if(!prev.has(keys[w])&&s.has(keys[w]))++rewards[w];
        }
    }
    std::filesystem::remove_all(dir);
    check(input.size()==57211,"fixed input length changed");
    check(a.s.mode==Mode::Ending&&a.s.ending&&a.s.timer==480&&a.s.visited==0x3e,"five worlds did not reach completed epilogue");
    check(a.s.has(Wear)&&a.s.has(Onion)&&a.s.has(Candle)&&a.s.has(Oar)&&a.s.has(Puppet)&&a.s.puppet_bridge&&
          a.s.has(Harp)&&a.s.has(Bible)&&a.s.has(Cross),"required detours/pickups missing");
    check(deaths==1&&a.saves==2&&a.loads==1&&switches>=2&&clamped>=40&&resets==1&&cleared_mine==2,"non-speedrun scenario coverage changed");
    for(int w=1;w<=5;++w) {
        check(awakened[w]==1&&intro[w]==1&&rewards[w]==1&&hits[w]==boss_spec(w).hp,"boss and reward coverage changed");
        check(w==5||returns[w]>0,"normal world return missing");
        std::cout<<"W"<<w<<" HP reductions="<<hits[w]<<" reward="<<rewards[w]<<" castle returns="<<returns[w]<<'\n';
    }
    if(argc==2)frame(std::filesystem::path(argv[1])/"ending.ppm",a.s);
    auto done=decode_password(password(checkpoint(a.s)));State resumed;
    check(done&&done->ending,"ending save missing");resume(resumed,*done);check(resumed.mode==Mode::Ending,"ending reload missing");
    std::cout<<input.size()<<" fixed ticks; "<<loads<<" hard loads; "<<switches<<" switches; "<<deaths<<" death; "
             <<a.saves<<" saves / "<<a.loads<<" reload; "<<resets<<" wrong rite retry; "<<clamped<<" clamped frames; "
             <<cleared_mine<<" Mine break/rebreak; ending reached\n";
}
