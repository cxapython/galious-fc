#include "art.hpp"
#include "game.hpp"
#include "m2_route.hpp"
#include "save.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <queue>

using namespace galious;
namespace {
void check(bool ok,const char* err) {if(!ok) {std::cerr<<err<<'\n';std::exit(1);}}
void ticks(State& s,int n,uint8_t mask=0) {for(int i=0;i<n;++i)step(s,mask);}
State fresh() {State s; step(s,Start);ticks(s,28);return s;}
void switch_to(State& s,Hero hero) {
    ticks(s,1);ticks(s,1,Start);ticks(s,menu_ticks);
    ticks(s,1,hero==Hero::Aphrodite?Right:Left);
    ticks(s,1,Jump);ticks(s,switch_ticks);
    check(s.hero==hero&&s.mode==Mode::Castle,"hero switch");
}
State local(Room room,int x,int y=207) {
    auto s=fresh();s.destination=room;s.arrival_x=x;s.arrival_y=y;s.mode=Mode::Travel;s.timer=1;
    step(s,0);return s;
}
std::pair<int,int> jump(State s,int held) {
    int peak=s.y,start=s.y;
    for(int i=0;i<85;++i) {
        step(s,i<held?Jump:0);peak=std::min(peak,s.y);
        if(s.grounded)return {(start-peak)/unit,i};
    }
    check(false,"jump never landed");return {};
}
void ppm(const std::filesystem::path& name,const State& s) {
    Canvas c;draw(c,s);std::ofstream f(name,std::ios::binary);
    f<<"P6\n256 240\n255\n";
    for(auto v:c) {f.put(char((v>>16)&255));f.put(char((v>>8)&255));f.put(char(v&255));}
    check(static_cast<bool>(f),"write evidence frame");
}
void graph() {
    std::array<bool,static_cast<size_t>(Room::Count)> seen{};
    std::queue<Room> q;q.push(Room::W1A5);
    while(!q.empty()) {
        auto r=q.front();q.pop();auto i=static_cast<size_t>(r);
        if(seen[i])continue;
        seen[i]=true;
        check(room_spec(r).enemies.size()<=2,"enemy table capacity");
        for(auto e:room_spec(r).exits) if(in_forest(e.to)&&e.lock!=Lock::Mine) q.push(e.to);
    }
    int n=0;
    for(size_t i=static_cast<size_t>(Room::W1D1);i<=static_cast<size_t>(Room::W1G7);++i) {
        auto r=static_cast<Room>(i);
        check(seen[i]==(r!=Room::W1E7),"wrong reachable forest graph");
        n+=seen[i];
    }
    std::cout<<n<<" reachable forest sectors, Magical Wear remains behind Mine gate\n";
}
} // namespace

