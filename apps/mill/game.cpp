#include "game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace voxics::millgame {

// Only input samples. No body IDs, poses, link failures or release times.
Tape demonstration() {
    return {
        {150,{{3.9,10.6,3.7},{0,0,1},2.1}}, {300,{{1.2,2.,3.7},{0,0,1},2.45}},
        {450,{{3.65,5.9,3.7},{0,0,1},1.7}}, {600,{{6.5,12.4,3.7},{0,0,1},2.85}},
        {750,{{4.,8.1,.4},{0,0,1},2.6}}, {900,{{-4.,9.4,3.7},{0,0,1},1.6}},
        {1050,{{-1.3,6.6,2.3},{0,0,1},2.9}}, {1200,{{-2.2,5.,-1.6},{0,0,1},3.3}},
        {1350,{{-5.,3.4,3.7},{0,0,1},2.75}}, {1500,{{-7.,1.,1},{-1,0,0},2.7}}
    };
}
Tape parseTape(std::string_view text) {
    if(text.size()>1024*1024) throw std::invalid_argument("mill take exceeds 1 MiB");
    std::istringstream source{std::string(text)};
    source.imbue(std::locale::classic());
    std::string line;
    auto read=[&] {
        if(!std::getline(source,line)) return false;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        return true;
    };
    if(!read() || line!="VOXICS-MILL 1") throw std::invalid_argument("not a mill take");
    Tape tape;
    while(read()) {
        if(line.empty() || line[0]=='#') continue;
        std::istringstream s(line);
        s.imbue(std::locale::classic());
        Action a{};
        auto& p=a.edit.point;
        auto& n=a.edit.normal;
        auto& r=a.edit.radius;
        std::string extra;
        if(!(s>>a.tick>>p.x>>p.y>>p.z>>n.x>>n.y>>n.z>>r) || (s>>extra) ||
           !finite(p)||!finite(n)||!std::isfinite(r)||lengthSquared(n)>1.01 ||
           r<.08||r>5 || lengthSquared(p)>1.e6 || a.tick>60*60*24 ||
           (!tape.empty() && a.tick<=tape.back().tick))
            throw std::invalid_argument("invalid mill edit "+std::to_string(tape.size()+1));
        tape.push_back(a);
    }
    if(tape.empty()) throw std::invalid_argument("empty mill take");
    return tape;
}

std::string writeTape(const Tape& tape) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<"VOXICS-MILL 1\n"<<std::setprecision(17);
    for(auto [tick,e]:tape) {
        auto p=e.point,n=e.normal;
        s<<tick<<' '<<p.x<<' '<<p.y<<' '<<p.z<<' '<<n.x<<' '<<n.y<<' '<<n.z<<' '<<e.radius<<'\n';
    }
    return s.str();
}
Player::Player(const Site& model,unsigned workers,bool prepareReleases,bool brittleGlass):
    world_(model,{.workers=workers,.prepareReleases=prepareReleases,.brittleGlass=brittleGlass}) {}
void Player::reset(Tape tape) {
    world_.reset();
    tape_=std::move(tape);
    cursor_=0;
}
void Player::replay() {reset(tape_);}
Step Player::advance(int count,std::optional<Edit> input,Frame& frame,std::function<void()> onPublication,
                     std::function<void()> onChips,std::function<void()> onSurfaces) {
    using Clock=std::chrono::steady_clock;
    auto t=Clock::now();
    Step result{};
    result.steps=count;
    Publication publication{frame,std::move(onPublication),0.,std::move(onChips),std::move(onSurfaces)};
    for(int i=0;i<count;++i) {
        if(i==0 && input) {
            // Intervening in a replay branches from the current pose.
            tape_.resize(cursor_);
            tape_.push_back({world_.tick(),*input});
        }
        Edit e{};
        if(pending() && tape_[cursor_].tick==world_.tick()) {
            result.last=tape_[cursor_++];
            e=result.last->edit;
        }
        result.metrics=world_.step(e,publication.ready && i+1==count?&publication:nullptr);
        if(e.radius>0 && !result.metrics.removed) ++result.misses;
    }
    auto now=Clock::now();
    result.physics=std::chrono::duration<double,std::milli>(now-t).count();
    if(publication.ready) {
        result.snapshot=publication.snapshotMs;
        result.physics-=result.snapshot;
    } else {
        world_.capture(frame);
        result.snapshot=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
    }
    return result;
}

void Controls::scale(int direction) {
    radius=std::clamp(std::round((radius+direction*.2)*20)/20.,.2,4.8);
}
void Controls::orbit(double dx,double dy) {
    camera.yaw-=dx*.006;
    camera.pitch=std::clamp(camera.pitch+dy*.005,0.,1.55);
}
void Controls::zoom(double amount) {
    camera.distance=std::clamp(camera.distance*std::exp(-amount*.105),15.,76.);
}
void Controls::pan(double dx,double dy,int h) {
    View view(camera,h,h);
    Vec3 focus=camera.focus-(view.right*dx+view.down*dy)*(camera.distance/view.focal);
    camera.focus=min({10.5,14.,5.},max({-8.5,1.4,-5.},focus));
}
void Controls::home() {camera=Controls{}.camera;}
void Controls::aim(const Frame& frame,double x,double y,int w,int h) {
    hit={};
    hover=Tool::None;
    if(help || x<0 || x>=w || y<0 || y>=h) return;
    if(visible) hover=toolAt(int(x),int(y),w,h);
    if(hover!=Tool::None) return;
    View v(camera,w,h);
    hit=frame.pick(v.eye,v.ray(x,y));
}
} // namespace voxics::millgame
