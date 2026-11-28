#include "fc_motion.hpp"
#include "rom_import.hpp"
#include "fc_route_replay.hpp"
#include "fc_release_prefix.hpp"

#include <algorithm>
#include <fstream>
#include <functional>
#include <iostream>
#include <queue>
#include <sstream>
#include <unordered_map>

using namespace galious;
using namespace galious::fc;
namespace {
using ButtonMask=uint8_t;
using route::Tape;
using Goal=std::function<bool(const Run&)>;
constexpr int stride=4, bands=(240-hud_height)/stride, inf=1'000'000;

// Directed coarse graph: horizontal clearances, over-approximate air motion,
// ladder joins through platforms, and decoded strip borders. Dynamic covers
// can be previewed as exposed for diagnostics; never alter the replay map.
class Guide {
    const Region& zone;
    unsigned variant;
    int width;
    const TerrainEdits& edits;
    bool exposed;
    const Run& run;
    std::vector<uint8_t> floor, passable;
    std::vector<int> distance,toward;
    int index(Anchor a) const {return (a.row*bands+(a.y-hud_height)/stride)*width+a.x/stride;}
    Anchor anchor(int i) const {return {(i%width)*stride+2,i/width/bands,hud_height+((i/width)%bands)*stride};}
    bool valid(Anchor a) const {return a.x>=0&&a.x<width*stride&&a.row>=0&&a.row<=zone.height&&a.y>=hud_height&&a.y<240;}
    int probe(Anchor a,int dx,int dy) const {
        const Anchor p{a.x+dx,a.row,a.y+dy};
        if(exposed)if(const auto* c=zone.cover_at(variant,p))return c->phases[0].collision;
        const auto collision=zone.collision_at(variant,p,edits);
        return can_pass_gate(run,collision)?0x28:collision;
    }
    bool ladder(Anchor a,int dy) const {return (probe(a,-2,dy)|probe(a,2,dy))==8;}
public:
    Guide(const Region& z,unsigned v,Anchor target,const Run& s,bool open=false):
        zone(z),variant(v),width(z.width*page_width/stride),edits(s.terrain),exposed(open),run(s),floor((z.height+1)*width*bands),
        passable(floor.size()),distance(floor.size(),inf),toward(floor.size(),-1) {
        std::vector<std::vector<int>> reverse(passable.size());
        for(int i=0;i<int(passable.size());++i) {
            const auto p=anchor(i);
            if(!zone.page_at(variant,p.row,p.x/page_width))continue;
            // Mid-body probes let the guide represent the FC ladder exits
            // where the head can be temporarily inside the platform above.
            passable[i]=!((probe(p,0,-1)|probe(p,0,std::max(-13,hud_height-p.y)))&128)||ladder(p,-2);
            floor[i]=(probe(p,-6,0)|probe(p,6,0))&128;
        }
        const auto add=[&](int i,Anchor p) {
            if(valid(p)&&passable[index(p)])reverse[index(p)].push_back(i);
        };
        for(int i=0;i<int(passable.size());++i)if(passable[i]) {
            const auto p=anchor(i);
            for(int dx:{-stride,0,stride})for(int dy:{-stride,0,stride})if(dx||dy) {
                if(dx&&dy) {
                    const Anchor a{p.x+dx,p.row,p.y},b{p.x,p.row,p.y+dy};
                    if(!(valid(a)&&passable[index(a)])&&!(valid(b)&&passable[index(b)]))continue;
                }
                add(i,{p.x+dx,p.row,p.y+dy});
            }
            if(floor[i]&&ladder(p,17)) {
                add(i,{p.x,p.row,p.y+16});add(i,{p.x,p.row,p.y+20});
            }
            if(ladder(p,-2)) {
                add(i,{p.x,p.row,p.y-16});add(i,{p.x,p.row,p.y-20});
            }
            if(p.y>=236)add(i,{p.x,p.row+1,56});
            if(p.y<=56&&ladder(p,-2))add(i,{p.x,p.row-1,224});
        }
        std::queue<int> q;
        for(int dx:{-stride,0,stride})for(int dy:{-stride,0,stride}) {
            const Anchor t{target.x+dx,target.row,target.y+dy};
            if(valid(t)&&passable[index(t)]) {distance[index(t)]=0;q.push(index(t));}
        }
        while(!q.empty()) {
            const int j=q.front();q.pop();
            for(int i:reverse[j])if(distance[i]==inf) {distance[i]=distance[j]+1;toward[i]=j;q.push(i);}
        }
    }
    std::vector<Anchor> coarse_path(Anchor src) const {
        std::vector<Anchor> path;
        if(!valid(src))return path;
        int i=index(src);
        if(distance[i]==inf) {
            for(int dx:{-stride,0,stride})for(int dy:{-stride,0,stride}) {
                const Anchor a{src.x+dx,src.row,src.y+dy};
                if(valid(a)&&distance[index(a)]<distance[i])i=index(a);
            }
        }
        if(distance[i]<inf)for(;i>=0;i=toward[i])path.push_back(anchor(i));
        return path;
    }
    int estimate(Anchor p) const {
        if(!valid(p))return inf;
        int best=distance[index(p)];
        if(best==inf)for(int dx:{-stride,0,stride})for(int dy:{-stride,0,stride}) {
            const Anchor a{p.x+dx,p.row,p.y+dy};
            if(valid(a)&&distance[index(a)]<inf)best=std::min(best,1+distance[index(a)]);
        }
        return best;
    }
};

struct Leg { ButtonMask mask{}; int ticks{}; };
struct Node {Run run; int parent, ticks; Leg leg;};
struct QueueEntry {
    int rank,node;
    bool operator<(const QueueEntry& r) const {return std::tie(rank,node)>std::tie(r.rank,r.node);}
};
struct MotionKey {
    uint64_t pose{};
    std::array<int,2> lifts{};
    std::array<int,4> medium{};
    bool operator==(const MotionKey& other) const {return pose==other.pose&&lifts==other.lifts&&medium==other.medium;}
};
struct MotionHash {
    std::size_t operator()(const MotionKey& k) const {
        std::size_t seed=std::hash<uint64_t>{}(k.pose);
        const auto mix=[&](int v){seed^=std::hash<int>{}(v)+0x9e3779b9+(seed<<6)+(seed>>2);};
        for(auto v:k.lifts)mix(v);
        for(auto v:k.medium)mix(v);
        return seed;
    }
};
MotionKey motion_key(const Map& m,const Run& s,bool facing,bool track_lifts) {
    const auto [x,row,y]=s.here.at;
    // Once the jump's terminal fall has begun, the absolute age no longer
    // determines the next displacement. Ignore released horizontal inputs.
    const int phase=s.jump_frame<0?0:s.apex>=0?18+std::min(15,s.jump_frame-s.apex):s.jump_frame+1;
    uint64_t k=x;
    k=(k<<5)|row;k=(k<<8)|y;k=(k<<6)|phase;k=(k<<3)|s.ladder_delay;
    k=(k<<1)|s.climbing;k=(k<<1)|s.grounded;
    k=(k<<7)|s.gate_ticks;k=(k<<6)|s.gate_contact;k=(k<<1)|(s.gate_dir>0);
    MotionKey result{(k<<8)|((facing&&s.face>0)<<7)|(s.previous&(Jump|Up|Down))};
    const auto wet=m.regions[s.here.world].collision_at(layout_variant(m,s),{x,row,y-1},s.terrain)==0x23;
    result.medium={s.wet_half+(wet?2*int(s.tick&1):0),s.recoil>=0?1+std::min(s.recoil,23):0,
        s.recoil>=0?s.recoil_vx:0,s.recoil>=0?s.recoil_fraction:0};
    if(track_lifts)for(std::size_t i=0;i<s.lifts.size();++i) {
        const auto& p=s.lifts[i];
        if(!p.id)continue;
        const auto& def=m.lift_records[p.id-1];
        const int ord=def.vertical?lift_ordinate(p.at.row,p.at.y):p.at.x;
        result.lifts[i]=(ord*16+p.id)*(p.direction>0?1:-1);
    }
    return result;
}
std::vector<Leg> local_route(const Map& m,const Run& source,const Guide& guide,Anchor target,
                             const Goal& goal,int limit,bool facing,bool track_lifts) {
    Run init=source;init.actors.clear();init.projectiles={};
    // Keep fatal geometry distinct from damage during the route preview.
    init.hurt=0;
    const auto& z=m.regions[source.here.world];
    const auto h=[&](Anchor a) {
        const int g=guide.estimate(a);
        return g<inf?g*stride:4000+std::abs(a.x-target.x)+std::abs((a.row-target.row)*192+a.y-target.y);
    };
    std::vector<Node> nodes{{std::move(init),-1,0,{}}};
    std::priority_queue<QueueEntry> queue;queue.push({h(source.here.at),0});
    std::unordered_map<MotionKey,int,MotionHash> visited;visited.emplace(motion_key(m,nodes.front().run,facing,track_lifts),0);
    auto result=[&](int i) {
        std::vector<Leg> route;
        for(;nodes[i].parent!=-1;i=nodes[i].parent)route.push_back(nodes[i].leg);
        std::reverse(route.begin(),route.end());return route;
    };
    constexpr ButtonMask motions[]{Left,Right,0,Up,Down,Jump,Left|Jump,Right|Jump};
    int best=0;
    while(!queue.empty()&&int(nodes.size())<limit) {
        const int i=queue.top().node;queue.pop();const Node cur=nodes[i];
        if(h(cur.run.here.at)<h(nodes[best].run.here.at))best=i;
        if(goal(cur.run))return result(i);
        for(auto input:motions) {
            Run n=cur.run;
            for(int t=1;t<=12;++t) {
                if(input==Down&&!(n.previous&Down)&&z.door_at(layout_variant(m,n),n.here.at,n.terrain))break;
                preview_motion(m,n,input);
                if(n.mode!=Mode::Castle)break;
                const bool done=goal(n);
                if(t!=1&&t!=4&&t!=12&&!done)continue;
                const int ticks=cur.ticks+t;
                const auto key=motion_key(m,n,facing,track_lifts);
                const auto found=visited.find(key);
                if(!done&&found!=visited.end()&&found->second<=ticks)continue;
                visited[key]=ticks;
                const int index=int(nodes.size());
                nodes.push_back({n,i,ticks,{input,t}});
                if(done)return result(index);
                queue.push({ticks+3*h(n.here.at),index});
            }
        }
    }
    const auto a=nodes[best].run.here.at;
    throw std::runtime_error("geometry search: "+std::to_string(nodes.size())+" states; nearest guide point "+
        std::to_string(a.x)+","+std::to_string(a.row)+","+std::to_string(a.y)+"; guide distance "+std::to_string(guide.estimate(a)));
}

struct Author {
    const Map& map;
    Run run;
    Tape tape;
    explicit Author(const Map& m):map(m){}
    const Region& zone() const {return map.regions[run.here.world];}
    void feed(int ticks,ButtonMask input=0) {
        if(ticks<0||tape.size()+std::size_t(ticks)>route::max_ticks)throw std::runtime_error("input tape exceeds size limit");
        while(ticks--) {tape.push_back(input);step(map,run,input);}
    }
    void label(std::string_view what) const {
        const auto a=run.here.at;
        std::cerr<<what<<" tick="<<run.tick<<" W"<<run.here.world<<" ($"<<std::hex
            <<int(zone().page_id(layout_variant(map,run),a.row,a.x/page_width))<<std::dec<<") "
            <<a.x<<","<<a.row<<","<<a.y<<" hp="<<run.hp[0]<<","<<run.hp[1]<<"\n";
    }
    template<class Holds> void play(const Holds& holds) {for(auto h:holds)feed(h.ticks,h.buttons);}
    void prefix(const std::filesystem::path& file) {
        using namespace fc_release_prefix;
        play(opening_chest);play(first_key);play(world_one_entry);
        for(int i=0;i<hop_cycles;++i){feed(12,Right);feed(4,Right|Jump);}
        play(entry_finish);
        if(!can_save(run)||run.here.world!=1)throw std::runtime_error("prefix did not enter W1");
        tape.push_back(route::save);
        write_save(file,checkpoint(run));
        play(world_one_contact);feed(4000);feed(1,Start);
        tape.push_back(route::reset_from_save);
        route::load(map,run,file);
        feed(1);feed(1,Start);feed(menu_ticks);feed(1,Right);feed(1,Jump);feed(switch_ticks);feed(110,Left);
        label("prefix");
    }
    void navigate(Anchor aim,const Goal& goal,int limit=160000,bool facing=false,bool track_lifts=false) {
        if(goal(run))return;
        Guide guide(zone(),layout_variant(map,run),aim,run);
        if(guide.estimate(run.here.at)==inf) {
            Guide open(zone(),layout_variant(map,run),aim,run,true);
            std::cerr<<"exposed geometry distance "<<open.estimate(run.here.at)<<"\n";
        }
        std::cerr<<"route target "<<aim.x<<","<<aim.row<<","<<aim.y<<" geometry distance "<<guide.estimate(run.here.at)<<"\n";
        for(const auto l:local_route(map,run,guide,aim,goal,limit,facing,track_lifts)) {
            feed(l.ticks,l.mask);
            if(run.mode!=Mode::Castle) {
                if(goal(run))break;
                throw std::runtime_error("playback left active gameplay during navigation");
            }
        }
        if(!goal(run))throw std::runtime_error("navigation preview diverged in full gameplay");
        label("navigated");
    }
    // The platform phase is a one-dimensional periodic schedule. Solve it
    // separately instead of multiplying the room search by every wait tick.
    void board_lift(int id,int target_x,int row) {
        const auto on_board=[&](const Run& r) {
            return r.grounded&&r.here.at.row==row&&std::any_of(r.lifts.begin(),r.lifts.end(),[&](const MovingLift& lift) {
                return lift.id==id&&lift.at.row==row&&r.here.at.y==lift.at.y-lift_foot_offset&&std::abs(r.here.at.x-lift.at.x)<17;
            });
        };
        if(on_board(run))return;
        const auto& d=map.lift_records.at(id-1);
        const int window=2*(d.ends[0]-d.ends[1]);
        const ButtonMask direction=run.here.at.x>target_x?Left:Right;
        const int walk_ticks=std::abs(run.here.at.x-target_x);
        Run wait=run;wait.actors.clear();wait.projectiles={};
        for(int delay=0;delay<=window;++delay) {
            Run motion=wait;
            for(int t=1;t<=walk_ticks+15;++t) {
                preview_motion(map,motion,t<=walk_ticks?direction:0);
                if(motion.mode!=Mode::Castle||motion.here.at.row!=row)break;
                if(on_board(motion)) {
                    feed(delay);feed(std::min(t,walk_ticks),direction);feed(std::max(0,t-walk_ticks));
                    if(!on_board(run))throw std::runtime_error("lift boarding preview diverged in full gameplay");
                    label("boarded native lift");return;
                }
            }
            preview_motion(map,wait,0);
        }
        throw std::runtime_error("no timed approach boards the lift within one cycle");
    }
    void switch_to(Hero hero) {
        if(run.hero==hero)return;
        feed(1);feed(1,Start);feed(menu_ticks);feed(1,hero==Hero::Popolon?Left:Right);
        feed(1,Jump);feed(switch_ticks);
        if(run.hero!=hero||run.mode!=Mode::Castle)throw std::runtime_error("hero switch failed");
    }
    void stand_at(Anchor aim,int tolerance=2) {
        navigate(aim,[&](const Run& s){return s.here.at.row==aim.row&&s.here.at.y==aim.y&&
            std::abs(s.here.at.x-aim.x)<=tolerance&&s.grounded;});
    }
    void door(int slot,Anchor aim) {
        const auto& z=zone();const int world=run.here.world;
        navigate(aim,[&](const Run& s){return s.here.world==world&&s.grounded&&
            z.door_at(layout_variant(map,s),s.here.at,s.terrain)==&z.services.at(slot);});
        feed(1);feed(1,Down);feed(transition_ticks);
        label("door");
    }
    void door(int slot) {
        const auto& z=zone();
        const auto variant=layout_variant(map,run);
        const auto& d=z.services.at(slot);
        for(int row=0;row<=z.height;++row)for(int col=0;col<z.width;++col) {
            if(z.page_id(variant,row,col)!=d.page)continue;
            for(int y=64;y<240;y+=16) for(int dx=0;dx<page_width;dx+=4) {
                const Anchor a{col*page_width+dx,row,y};
                if(z.door_at(variant,a,run.terrain)==&d) {door(slot,a);return;}
            }
        }
        throw std::runtime_error("door slot absent in current matrix: "+std::to_string(slot));
    }
    void equip_first_sword() {
        const auto& z=zone();
        const auto it=std::find_if(z.objects.begin(),z.objects.end(),[](const Object& o){
            return o.at==(Anchor{688,5,176})&&o.id==0x22;
        });
        if(it==z.objects.end())throw std::runtime_error("missing W1 enemy record");
        const auto index=std::size_t(it-z.objects.begin());
        const int price=z.services[3].prices[static_cast<unsigned>(run.hero)];
        for(int n=0;run.coins<price&&n<price+1;++n) {
            navigate({846,5,176},[](const Run& r){return r.here.at.row==5&&r.here.at.x==846&&r.here.at.y==176;});
            const int before=run.coins;
            for(int i=0;i<420&&run.coins==before&&run.mode==Mode::Castle;++i) {
                const auto enemy=std::find_if(run.actors.begin(),run.actors.end(),[&](const Actor& a){return a.record==index;});
                const int goal=enemy==run.actors.end()?800:enemy->x+16;
                ButtonMask dir=run.here.at.x>goal?Left:run.here.at.x<goal-3?Right:0;
                if(run.here.at.x<=goal+4&&run.swing<=1&&!(run.previous&Attack))dir=Left|Attack;
                feed(1,dir);
            }
            if(run.coins==before)throw std::runtime_error("sword purchase: could not earn coin");
        }
        door(3);
        if(run.service!=3)throw std::runtime_error("sword shop did not open");
        feed(1,Jump);feed(1);
        if(!run.has(1))throw std::runtime_error("sword purchase failed");
        label("W1 sword purchased");
    }
    void break_cover(Anchor tile,int face) {
        const auto& z=zone();
        const auto variant=layout_variant(map,run);
        const auto* c=z.cover_at(variant,tile);
        if(!c||(c->phases[0].collision&128))throw std::runtime_error("target overlay has solid base");
        const auto aim=Anchor{tile.x-24*face,tile.row,tile.y+10};
        for(int rep=0;rep<3;++rep) {
            feed(16);
            const auto ray=[&](const Run& s) {
                auto a=s.here.at; a.y-=10; a.x+=24*face;
                return s.face==face&&a.row==tile.row&&a.x/16==tile.x/16&&a.y/16==tile.y/16;
            };
            navigate(aim,ray,60000,true);
            feed(1,Attack);feed(8);
        }
        if(z.collision_at(variant,tile,run.terrain)&128)throw std::runtime_error("cover did not expose collision");
        label("sword cleared cover");
    }
    void fight() {
        const int w=run.here.world;
        const auto& z=zone();
        if(!(run.here.at==z.arena_lobby))throw std::runtime_error("boss lobby not reached");
        if(w==5)switch_to(Hero::Popolon);
        feed(1);feed(1,z.chant[0]==0x40?Jump:Attack);
        for(int i=0;i<z.chant_size;++i) {
            const auto c=z.chant[i];
            const ButtonMask b=(c&128?Jump:0)|(c&64?Attack:0)|(c&16?Start:0)|
                (c&8?Up:0)|(c&4?Down:0)|(c&2?Left:0)|(c&1?Right:0);
            feed(1);feed(1,b);
        }
        if(!run.arena||run.mode!=Mode::Travel)throw std::runtime_error("chant failed");
        feed(transition_ticks+192);
        label("boss awake");
        if(w==5)stand_at({622,z.height,128});
        bool tried_w3_key=false;
        for(int i=0;i<(w==3?6000:2700)&&!run.has(great_key(w))&&run.mode==Mode::Castle;++i) {
            const auto it=std::find_if(run.actors.begin(),run.actors.end(),[&](const Actor& a){return is_boss(w,z.objects[a.record].id);});
            if(it!=run.actors.end()&&it->hp>0) {
                const auto aim=w==5?std::clamp(it->x-24,614,648):it->x-24;
                ButtonMask buttons=w==1?0:run.here.at.x<aim-3?Right:run.here.at.x>aim+3?Left:0;
                if(w!=1&&run.here.at.y-it->y>23&&run.grounded&&!(run.previous&Jump))buttons|=Jump;
                if(!run.grounded&&run.jump_frame>=0&&run.here.at.y-it->y>14)buttons|=Jump;
                if(w==5&&(it->x-run.here.at.x)*run.face<0)buttons=(it->x<run.here.at.x)?Left:Right;
                if(run.swing<=1&&!(run.previous&Attack))buttons|=Attack;
                const auto boss=*it;
                feed(1,buttons);
                if(i%90==0||run.event==Event::Defeat) {
                    label("fight");std::cerr<<"boss before tick hp="<<boss.hp<<" x="<<boss.x<<" y="<<boss.y<<"\n";
                }
            } else {
                if(w==3&&run.key_visible&&run.here.at.y>run.key_y+14&&!tried_w3_key) {
                    tried_w3_key=true;
                    navigate({640,z.height,80},[&](const Run& r){return r.has(great_key(w))||(std::abs(r.here.at.x-640)<=12&&std::abs(r.here.at.y-80)<=8);});
                    continue;
                }
                const auto aim=640;
                feed(1,run.here.at.x<aim?Right:run.here.at.x>aim?Left:0);
            }
        }
        if(!run.has(great_key(w)))throw std::runtime_error("boss or reward not closed");
        label("Great Key picked up");
        feed(transition_ticks);
    }

};
}

