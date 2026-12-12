// Standalone C++ dynamical system input. The driver never includes World.
#include "contact_block.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace voxics;
namespace cb=contact_block;
using Clock=std::chrono::steady_clock;
void check(bool ok,const char* reason) {if(!ok)throw std::runtime_error(reason);}
void controls() {
    std::array<cb::Node,2> bodies{{{}, {1,Mat3::identity(),{1,-2,0},{}}}};
    std::array<cb::Point,1> rows{{{0,1,{},{},{0,-1,0},0.,{}}}};
    std::array<cb::Reaction,1> answer;
    cb::Counters counts;
    const auto run=[&](double u,double v,double target,double mu,double normal,double x) {
        bodies[1].v={u,v,0}; rows[0].target=target;
        check(cb::seed(bodies,rows,mu,answer,counts)==cb::Result::accepted,"analytical test failed");
        check(std::abs(answer[0].normal-normal)<1e-10 && length(answer[0].tangent-Vec3{x,0,0})<1e-10,
              "incorrect analytical impulse");
    };
    run(1,-2,0,.7,2,1);    // stick
    run(3,-2,0,.7,2,1.4);  // slide
    run(3,-2,-.5,.7,1.5,1.05); // approach with available gap
    run(3,-2,-3,.7,0,0);  // still separated in a free step
    run(1,2,0,.7,0,0);    // leaving
    run(1,-2,0,0,2,0);    // frictionless
    bodies[0]={1,Mat3::identity(),{},{}};
    run(0,-2,0,.7,1,0); // equal mass
    bodies[0]={};
    const auto fail=[&](cb::Points p,cb::Result reason) {
        answer[0]={-42,{7,8,9}};
        check(cb::seed(bodies,p,.7,answer,counts)==reason,"incorrect rejection");
        check(answer[0].normal==-42 && answer[0].tangent==Vec3{7,8,9},"mutated output on rejection");
    };
    std::array<cb::Point,cb::max_points+1> excess{};
    fail(excess,cb::Result::capacity);
    rows[0].n.y=-2;fail(rows,cb::Result::invalid);
    rows[0].n.y=-1;rows[0].seed.normal=-.001;fail(rows,cb::Result::invalid);
    rows[0].seed={};rows[0].seed.tangent={1,0,0};fail(rows,cb::Result::invalid);
    rows[0].seed={};bodies[1].inv(0,0)=-1;fail(rows,cb::Result::invalid);
    bodies[1].inv=Mat3::identity();bodies[1].v.z=std::numeric_limits<double>::quiet_NaN();
    fail(rows,cb::Result::invalid);
}
Vec3 vec() {Vec3 v;std::cin>>v.x>>v.y>>v.z;return v;}
void read_one(unsigned repeat) {
    unsigned bn,rn;
    double mu;
    std::cin>>bn>>rn>>mu;
    check(bn>1 && bn<=217 && rn>0 && rn<=4096,"input limit");
    std::vector<cb::Node> bodies(bn);
    for(auto& b:bodies) {
        std::cin>>b.im;
        for(auto& z:b.inv.a)std::cin>>z;
        b.v=vec();b.w=vec();
    }
    std::vector<cb::Point> rows(rn);
    for(auto& p:rows) {
        std::cin>>p.a>>p.b;
        p.ra=vec(); p.rb=vec(); p.n=vec();
        std::cin>>p.target>>p.seed.normal;
        p.seed.tangent=vec();
    }
    std::array<cb::Reaction,cb::max_points> reference,out;
    cb::Counters first{};
    std::vector<double> times;
    cb::Result result{};
    for(unsigned j=0;j<repeat;++j) {
        cb::Counters stats;
        const auto start=Clock::now();
        const auto status=cb::seed(bodies,rows,mu,out,stats);
        times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
        if(j==0) {result=status;first=stats;reference=out;}
        check(result==status && first.stages==stats.stages &&
              first.linearizations==stats.linearizations && first.retries==stats.retries,"different work");
        if(status==cb::Result::accepted)for(unsigned k=0;k<rn;++k)
            check(reference[k].normal==out[k].normal && reference[k].tangent==out[k].tangent,"different impulse");
    }
    std::cout<<static_cast<int>(result)<<' '<<first.stages<<' '<<first.linearizations<<' '<<first.retries
             <<' '<<first.normal_error<<' '<<first.tangent_error<<' '<<first.cone_error
             <<' '<<first.positive_friction<<' '<<first.terminal_work;
    if(result==cb::Result::accepted)for(unsigned j=0;j<rn;++j) {
        const auto& r=reference[j];
        std::cout<<' '<<r.normal<<' '<<r.tangent.x<<' '<<r.tangent.y<<' '<<r.tangent.z;
    }
    std::cout<<'\n';
    for(unsigned j=0;j<times.size();++j)std::clog<<(j?" ":"")<<times[j];
    std::clog<<'\n';
}
}

int main(int argc,char** argv) try {
    std::ios::sync_with_stdio(false);
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<std::setprecision(17); std::clog<<std::setprecision(12);
    controls();
    if(argc==2 && std::string(argv[1])=="controls") {std::cout<<"7 analytical and 6 rejected inputs passed\n";return 0;}
    unsigned repeat,count;std::cin>>repeat>>count;
    check(repeat>0 && repeat<=512 && count && count<=100000,"repetitions or inputs");
    for(unsigned i=0;i<count;++i)read_one(repeat);
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
