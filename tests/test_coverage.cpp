#include "../src/research/coverage.hpp"
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace voxics;
namespace {
void require(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}
constexpr double h=1./240,margin=.005,quantum=.025,slop=.0015;

void crossed() {
    Body a,b;
    a.map.setVoxel(0,0,0,1);b.map.setVoxel(0,0,0,1);
    a.shape=std::make_shared<CollisionShape>(a.map);
    b.shape=std::make_shared<CollisionShape>(b.map);
    a.local_com=b.local_com={.05,.05,.05};
    a.position=a.local_com;
    const Vec3 n=normalized(Vec3{0,1,1});
    const Vec3 x{.05,0,0},z{.1,.1,.05};
    const double r=std::numbers::pi/4;
    b.orientation=normalized(axisAngle({1,0,0},r)*axisAngle({0,0,1},r));
    b.position=x-n*.001-rotate(b.orientation,z-b.local_com);
    a.linear_velocity=-n*7;
    NarrowphaseStats st;
    st.rejected_speculative_normals=1;
    auto run=[&](bool expected,bool swap=false,unsigned count=0) {
        ContactManifold m;
        m.count=count;
        coverage::Receipt t;
        bool added=coverage::sharp(swap?b:a,swap?a:b,.1,.1,margin,quantum,h,st,m,t);
        require(added==expected && added==t.admitted && m.count==count+added,"admission");
        if(!added)return;
        const auto& p=m.contacts[0];
        require(t.pairs==12*12 && t.search && !t.unsupported,"search cost");
        require(p.kind==ContactKind::SharpEdge && length(p.normal-(swap?-n:n))<1.e-12 &&
                length((swap?p.local_b:p.local_a)-x)<1.e-12 &&
                length((swap?p.local_a:p.local_b)-z)<1.e-12 &&
                std::abs(p.separation-.001)<1.e-12,"edge witness");
    };
    run(true);run(true,true);run(false,false,1);
    st.rejected_penetrating_normals=1;run(false);
    st.rejected_penetrating_normals=0;st.candidate_contacts=1;run(false);
    st.candidate_contacts=0;st.invalid_gradients=1;run(false);
    st.invalid_gradients=0;st.rejected_speculative_normals=0;run(false);
    st.rejected_speculative_normals=1;b.sleeping=true;run(false);
    b.sleeping=false;a.is_static=true;run(false);
    a.is_static=false;a.linear_velocity=n*7;run(false);
    a.linear_velocity={7,0,0};run(false);
    a.linear_velocity=-n*4;run(false);
    a.linear_velocity=-n*7;b.position-=n*.01;run(false);
}

void triangle() {
    Body a,b;
    a.linear_velocity={0,-5.3,0};
    ContactManifold m;
    m.count=3;
    m.contacts[0]={{0,0,0},{},{0,1,0},.011,1};
    m.contacts[1]={{.1,0,0},{},{0,1,0},.009,2};
    m.contacts[2]={{0,0,.1},{},{0,1,0},.021,3};
    const auto flagged=[&](){return coverage::firstPatch(a,b,margin,quantum,h,m);};
    require(flagged(),"triangle lost");
    m.count=4;require(!flagged(),"redundant");
    m.count=2;require(!flagged(),"line");
    m.count=3;
    m.contacts[2].local_a={.2,0,0};require(!flagged(),"collinear");
    m.contacts[2].local_a={0,0,.1};
    m.contacts[2].separation=margin;require(!flagged(),"in margin");
    m.contacts[2].separation=.024;require(!flagged(),"only two forecast");
    m.contacts[2].separation=.015;a.linear_velocity={0,-4,0};require(!flagged(),"slow");
    a.linear_velocity={0,-5.3,0};b.sleeping=true;require(!flagged(),"asleep");
    b.sleeping=false;require(flagged(),"non-mutating");
}

void rocking() {
    Body a,b;
    a.angular_velocity={0,0,20};
    ContactManifold m;
    m.count=4;
    for(unsigned i=0;i<4;++i)
        m.contacts[i]={{i%2?.01:-.01,0,i/2*.01},{},{0,1,0},.001,i};
    Contact p{{-.35,0,0},{},{0,1,0},.032,5};
    const auto flagged=[&](){return coverage::front(a,b,margin,quantum,h,slop,{&p,1},m);};
    require(flagged(),"rocking approach lost");
    a.linear_velocity.y=-.3;require(!flagged(),"all closing");
    a.linear_velocity.y=.3;require(!flagged(),"all opening");
    a.linear_velocity.y=0;p.separation=.02;require(!flagged(),"already crossing");
    p.separation=.05;require(!flagged(),"far miss");
    p.separation=.032;m.count=3;require(!flagged(),"incomplete patch");
    m.count=4;b.sleeping=true;require(!flagged(),"sleeper");
    b.sleeping=false;m.contacts[0].separation=-.001;require(!flagged(),"excess inward travel");
}
}

int main()try{
    crossed();rocking();triangle();
    WorldConfig cfg;
    require(!cfg.research_collision_coverage,"opt-in default");
    cfg.research_collision_coverage=true;
    bool rejected=false;
    try{World bad(cfg);}catch(const std::invalid_argument&){rejected=true;}
    require(rejected,"incomplete policy allowed");
    cfg.research_linked_rubble=cfg.research_load_horizon=cfg.research_contact_blocks=true;
    const World c(cfg);
    cfg.research_collision_coverage=false;
    const World a(cfg);
    require(a.stateHash()!=c.stateHash(),"unmarked policy");
    std::cout<<"coverage geometry, rejection and mode controls passed\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
