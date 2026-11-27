#include "mobile_controls.hpp"
#include <cstdlib>
#include <iostream>

using namespace galious;
void require(bool ok, const char* message) { if (!ok) {std::cerr<<message<<'\n';std::exit(1);} }

bool inside(Rect outer, Rect inner) {
    return inner.x>=outer.x && inner.y>=outer.y && inner.x+inner.w<=outer.x+outer.w && inner.y+inner.h<=outer.y+outer.h;
}
void layout(Rect safe, double ratio, bool separated) {
    const auto l=mobile_layout(safe,ratio);
    const Rect v{l.canvas.x,l.canvas.y,l.canvas.w,l.canvas.h};
    require(l.canvas.scale>=1 && v.w==width*l.canvas.scale && v.h==height*l.canvas.scale,"integer scaling");
    require(inside(safe,v) && v.x==safe.x+(safe.w-v.w)/2,"safe area and centering");
    uint16_t bits=0;
    for (const auto& b : l.buttons) {
        const auto r=b.rect;
        require(inside(safe,r) && r.w>0 && r.w==r.h,"control outside safe area");
        require(mobile_hit(l,r.x+r.w/2,r.y+r.h/2)==b.bit,"visible control must match its hit box");
        require(!(bits&b.bit),"duplicate mapping"); bits|=b.bit;
        if (separated) require(r.x+r.w<=v.x || r.x>=v.x+v.w || r.y>=v.y+v.h,"expected black-bar control");
    }
    require(bits==0x1ff,"missing gameplay mapping");
    require(mobile_hit(l,safe.x-1,safe.y)==0,"unsafe touch");
}
int main() {
    layout({186,0,2250,1143},3,true);
    layout({0,186,1206,2334},3,true);
    layout({0,24,2048,1460},2,false);
    layout({18,0,610,400},1,false);
    MobileTouches t;
    using P=MobileTouches::Phase;
    t.event(P::Begin,1,1,Right);
    t.event(P::Begin,1,2,Jump);
    require(t.consume()==(Right|Jump) && t.consume()==(Right|Jump),"simultaneous held run/jump");
    t.event(P::Move,1,1,Up);
    require(t.consume()==(Up|Jump),"slide D-pad to another direction");
    t.event(P::End,1,2,0);
    t.event(P::Begin,2,1,Attack);
    t.event(P::End,2,1,0);
    require(t.consume()==(Up|Attack) && t.consume()==Up,"fast tap retained for one tick; device ID matters");
    t.event(P::Begin,1,3,Up);
    t.event(P::End,1,1,0);
    require(t.consume()==Up,"releasing one finger does not release another");
    t.clear(); t.event(P::Move,1,3,Right);
    require(t.consume()==0,"ignore stale touches after resize/background");
    t.event(P::Begin,1,4,mobile_select);
    t.event(P::End,1,4,0);
    require(t.consume()==mobile_select && t.consume()==0,"Select edge outside gameplay bits");
    std::cout<<"safe landscape/portrait layouts, multitouch, holds, taps, motion and reset passed\n";
}