namespace {
// Read waypoint legs, but persist only the resulting input masks. A plan
// cannot modify geometry, inventory, hero position, or other Run internals.
void extend(Author& a,const std::filesystem::path& plan) {
    std::ifstream in(plan);
    if(!in)throw std::runtime_error("cannot open route plan");
    std::string line;
    for(unsigned lineno=1;std::getline(in,line);++lineno) {
        std::istringstream row(line.substr(0,line.find('#')));
        std::string action,extra;
        if(!(row>>action))continue;
        const auto require=[&](bool ok) {if(!ok||row>>extra)throw std::runtime_error("invalid plan command");};
        try {
            auto& z=a.zone();
            if(a.run.mode==Mode::Ending)throw std::runtime_error("plan has commands after ending");
            if(action=="hold") {
                int ticks=0,buttons=0;
                require(bool(row>>ticks>>buttons)&&ticks>0&&buttons>=0&&buttons<=255);
                a.feed(ticks,static_cast<uint8_t>(buttons));
            } else if(action=="stand"||action=="cover") {
                Anchor at; int option=0;
                require(bool(row>>at.x>>at.row>>at.y>>option)&&at.x>=0&&at.x<z.width*page_width&&
                        at.row>=0&&at.row<=z.height&&at.y>=hud_height&&at.y<height&&
                        (action=="stand"?(option>=0&&option<=16):(option==-1||option==1)));
                if(action=="stand")a.stand_at(at,option);
                else a.break_cover(at,option);
            } else if(action=="door"||action=="lift"||action=="hero") {
                int n=0,x=0,r=0;
                require(bool(row>>n)&&(action!="lift"||bool(row>>x>>r)));
                if(action=="door"&&n>=0&&std::size_t(n)<z.services.size())a.door(n);
                else if(action=="lift"&&n>=1&&std::size_t(n)<=a.map.lift_records.size()&&x>=0&&x<z.width*page_width&&r>=0&&r<=z.height)a.board_lift(n,x,r);
                else if(action=="hero"&&(n==0||n==1))a.switch_to(static_cast<Hero>(n));
                else throw std::runtime_error("invalid plan argument");
            } else if(action=="fight"||action=="status") {
                require(true);
                if(action=="fight")a.fight();
                else a.label("plan checkpoint");
            } else throw std::runtime_error("unknown plan command");
            if(a.run.mode==Mode::Dead)throw std::runtime_error("hero died while extending route");
        } catch(const std::exception& e) {
            throw std::runtime_error("plan line "+std::to_string(lineno)+": "+e.what());
        }
    }
    if(!in.eof())throw std::runtime_error("route plan read failed");
}
void route_w1(Author& a) {
    for(Anchor p:{Anchor{328,4,128},{414,4,80},{360,3,224},{554,4,80},{712,4,128},
                 {712,4,176},{624,5,80},{648,5,128},{648,5,176},{880,5,176}})a.stand_at(p);
    a.equip_first_sword();a.door(2);a.fight();
    for(int x:{920,936})for(int y:{216,200})a.break_cover({x,5,y},1);
    for(Anchor p:{Anchor{984,5,224},{984,5,128},{1096,5,128},{1096,5,80}})a.stand_at(p);
    a.navigate({984,4,224},[](const Run& r){return r.here.at.row==4&&r.here.at.x>=978&&r.here.at.x<=989;});
    a.stand_at({906,4,176});a.stand_at({907,4,80});
    for(int x:{888,872,856})for(int y:{72,56})a.break_cover({x,4,y},-1);
    for(Anchor p:{Anchor{824,4,224},{650,4,224},{648,4,176},{712,4,128},{650,4,80},
                 {680,3,224},{646,3,224},{648,3,176},{711,3,176},{711,3,128},
                 {328,3,128},{328,3,176},{388,3,176},{388,3,224},{470,4,128}})a.stand_at(p);
    a.door(0);
}
void castle_to_w2(Author& a) {
    for(Anchor p:{Anchor{1736,6,128},{1758,6,176},{1608,6,224},{1308,6,224},
                 {1310,6,176},{1398,6,128},{1384,6,80},{1512,5,224},
                 {1288,5,176},{1310,5,128},{1256,5,80},{1256,4,224},
                 {1160,4,224},{1160,4,176},{976,4,176}})a.stand_at(p);
    for(int x:{952,936})for(int y:{168,152})a.break_cover({x,4,y},-1);
    for(Anchor p:{Anchor{836,4,176},{838,4,128},{759,4,128}})a.stand_at(p);
    a.switch_to(Hero::Popolon);a.board_lift(1,641,4);
    a.navigate({599,4,176},[](const Run& r){return r.grounded&&r.here.at.row==4&&r.here.at.y==176&&
        std::abs(r.here.at.x-599)<=3;},100000,false,true);
    a.stand_at({560,4,224});
    for(int x:{504,488,472,456})for(int y:{216,200})a.break_cover({x,4,y},-1);
    for(Anchor p:{Anchor{424,4,224},{424,4,128},{392,4,80}})a.stand_at(p);
    a.navigate({392,3,224},[](const Run& r){return r.here.at.row==3&&r.here.at.x>=386&&r.here.at.x<=397;});
    for(Anchor p:{Anchor{393,3,176},{316,3,176},{300,3,128},{326,3,80}})a.stand_at(p);
    a.door(2);
}
void castle_w3_approach(Author& a) {
    for(Anchor p:{Anchor{350,3,176},{392,3,176}})a.stand_at(p);
    a.navigate({392,4,80},[](const Run& r){return r.here.at.row==4&&std::abs(r.here.at.x-392)<=3&&r.here.at.y==80&&r.grounded;});
    for(Anchor p:{Anchor{424,4,128},{424,4,224}})a.stand_at(p);
    for(int x:{456,472,488,504})for(int y:{216,200})a.break_cover({x,4,y},1);
    for(Anchor p:{Anchor{560,4,224},{599,4,176}})a.stand_at(p);
    a.switch_to(Hero::Popolon);a.board_lift(1,641,4);
    a.navigate({713,4,128},[](const Run& r){return r.here.at.row==4&&r.here.at.y==128&&std::abs(r.here.at.x-713)<=3&&r.grounded;},100000,false,true);
    for(Anchor p:{Anchor{836,4,176},{906,4,176}})a.stand_at(p);
    for(int x:{936,952})for(int y:{168,152})a.break_cover({x,4,y},1);
    for(Anchor p:{Anchor{1160,4,176},{1160,4,128},{1288,4,128},{1408,4,80}})a.stand_at(p);
    for(Anchor p:{Anchor{1678,4,80},{1720,4,80},{1828,4,80},{1884,4,80}})a.stand_at(p);
    a.stand_at({1892,4,80},0);
    a.feed(65,Right|Jump); // from the decoded left lip to the lower right ledge
    for(Anchor p:{Anchor{1960,4,128},{2152,4,128},{2152,4,80},{2288,4,80}})a.stand_at(p);
    for(int x:{2344,2360,2376,2392})for(int y:{72,56})a.break_cover({x,4,y},1);
    a.stand_at({2504,4,80});
    a.navigate({2504,3,224},[](const Run& r){return r.here.at.row==3&&r.here.at.x>=2500&&r.here.at.x<=2510;});
}
void w2_to_castle(Author& a) {
    for(Anchor p:{Anchor{1896,3,176},{1990,3,176},{1992,3,128},{1992,3,80}})a.stand_at(p);
    // Make the top-of-playfield jump explicit: the coarse grid cannot rank
    // the airborne portion whose foot rises above y=$30.
    a.navigate({1920,3,80},[](const Run& r){return r.here.at==Anchor{1920,3,80}&&r.grounded;});
    a.feed(45,Left|Jump);
    for(Anchor p:{Anchor{1832,3,80},{1832,2,176},{1916,2,128},{1930,2,80},
                 {2024,2,80},{2024,1,224},{1928,1,176}})a.stand_at(p);
    a.door(0);
}
}

