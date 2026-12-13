#include "player.hpp"

#include <algorithm>
#include <chrono>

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
    sim_.reset();
    effects_.clear();
    playback_=false;
    cursor_=0;
    actions_.clear();
}

void Player::replay() {
    sim_.reset();
    effects_.clear();
    cursor_=0;
    playback_=!actions_.empty();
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
