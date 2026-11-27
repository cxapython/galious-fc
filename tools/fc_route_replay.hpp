#pragma once

#include "fc_game.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace galious::fc::route {
using Tape=std::vector<uint16_t>;
constexpr uint16_t save=256, reset_from_save=257;
constexpr unsigned max_ticks=1'000'000;
inline constexpr auto header="GALIOUSFC-INPUTS 1";

inline void write(const std::filesystem::path& file,const Tape& tape) {
    std::ofstream out(file);
    out<<header<<'\n';
    for(std::size_t i=0;i<tape.size();) {
        const auto op=tape[i];
        if(op==save||op==reset_from_save) {out<<(op==save?"save\n":"continue\n");++i;continue;}
        std::size_t n=1;
        while(i+n<tape.size()&&tape[i+n]==op)++n;
        out<<"hold "<<n<<' '<<op<<'\n';i+=n;
    }
    out.close();
    if(!out)throw std::runtime_error("could not write input tape");
}

inline Tape read(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string word;
    if(!std::getline(in,word)||word!=header)throw std::runtime_error("invalid input tape header");
    Tape tape;
    while(in>>word) {
        if(tape.size()>=max_ticks)throw std::runtime_error("input tape exceeds size limit");
        if(word=="save")tape.push_back(save);
        else if(word=="continue")tape.push_back(reset_from_save);
        else if(word=="hold") {
            unsigned count,buttons;
            if(!(in>>count>>buttons)||!count||count>max_ticks-tape.size()||buttons>255)
                throw std::runtime_error("invalid input span");
            tape.insert(tape.end(),count,static_cast<uint16_t>(buttons));
        } else throw std::runtime_error("unrecognized input command");
    }
    if(tape.empty()||!in.eof())throw std::runtime_error("input tape is empty or unreadable");
    return tape;
}

inline void load(const Map& map,Run& run,const std::filesystem::path& file) {
    const auto data=read_save(file);
    if(run.mode!=Mode::Title||!data||!restore(map,run,*data))throw std::runtime_error("title continue failed");
    // Matches the frontend's title Down interception, which does not call step.
    run.previous=Down;
}

inline std::string file_bytes(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("checkpoint file could not be read");
    return {std::istreambuf_iterator<char>(in),{}};
}

struct Report {
    Run run;
    std::array<unsigned,6> gained{}, defeats{}, entered{}, returned{};
    unsigned blocked{}, changes{}, deaths{}, saves{}, loads{}, retries{}, terrain_hits{}, rescue_tick{};
    int game_starts{};
};

inline Report verify(const Map& a_map,const Map& b_map,const Tape& tape,const std::filesystem::path& output) {
    Report report;Run& a=report.run;Run b;
    const auto one=output/"replay-a.fc1",two=output/"replay-b.fc1";
    auto death_at_save=0u;
    for(const auto op:tape) {
        if(op==save) {
            if(!can_save(a)||!can_save(b))throw std::runtime_error("invalid save in tape");
            write_save(one,checkpoint(a));write_save(two,checkpoint(b));
            if(file_bytes(one)!=file_bytes(two))throw std::runtime_error("checkpoints differ on disk");
            ++report.saves;death_at_save=report.deaths;
        } else if(op==reset_from_save) {
            load(a_map,a,one);load(b_map,b,two);
            ++report.loads;if(report.deaths>death_at_save)++report.retries;
        } else {
            const auto before=a.here;
            const auto old=a.inventory;
            const auto hero=a.hero;
            const auto mode=a.mode;
            const auto old_terrain=a.terrain;
            step(a_map,a,static_cast<uint8_t>(op));step(b_map,b,static_cast<uint8_t>(op));
            if(a.hero!=hero)++report.changes;
            if(mode==Mode::Title&&a.mode==Mode::Entering)++report.game_starts;
            if(a.mode==Mode::Ending&&mode!=Mode::Ending&&a.event==Event::Chime&&is_rescue(a_map,a))report.rescue_tick=a.tick;
            if(a.mode==Mode::Dead&&a.event==Event::Defeat)++report.deaths;
            if(a.mode==Mode::Castle&&before==a.here&&(op&(Left|Right)))++report.blocked;
            if(before.world!=a.here.world&&a.mode==Mode::Castle) {
                if(a.here.world==0)report.returned[before.world]=a.tick;
                else if(!report.entered[a.here.world])report.entered[a.here.world]=a.tick;
            }
            if(a.arena&&a.reward==boss_reward_ticks&&a.event==Event::Defeat)report.defeats[a.here.world]=a.tick;
            if(a.event==Event::Hit&&old_terrain!=a.terrain)++report.terrain_hits;
            if(old!=a.inventory)for(unsigned world=0;world<=5;++world) {
                const auto id=great_key(world);
                if(a.has(id)&&!(old[id/8]&(0x80>>(id%8))))report.gained[world]=a.tick;
            }
        }
        if(a.fields()!=b.fields())throw std::runtime_error("per-tick replay divergence at "+std::to_string(a.tick));
    }
    return report;
}

inline bool complete(const Report& r) {
    if(r.run.mode!=Mode::Ending||!r.rescue_tick||r.game_starts!=1||!r.gained[0]||!r.retries||!r.changes||!r.blocked||!r.terrain_hits)return false;
    for(int w=1;w<=5;++w) {
        if(!r.entered[w]||r.entered[w]>=r.defeats[w]||r.defeats[w]>=r.gained[w])return false;
        if(w<5&&(r.gained[w]>=r.returned[w]||r.returned[w]>=r.entered[w+1]))return false;
    }
    return r.gained[5]<r.rescue_tick;
}

inline void print_report(const Report& r) {
    const auto a=r.run.here.at;
    std::cout<<"two independent maps; "<<r.run.tick<<" tick states equal; terminal W"<<r.run.here.world
             <<" at "<<a.x<<','<<a.row<<','<<a.y<<"; ending="<<(r.run.mode==Mode::Ending)<<"\n"
             <<r.saves<<" saves, "<<r.loads<<" continues, "<<r.deaths<<" deaths, "<<r.retries<<" retries, "<<r.changes<<" hero changes, "
             <<r.blocked<<" stationary direction ticks, "<<r.terrain_hits<<" overlay hits\n";
    for(unsigned w=0;w<=5;++w)if(r.gained[w])std::cout<<"W"<<w<<" entered "<<r.entered[w]<<" defeated "
        <<r.defeats[w]<<" key "<<r.gained[w]<<" return "<<r.returned[w]<<'\n';
    std::cout<<"release gate="<<(complete(r)?"pass":"incomplete")<<"; rescue tick="<<r.rescue_tick<<'\n';
}
}