int main(int argc,char** argv) {
    auto s=fresh();step(s,Right);
    check(s.x==(spawn_x+1)*unit&&s.camera==width+1,"first control follows entry");
    switch_to(s,Hero::Aphrodite);switch_to(s,Hero::Popolon);
    ticks(s,130,Right);check(s.room==Room::F5&&s.camera==width+131,"M1 shared continuous scroll");
    s=local(Room::F7,56);
    const auto popshort=jump(s,1),poplong=jump(s,60);
    check(popshort==std::pair{10,17}&&poplong==std::pair{74,45},"free Popolon jump regression");
    check(jump(s,2)==std::pair{14,19}&&jump(s,6)==std::pair{30,26}&&jump(s,9)==std::pair{42,32}&&
          jump(s,16)==std::pair{70,44}&&jump(s,17)==std::pair{74,45},"ROM ascent release table and phase boundary");
    switch_to(s,Hero::Aphrodite);
    check(jump(s,1)==std::pair{58,38}&&jump(s,60)==std::pair{58,38},"free Aphrodite jump regression");
    const int oldx=s.x;ticks(s,1,Right|Jump);ticks(s,1,Left|Jump);
    check(s.x==oldx+2*unit&&s.face==-1,"air direction latch");

    s=local(Room::F7,200);step(s,Down);
    check(s.mode==Mode::Castle&&s.notice=="CASTLE GREAT KEY REQUIRED","W1 locked without castle key");
    s=local(Room::W1D4,148);s.items|=flag(MongolianSword);s.face=1;
    step(s,Attack);check(s.block_hp==1&&s.swing==attack_ticks,"first active tick hits");
    ticks(s,attack_ticks,Attack);check(s.block_hp==1,"one hit per target and no auto-repeat");
    step(s,0);step(s,Attack);check(!s.block_hp,"Mongolian Sword opens block");
    s=local(Room::W1F2,89);ticks(s,59);check(!s.bridge,"bridge wait not finished");
    step(s,0);check(s.bridge,"river bridge completes");
    ticks(s,83,Right);check(s.y==207*unit,"root bridge traversable");
    s=local(Room::W1D7,232);step(s,Right);
    check(s.mode==Mode::Castle&&s.notice=="MINE REQUIRED","future item gate");

    s=local(Room::W1C6,119);s.enemy_hp.fill(0);s.coins=19;step(s,Up);
    check(!s.has(MongolianSword)&&s.coins==19,"shop cannot underpay");
    s.coins=20;step(s,0);step(s,Up);step(s,0);step(s,Up);
    check(s.has(MongolianSword)&&s.coins==0,"exact shop purchase once");
    s=local(Room::W1C3,121);s.enemy_hp.fill(0);ticks(s,1);check(s.has(ForestMap),"forest map pickup");
    s=local(Room::W1E3,99);s.items=flag(CastleKey)|flag(BossKey);step(s,Up);
    check(!s.chanting&&!s.boss_hp&&s.has(BossKey),"cleared boss cannot be resummoned");
    s=local(Room::F4,110);step(s,0);
    check(s.has(Arrow)&&s.arrows==20,"pickup ordinary arrow and ammunition");
    step(s,Shoot);check(s.shots[0].ttl>0&&s.arrows==19,"arrow input consumes one round");
    step(s,Shoot);check(s.arrows==19,"holding shoot is one input edge");
    s=local(Room::W1E3,119);s.boss_hp=6;s.items=flag(Arrow);s.arrows=1;
    step(s,Shoot);ticks(s,12);
    check(s.boss_hp==5&&!s.arrows&&!s.shots[0].ttl,"ordinary arrow hits only once and is consumed");
    s=local(Room::D5,201,96);s.hp[0]=2;
    step(s,0);check(s.hp[0]==1&&s.hurt==128,"contact damage and initial immunity");
    for(int i=0;i<127;++i) {
        // Held overlap fixture; no change to timers, hit points or damage routine.
        s.x=201*unit;s.y=96*unit;s.grounded=true;s.hurt_walk=0;s.vy=0;step(s,0);
        check(s.hp[0]==1,"immunity ended before tick 128");
    }
    s.x=201*unit;s.y=96*unit;s.grounded=true;s.vy=0;step(s,0);
    check(s.hp[0]==0&&s.mode==Mode::Dead,"2nd contact after immunity causes death");
    ticks(s,40);step(s,Start);check(s.mode==Mode::Title,"death returns to title");
    step(s,0);step(s,Start);ticks(s,28);
    check(s.room==Room::E5&&s.hp[0]==max_hp&&!s.items,"restart from clean state");

    const auto input=fixtures::first_world_inputs();
    State a,b;
    bool saw_seam=false,saw_respawn=false,saw_forest=false,saw_dragon=false,saw_reward=false,saw_rebuilt=false;
    int hit_count=0, hard_count=0;
    for(auto mask:input) {
        const State old=a;step(a,mask);step(b,mask);
        check(a.fields()==b.fields(),"full state diverged on fixed input");
        if(shared_castle(old.room)&&shared_castle(a.room)&&old.mode==Mode::Castle&&a.mode==Mode::Castle&&a.room!=old.room) {
            check(std::abs(a.camera-old.camera)<=1,"shared seam unexpectedly jumps/blacks out");saw_seam=true;
        }
        if(old.mode==Mode::Travel&&a.mode==Mode::Castle) {
            ++hard_count;
            check(a.age==0&&a.shots[0].ttl==0,"hard room transient did not reset");
            if(a.room==Room::W1C5&&a.has(BossKey)&&a.enemy_hp[0])saw_respawn=true;
            if(a.room==Room::W1D4&&a.has(BossKey)&&a.block_hp==3)saw_rebuilt=true;
        }
        if(a.room==Room::W1A5&&!saw_forest) {
            check(a.has(CastleMap)&&a.has(CastleKey)&&a.has(Wing),"castle route missing key pickups");
            saw_forest=true;
            if(argc==2)ppm(std::filesystem::path(argv[1])/"forest-entry.ppm",a);
        }
        if(a.arena_lock()&&!saw_dragon) {
            check(a.has(MongolianSword),"sword missed");saw_dragon=true;
            if(argc==2)ppm(std::filesystem::path(argv[1])/"dragon.ppm",a);
        }
        if(old.boss_hp>0&&a.boss_hp<old.boss_hp)++hit_count;
        if(a.has(BossKey))saw_reward=true;
    }
    check(a.mode==Mode::Castle&&a.room==Room::F7&&a.returned&&saw_seam&&saw_forest&&saw_dragon&&saw_reward&&
          saw_respawn&&saw_rebuilt&&hit_count==20&&hard_count>=15,"new -> boss -> key -> castle fixture incomplete");
    if(argc==2)ppm(std::filesystem::path(argv[1])/"return-castle.ppm",a);
    auto data=checkpoint(a);
    const auto code=password(data);
    auto parsed=decode_password(code);
    check(parsed&&parsed->fields()==data.fields(),"password round trip");
    auto bad=code;bad.back()=bad.back()=='0'?'1':'0';
    check(!decode_password(bad)&&!decode_password("G1-0000000000")&&!decode_password(code+"X"),"invalid password accepted");
    auto now=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir=std::filesystem::temp_directory_path()/("galious-m2-"+std::to_string(now));
    const auto path=dir/"checkpoint.g2";
    check(!read_checkpoint(path)&&write_checkpoint(path,data),"create local checkpoint");
    auto file=read_checkpoint(path);check(file&&file->fields()==data.fields(),"reload local checkpoint");
    std::filesystem::remove_all(dir);
    resume(s,*file);ticks(s,28);
    check(s.room==Room::F7&&s.has(BossKey)&&s.hp==data.hp&&s.coins==data.coins,"resume completion checkpoint");
    graph();
    auto v=integer_viewport(321,285);check(v.scale==1&&v.x==32&&v.y==22,"1x odd viewport");
    v=integer_viewport(1282,962);check(v.scale==4&&v.x==129&&v.y==1,"Retina viewport");
    v=integer_viewport(3024,1964);check(v.scale==8&&v.x==488&&v.y==22,"fullscreen viewport");
    check(!integer_viewport(255,240).scale,"must not downsample");
    std::cout<<input.size()<<" deterministic ticks; "<<hard_count<<" hard loads; "<<hit_count<<
         " dragon hits; key obtained, castle return, respawn/block reset, death/restart and checkpoint passed\n";
}
