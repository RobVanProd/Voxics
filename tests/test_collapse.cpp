#include "collapse_oracle.hpp"
#include "voxics/lab/collapse/targets.hpp"
#include "../src/lab/collapse/contact.hpp"
#include "../src/lab/collapse/dynamics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string_view>

using namespace voxics;
using namespace voxics::lab::collapse;
namespace {
void require(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }

void checkSeparators() {
    using namespace collision;
    // Feed every possible cached separator into a new pose, even where
    // the prior pair was unrelated. Only a fresh separating test can
    // reject. Contact order, witnesses and signed gaps must stay exact.
    std::array<Shape,2> a,b;
    auto cuboids=std::array<Cuboid,2>{{{{-.32,.1,0},{.31,.16,.68}},{{.24,0,0},{.25,.34,.37}}}};
    int intersections=0,rejections=0;
    for(int step=0;step<400;++step) {
        const auto qa=axisAngle(normalized(Vec3{.15,1.,.23}),step*.012);
        const auto qb=step%5?axisAngle(normalized(Vec3{1.,.5,-.11}),step*.037):qa;
        for(int i=0;i<2;++i) {
            a[i]=transform(cuboids[i],{},qa);
            b[i]=transform(cuboids[i],{1.1*std::sin(step*.035),.39,.8*std::cos(step*.044)},qb);
        }
        Patch ref;
        Hints cold{};
        discover(ref,a,b,.009,cold);
        if(ref.count) ++intersections; else ++rejections;
        for(int feature=0;feature<15;++feature) {
            Patch actual;
            actual.count=8;
            Hints hints;
            hints.fill(static_cast<unsigned char>(feature));
            discover(actual,a,b,.009,hints);
            require(ref.count==actual.count,"cached hint changed contact count");
            for(int i=0;i<actual.count;++i) {
                auto x=ref.hits[i],y=actual.hits[i];
                require(x.point==y.point && x.normal==y.normal && x.gap==y.gap,
                        "cached hint changed contact data");
            }
        }
    }
    require(intersections && rejections,"missing SAT test coverage");
}


void checkRotation() {
    auto q=axisAngle({1.,-.2,.5},.65);
    auto axis=normalized(Vec3{-3,1,7});
    for(int i=0;i<=10000;++i) {
        auto angle=axis*(i/10001.);
        auto a=detail::rotateStep(q,angle);
        auto b=integrateRotation(q,angle);
        require(std::max({std::abs(a.w-b.w),std::abs(a.x-b.x),std::abs(a.y-b.y),
                          std::abs(a.z-b.z)})<2.e-15,"substep rotation error");
    }
}

void checkKit(const Building& b) {
    // Prove each collider is an exact partition of its material, including
    // the inactive fracture pieces, using cell indices rather than SAT.
    std::set<std::array<int,3>> cells;
    for(auto& part:b.pieces) {
        auto dims=part.map.dimensions();
        BrickMap audit(dims,cell);
        for(auto& run:part.solids) {
            Vec3 center=run.center+part.mass.center;
            IVec3 start,end;
            for(int d=0;d<3;++d) {
                double lo=(center[d]-run.half[d])/cell;
                double hi=(center[d]+run.half[d])/cell;
                start[d]=int(std::lround(lo));end[d]=int(std::lround(hi));
                require(std::abs(lo-start[d])<1e-9 && std::abs(hi-end[d])<1e-9,"off-grid run");
            }
            for(int z=start.z;z<end.z;++z) for(int y=start.y;y<end.y;++y) for(int x=start.x;x<end.x;++x)
                require(part.map.occupied(x,y,z) && audit.setVoxel(x,y,z,1),"run fills air or another run");
        }
        require(audit.solidVoxelCount()==part.map.solidVoxelCount(),"incomplete collider");
        for(auto v:part.map.solidVoxels()) {
            auto q=v+part.origin;
            if(part.parent<0) require(cells.insert({q.x,q.y,q.z}).second,"overlapping intact solids");
            else {
                const auto& parent=b.pieces[part.parent];
                require(parent.map.occupied(q-parent.origin),"fragment outside parent");
                int other=parent.children[0];
                if(&part!=&b.pieces[other]) require(!b.pieces[other].map.occupied(q-b.pieces[other].origin),"overlapping fragments");
            }
        }
    }
    require(b.voxel_count==cells.size() && cells.size()>250000,"kit size");
    // Six-connected occupancy, independent of the support graph.
    std::vector<std::array<int,3>> work{*cells.begin()};
    cells.erase(work.front());
    while(!work.empty()) {
        auto c=work.back();work.pop_back();
        for(int d=0;d<3;++d) for(int step:{-1,1}) {
            auto p=c; p[d]+=step;
            if(cells.erase(p)) work.push_back(p);
        }
    }
    require(cells.empty(),"initial occupancy must be one connected building");
}

void checkControls(const Building& b) {
    for(auto input:{Target::None,Target::Trim}) {
        Simulation s(b);
        for(int i=0;i<540;++i) {
            auto m=s.step(i==0?target(b,input):-1);
            require(!m.loose && !m.links_failed,"control caused damage");
        }
        require((s.crumbled()>0)==(input==Target::Trim),"trim did not remove material");
        double weight=0,reaction=0;
        for(int j=0;j<int(b.pieces.size());++j) if(s.bodies()[j].phase==Phase::Fixed)
            weight+=b.pieces[j].mass.mass*9.81;
        for(auto& link:s.links()) if(link.b<0) reaction+=link.force;
        require(std::abs(weight-reaction)<weight*1e-10,"unbalanced initial weight");
    }
    for(auto cfg:{Config{1,1.8},Config{1,1,{0,0,0}}}) {
        Simulation s(b,cfg);
        for(int i=0;i<540;++i) {
            auto m=s.step(i==0?target(b,Target::Pier):-1);
            require(m.links_failed==(i==0) && m.loose==2,"strong or weightless control cascaded");
        }
    }
}

void check(const Building& b,Target input,std::string_view name,bool full) {
    constexpr int frames=540;
    Simulation s(b);
    const auto initial=s.hash();
    test::Observer observer(b);
    std::array<std::uint64_t,frames> tape{};
    std::array<bool,stories> levels{};
    int releases=0,first_cross=0,fractures=0,last_motion=0,first_strike=0,strikes=0;
    int failures=0,loose=0,sleep8=0,loose8=0;
    double overlap=0,floor=0,solver=0,retained=0,angle=0,final_height=0;
    std::uint64_t samples=0;
    const int edit=target(b,input);
    for(int i=0;i<frames;++i) {
        auto m=s.step(i==0?edit:-1);
        tape[i]=s.hash();
        if(i==0 && input==Target::Pier)
            require(m.links_failed==1 && m.loose==2,"direct edit should only sever one joint");
        failures+=m.links_failed;
        releases+=m.releases;
        fractures+=m.fractures;
        if(m.cross_level_impulses && !first_cross) first_cross=i+1;
        if(m.rubble_impacts && !first_strike) first_strike=i+1;
        strikes+=m.rubble_impacts;
        loose=m.loose;
        if(m.awake) last_motion=i+1;
        if(i==479) { sleep8=m.sleeping;loose8=loose; }
        if(i==0 || i==frames-1 || m.awake || m.fractures || m.releases) {
            auto v=observer.measure(s);
            overlap=std::max(overlap,v.voxel);floor=std::max(floor,v.floor);
            retained=std::max(retained,v.retained);samples+=v.samples;
        }
        for(auto& e:s.events()) if(e.type==Event::Release)
            levels[levelOf(b.pieces[e.part].node)]=true;
        for(const auto& z:s.bodies()) if(z.phase==Phase::Loose) angle=std::max(angle,length(z.omega));
        solver=std::max(solver,m.peak_overlap);
        require(m.peak_motion<=2*cell,"motion guard");
    }
    for(int j=0;j<int(b.pieces.size());++j) {
        auto& z=s.bodies()[j];
        if(z.visible()) final_height+=b.pieces[j].mass.mass*z.position.y/b.mass;
    }
    std::cout<<name<<"  loose "<<loose<<"  released "<<releases<<"  fractured "<<fractures
             <<"  cross-story impulse tick "<<first_cross<<"  moving through "<<last_motion
             <<"  rubble strikes "<<strikes<<" (first "<<first_strike<<")"
             <<"  sleeping at 8s "<<sleep8<<'/'<<loose8<<"  height "<<final_height
             <<"  voxel/retained/floor/solver mm "<<1000*overlap<<'/'<<1000*retained<<'/'
             <<1000*floor<<'/'<<1000*solver<<"  voxel tests "<<samples<<std::endl;
    require(samples && std::max({overlap,retained,floor,solver})<=.025,"25 mm overlap limit");
    require(sleep8>.95*loose8 && last_motion<frames-30,"persistent sleep");
    if(full) {
        require(std::all_of(levels.begin(),levels.end(),[](bool hit){return hit;}),"missing floor");
        require(failures>1 && first_cross>0 && first_strike>1 && strikes>=5 && fractures>10 && angle>1,"no cascading contacts");
        require(final_height<2.5 && loose>120,"building still standing");
    } else {
        require(loose>1 && loose<20 && final_height>7 && first_cross>0,"local edit did not stay local");
    }
    for(int workers:{1,4}) {
        Simulation parallel(b,Config{unsigned(workers)});
        Simulation& replay=workers==1?s:parallel;
        replay.reset();
        require(replay.hash()==initial,"reset mismatch");
        for(int i=0;i<frames;++i) {
            replay.step(i==0?edit:-1);
            require(replay.hash()==tape[i],"simulation replay mismatch");
        }
    }
}

} // namespace

int main() try {
    Building b;
    checkRotation();
    checkSeparators();
    checkKit(b);
    checkControls(b);
    check(b,Target::Pier,"pier",true);
    check(b,Target::Bay,"bay",false);
    check(b,Target::Corner,"corner",true);
    std::cout<<"PASS: four-story collapse, local controls, geometry, reset and 1/4-worker replay\n";
} catch(const std::exception& e) {
    std::cerr<<"FAIL: "<<e.what()<<'\n';
    return 1;
}
