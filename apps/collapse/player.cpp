#include "player.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <stdexcept>
#ifndef __EMSCRIPTEN__
#include <fstream>
#endif

namespace voxics::game {
void Sounds::read(std::span<const Event> events) {
    for(const auto& e:events) {
        switch(e.type) {
        case Event::Impact:
            impact+=e.strength*.11;
            break;
        case Event::Crush:
        case Event::Cut:
            crush+=.62;
            break;
        case Event::Crack:
        case Event::Release:
            shards+=.12;
            break;
        }
    }
}

Player::Player(const Building& b,unsigned workers):sim_(b,Config{workers}) {}
void Player::reset() {
    actions_.clear();
    replay();
}

void Player::replay() {
    sim_.reset();
    effects_.clear();
    cursor_=missed_=0;
    playback_=!actions_.empty();
}

#ifndef __EMSCRIPTEN__
std::string readPlan(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in) throw std::runtime_error("Cannot open the .yard plan");
    auto n=in.tellg();
    if(n<=0 || n>std::streamoff(planBytes)) throw std::runtime_error("Use a nonempty plan up to 64 KiB");
    std::string text(size_t(n),'\0');
    in.seekg(0);
    if(!in.read(text.data(),n)) throw std::runtime_error("Could not read the .yard plan");
    return text;
}
#endif

std::string Player::plan() const {
    if(actions_.empty()) throw std::runtime_error("Make a cut first");
    std::string text="VOXICS-Y04 1\n# tick at 60 Hz    piece ID\n";
    for(auto [tick,id]:actions_)
        text+=std::to_string(tick)+" "+std::to_string(id)+"\n";
    return text;
}

void Player::loadPlan(std::string_view source) {
    if(source.size()>planBytes) throw std::runtime_error("Use a .yard plan up to 64 KiB");
    if(source.starts_with("\xef\xbb\xbf")) source.remove_prefix(3);
    std::vector<Input> tape;
    bool header=false;
    size_t line=0;
    while(!source.empty()) {
        ++line;
        auto row=source.substr(0,source.find('\n'));
        source.remove_prefix(std::min(row.size()+1,source.size()));
        row=row.substr(0,row.find('#'));
        auto token=[&]{
            auto begin=row.find_first_not_of(" \t\r");
            row.remove_prefix(std::min(begin,row.size()));
            auto word=row.substr(0,row.find_first_of(" \t\r"));
            row.remove_prefix(word.size());
            return word;
        };
        auto first=token();
        if(first.empty()) continue;
        auto second=token();
        auto error=[&](const char* reason){
            return std::runtime_error("Plan line "+std::to_string(line)+". "+reason);
        };
        if(!token().empty()) throw error("Expected two fields");
        if(!header) {
            if(first!="VOXICS-Y04" || second!="1") throw error("Expected VOXICS-Y04 1");
            header=true;
            continue;
        }
        auto number=[](std::string_view word,auto& dest){
            if(word.empty() || word.front()<'0' || word.front()>'9') return false;
            auto end=word.data()+word.size();
            auto [p,ec]=std::from_chars(word.data(),end,dest);
            return p==end && ec==std::errc{};
        };
        Input edit;
        if(!number(first,edit.tick) || !number(second,edit.id)) throw error("Use a tick and piece ID");
        if(size_t(edit.id)>=sim_.bodies().size()) throw error("Unknown piece ID");
        if(!tape.empty() && edit.tick<=tape.back().tick) throw error("Ticks must increase");
        if(tape.size()>=2048) throw error("Too many cuts");
        tape.push_back(edit);
    }
    if(tape.empty()) throw std::runtime_error("The plan has no cuts");
    // Only a complete, valid file may replace an in-progress attempt.
    actions_=std::move(tape);
    replay();
}

StepReport Player::advance(int steps,int edit,Snapshot& frame) {
    using Clock=std::chrono::steady_clock;
    StepReport report;
    auto start=Clock::now();
    for(int k=0;k<steps;++k) {
        int id=k==0?edit:-1;
        if(id>=0 && id<int(sim_.bodies().size()) && sim_.bodies()[id].visible()) {
            if(playback_) actions_.resize(cursor_);
            playback_=false;
            actions_.push_back({sim_.tick(),id});
        } else if(playback_ && actions_[cursor_].tick==sim_.tick()) {
            id=actions_[cursor_++].id;
            // With edited timings a piece can already have fractured, or
            // a child might not yet exist. Never silently retarget an edit.
            if(!sim_.bodies()[id].visible()) {++missed_;id=-1;}
            if(cursor_==actions_.size()) playback_=false;
        } else id=-1;
        auto t=Clock::now();
        auto m=sim_.step(id);
        report.physics_ms+=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        report.metrics=m;
        effects_.update(sim_);
        report.sounds.read(sim_.events());
    }
    frame.capture(sim_,effects_);
    report.effects_ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count()-report.physics_ms;
    return report;
}

int Player::pick(const Scenery& scene,const View& view,double x,double y) const {
    Vec3 direction=view.ray(x,y);
    double nearest=1.e6;
    int best=-1;
    // The windows and trim are skins. Pick their actual visible surface,
    // including the striped access plates on the pier joints.
    for(int id=0;id<int(scene.skins.size());++id) {
        const auto pose=skinPose(sim_,id);
        if(!pose.visible()) continue;
        Vec3 origin=pose.from_rest.inverse(view.eye);
        Vec3 ray=inverseRotate(pose.from_rest.rotation,direction);
        for(const auto& face:scene.skins[id]) {
            if(face.fragile && effects_.broken(id)) continue;
            Vec3 n=cross(face.u,face.v);
            double denominator=dot(n,ray);
            if(denominator>=-1e-12) continue;
            double t=dot(face.center-origin,n)/denominator;
            if(t<.17 || t>=nearest) continue;
            Vec3 point=origin+ray*t-face.center;
            double u=dot(point,cross(face.v,n)),v=dot(point,cross(n,face.u));
            if(std::abs(u)>lengthSquared(n) || std::abs(v)>lengthSquared(n) ||
               (face.triangle && u+v>0)) continue;
            nearest=t;
            best=id;
            if(face.joint>=0 && pose.phase==Phase::Fixed &&
               sim_.bodies()[face.joint].phase==Phase::Fixed) best=face.joint;
        }
    }
    return best;
}
} // namespace voxics::game
