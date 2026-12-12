// New small, long and mixed targets. No imported dynamics or broad-phase.
#include "pair_tape.hpp"
#include <chrono>
#include <cmath>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using namespace prp_tape;
constexpr double h=.125;
struct Rng {
    std::uint32_t x=0xbe3a4c11U;
    double u() {x^=x<<13;x^=x>>17;x^=x<<5;return double(x)/0x1p31-1.;}
};
struct Count {Word calls{},history{},errors{},raw{},rows{},nanos{};};
constexpr std::array<IVec3,4> dims{{{6,3,7},{8,4,5},{9,3,11},{15,2,5}}};

std::vector<CollisionShape> shapes() {
    std::vector<CollisionShape> shapes;
    for(IVec3 d:dims) {
        BrickMap m(d,h);
        for(int x=0;x<d.x;++x)for(int y=0;y<d.y;++y)for(int z=0;z<d.z;++z) {
            if((x<2 && z<2) || (z==d.z-1 && x%4==1))continue;
            if((x+13*y+7*z)%17==4)continue;
            m.setVoxel(x,y,z,1);
        }
        shapes.emplace_back(m,CollisionFieldBuild::ReuseHalosAndTreeBounds);
    }
    return shapes;
}

void compare(const std::vector<CollisionShape>& input,std::ofstream& out,bool raw) {
    using Clock=std::chrono::steady_clock;
    std::array<Count,3> counts{};
    Rng rng;
    std::vector<Contact> pool;
    for(auto [i,j]:std::array<std::pair<int,int>,6>{{{0,1},{3,2},{2,0},{1,1},{1,3},{2,2}}}) {
        auto& c=counts[(i>1)+(j>1)];
        std::array<ManifoldHistory,2> hints{};
        for(auto& hist:hints)hist.match_distance_m=.05*h;
        for(unsigned k=0;k<96;++k) {
            const double angle=k%7?(.081*rng.u()):0;
            const double side=k%5?.5*rng.u():1.;
            const double gap=k%8?.112*rng.u():0;
            const auto x=(dims[i].x-dims[j].x)*.5+side;
            const auto z=(dims[i].z-dims[j].z)*.5+.7*rng.u();
            const Vec3 shift{x*h,(dims[i].y+gap)*h,z*h};
            const Transform a=k%3?Transform{}:Transform{{13.,-8.,6.},axisAngle({1,-2.,.5},.61)};
            const Transform b{a.apply(shift),a.rotation*axisAngle({-.3,2,1.1},angle)};
            const CollisionBodyView v{&input[i],a},w{&input[j],b};
            for(int rev=0;rev<=1;++rev) {
                auto& hist=hints[rev];
                const auto* prior=hist.previous.count?&hist:nullptr;
                c.history+=prior!=nullptr;
                NarrowphaseStats s{};
                ContactManifold m{};
                std::string error;
                pool.clear();
                auto t=Clock::now();
                try {
                    m=collide(rev?w:v,rev?v:w,.25*h,s,.05*h,raw?&pool:nullptr,prior);
                }catch(const std::runtime_error& e) {
                    error=e.what();
                    demand(error.starts_with("MANIFOLD_PENETRATING_BUCKET_OVERFLOW"),"wrong exception");
                    ++c.errors;
                }
                c.nanos+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();
                hist.previous=m;
                ++c.calls;c.raw+=s.candidate_contacts;c.rows+=m.count;
                demand(s.sdf_queries==s.scalar_field_probes+s.full_field_probes,"field accounting");
                write(out,std::array<Word,8>{k,Word(rev),m.count,error.size(),s.patch_search_limit_hits,
                                              s.optimized_patches,s.first_invalid_feature,s.first_invalid_reverse});
                out.write(error.data(),static_cast<std::streamsize>(error.size()));
                write(out,semantic(s));
                write(out,std::array<Word,7>{bits(s.first_invalid_query.x),bits(s.first_invalid_query.y),
                      bits(s.first_invalid_query.z),bits(s.first_invalid_distance),Word(s.first_invalid_status),
                      bits(s.max_manifold_history_area_budget_m2),pool.size()});
                for(unsigned q=0;q<m.count;++q)write(out,encode(m.contacts[q]));
                for(const auto& q:pool)write(out,encode(q));
            }
        }
    }
    for(const auto& c:counts) {
        demand(c.calls==384 && c.history>0 && c.rows>0 && c.raw>0 && c.nanos>0,"insufficient coverage");
        std::cout<<c.calls<<' '<<c.history<<' '<<c.errors<<' '<<c.raw<<' '<<c.rows<<' '<<c.nanos<<'\n';
    }
}
}
int main(int argc,char** argv)try {
    demand(argc==3 && (std::string_view(argv[1])=="raw"||std::string_view(argv[1])=="time"),"raw|time output");
    auto batch=shapes();
    std::ofstream out(argv[2],std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    compare(batch,out,std::string_view(argv[1])=="raw");
    out.close();
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
