// Read-only diagnosis of frozen attempt 2. This does not alter physics.
// Build: c++ -O3 -DNDEBUG -std=c++20 -ffp-contract=off -Iinclude -Itests \
//   reports/cycle2-attempt2-pair-diagnosis.cpp build/brickmap.o build/collision.o build/world.o \
//   -o /tmp/voxics_cycle2_attempt2_diagnosis
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle2_pair.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>
using namespace voxics;
namespace {
constexpr std::array<IVec3,6> offsets{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
struct Face { Vec3 lo{},hi{}; unsigned direction{}; };
struct ExactBoundary {
    const BrickMap& map;
    std::vector<Face> faces;
    explicit ExactBoundary(const BrickMap& m):map(m) {
        const double h=map.voxelSize();
        for(IVec3 p:map.solidVoxels())for(unsigned d=0;d<6;++d) {
            if(map.occupied(p+offsets[d]))continue;
            Vec3 lo{p.x*h,p.y*h,p.z*h},hi=lo+Vec3{h,h,h};
            const unsigned axis=d/2;
            lo[axis]=hi[axis]=(p[axis]+(d%2==0?1:0))*h;
            faces.push_back({lo,hi,d});
        }
    }
    bool inside(Vec3 p)const {
        const double h=map.voxelSize();
        return map.occupied({static_cast<int>(std::floor(p.x/h)),static_cast<int>(std::floor(p.y/h)),static_cast<int>(std::floor(p.z/h))});
    }
    double signedDistance(Vec3 p)const {
        double squared=std::numeric_limits<double>::infinity();
        for(const Face& face:faces) {
            const Vec3 delta=max(max(face.lo-p,p-face.hi),Vec3{});
            squared=std::min(squared,lengthSquared(delta));
        }
        return (inside(p)?-1.0:1.0)*std::sqrt(squared);
    }
    std::optional<double> firstBoundary(Vec3 p,Vec3 direction,bool exiting)const {
        double minimum=std::numeric_limits<double>::infinity();
        for(const auto& f:faces) {
            const unsigned axis=f.direction/2,u=(axis+1)%3,v=(axis+2)%3;
            const double normal_component=f.direction%2==0?1.0:-1.0;
            const double cosine=direction[axis]*normal_component;
            if(exiting?cosine<=1e-14:cosine>=-1e-14)continue;
            const double t=(f.lo[axis]-p[axis])/direction[axis];
            if(t<0)continue;
            const Vec3 q=p+direction*t;
            if(q[u]>=f.lo[u]-1e-12 && q[u]<=f.hi[u]+1e-12
               && q[v]>=f.lo[v]-1e-12 && q[v]<=f.hi[v]+1e-12)minimum=std::min(minimum,t);
        }
        if(!std::isfinite(minimum))return std::nullopt;
        return minimum;
    }
};
void vec(Vec3 p){std::cout<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
}
int main() {
    try {
        using namespace cycle2_fixture;
        WorldConfig config;config.gravity={};config.sleep_enabled=false;config.friction=.7;
        World world(config);
        const auto ia=world.addBody(mapA(),pose_a),ib=world.addBody(mapB(),pose_b);
        double tick1=0;
        for(int tick=1;tick<=60;++tick) {
            world.step();
            if(tick==1)tick1=validateDynamicOverlap(world).max_overlap;
        }
        const double final_sat=validateDynamicOverlap(world).max_overlap;
        require(std::abs(tick1-.027915606156747)<1e-12,"tick one differs from frozen attempt 2");
        require(std::abs(final_sat-.02551460274255718)<1e-12,"final SAT differs from frozen attempt 2");
        const Body& a=world.body(ia);const Body& b=world.body(ib);
        const ExactBoundary ea(a.map),eb(b.map);
        NarrowphaseStats stats;
        const auto contacts=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
        require(contacts.count==4,"final contact count differs from frozen attempt 2");
        std::cout<<std::setprecision(17)<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\"5a2515cfa6a7a8bc8dea2c6c93c375ec51766358\",\n"
          <<"\"unchanged_replay_ticks\":60,\"final_state_hash\":\""<<world.stateHash()<<"\",\"tick1_sat_m\":"<<tick1
          <<",\"final_sat_m\":"<<final_sat<<",\"position_slop_m\":0.0125,\n\"contacts\":[\n";
        for(unsigned i=0;i<contacts.count;++i) {
            if(i)std::cout<<",\n";
            const auto& c=contacts.contacts[i];const bool reverse=(c.feature_id>>63)!=0;
            const Body& source=reverse?b:a;const Body& target=reverse?a:b;
            const auto& exact=reverse?ea:eb;
            const Vec3 source_local=reverse?c.local_b:c.local_a;
            const Vec3 p=target.gridTransform().inverse(source.gridTransform().apply(source_local));
            const auto q=target.shape->querySdf(p);
            require(q.status==SdfStatus::Valid,"retained source has invalid SDF");
            const double exact_distance=exact.signedDistance(p);
            const Vec3 linearized_anchor=p-q.normal_local*q.distance;
            const auto anchor_q=target.shape->querySdf(linearized_anchor);
            const bool inside=exact_distance<0;
            const Vec3 ray_direction=q.normal_local*(inside?1.0:-1.0);
            const auto ray=exact.firstBoundary(p,ray_direction,inside);
            std::cout<<"{\"index\":"<<i<<",\"feature\":\""<<c.feature_id<<"\",\"source_body\":"<<source.id<<",\"target_body\":"<<target.id
              <<",\"source_local\":";vec(source_local);std::cout<<",\"target_local\":";vec(p);
            std::cout<<",\"field_normal_target_local\":";vec(q.normal_local);
            std::cout<<",\"raw_phi_m\":"<<q.field_value<<",\"gradient_magnitude\":"<<length(q.field_gradient)
              <<",\"linearized_phi_over_gradient_m\":"<<q.distance<<",\"contact_separation_m\":"<<c.separation
              <<",\"exact_nearest_boundary_signed_distance_m\":"<<exact_distance
              <<",\"linearized_anchor_raw_phi_m\":"<<anchor_q.field_value
              <<",\"linearized_anchor_exact_signed_distance_m\":"<<exact.signedDistance(linearized_anchor)
              <<",\"exact_boundary_projection_signed_distance_m\":";
            if(ray) {
                const Vec3 hit=p+ray_direction*(*ray);
                std::cout<<(inside?-*ray:*ray)<<",\"boundary_hit_target_local\":";vec(hit);
                std::cout<<",\"field_phi_at_exact_boundary_hit_m\":"<<target.shape->querySdf(hit).field_value
                  <<",\"exact_signed_distance_at_hit_m\":"<<exact.signedDistance(hit);
            } else std::cout<<"null";
            std::cout<<'}';
        }
        std::cout<<"\n]}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"diagnosis failed: "<<e.what()<<'\n';return 1;}
}