int main(int argc,char** argv) {
    const bool resume=argc==6&&std::string_view(argv[3])=="--resume";
    const bool planned=argc==6&&std::string_view(argv[3])=="--extend";
    if(argc!=3&&argc!=4&&!resume&&!planned) {
        std::cerr<<"usage: galious_fc_route_solver ROM NEW_OUTPUT_DIRECTORY [INPUT_TAPE_TO_VERIFY | --resume LEG INPUT_TAPE | --extend INPUT_TAPE PLAN]\n";
        return 2;
    }
    try {
        const std::filesystem::path output=argv[2];
        if(!std::filesystem::create_directory(output))throw std::runtime_error("output directory must not exist");
        const auto media=rom::import_media(output,argv[1]);
        const auto cached=rom::load_media(output);
        if(!media.map||!cached.map)throw std::runtime_error("the pinned ROM must provide the native map");
        const auto& map=*media.map;
        if(argc==4) {
            std::ofstream witness(output/"ticks.txt");
            const auto r=route::verify(map,*cached.map,route::read(argv[3]),output,&witness);
            witness.close();
            if(!witness)throw std::runtime_error("could not finalize replay witness");
            route::print_report(r);
            return route::complete(r)?0:1;
        }
        Author a(map);
        std::string_view leg="new";
        if(resume||planned) {
            if(resume)leg=argv[4];
            a.tape=route::read(planned?argv[4]:argv[5]);
            a.run=route::verify(map,*cached.map,a.tape,output).run;
            a.label("resumed frozen inputs");
            if(resume&&leg!="castle-to-w2"&&leg!="w2"&&leg!="w2-return"&&leg!="castle-to-w3"&&leg!="w3-door")throw std::runtime_error("unknown resume leg");
        }
        try {
            if(planned)extend(a,argv[5]);
            else {
                if(leg=="new") {a.prefix(output/"checkpoint.fc1");route_w1(a);leg="castle-to-w2";}
                if(leg=="castle-to-w2") {
                    if(a.run.here.world||!a.run.has(great_key(1)))throw std::runtime_error("W1 return required for castle-to-w2 leg");
                    castle_to_w2(a);leg="w2";
                }
                if(leg=="w2") {
                    if(a.run.here.world!=2||!(a.run.here.at==a.zone().start))throw std::runtime_error("W2 entry required for W2 leg");
                    a.switch_to(Hero::Aphrodite);a.door(2);a.fight();leg="w2-return";
                }
                if(leg=="w2-return") {
                    if(a.run.here.world!=2||!a.run.has(great_key(2)))throw std::runtime_error("W2 key required for W2 return");
                    w2_to_castle(a);
                }
                if(a.run.mode!=Mode::Castle||a.run.here.world!=0||!a.run.has(great_key(2)))
                    throw std::runtime_error("W2 castle return required for castle-to-w3 leg");
                if(leg!="w3-door")castle_w3_approach(a);
                for(int w=3;w<=5;++w) {
                    if(a.run.here.world!=0)throw std::runtime_error("castle return not reached");
                    a.door(w);a.door(2);a.fight();if(w!=5)a.door(0);
                }
                a.door(5);
            }
        } catch(const std::exception& e) {a.label("stopped");std::cerr<<e.what()<<'\n';}
        const auto r=route::verify(map,*cached.map,a.tape,output);
        if(r.run.fields()!=a.run.fields())throw std::runtime_error("verified tape differs from authoring run");
        const bool complete=route::complete(r);
        const auto file=output/(complete?"campaign.inputs":"prefix.inputs");
        route::write(file,a.tape);
        route::print_report(r);
        std::cout<<file<<'\n';
        return complete?0:1;
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
