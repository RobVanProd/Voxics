// Bounded algebra driver. No World calls or game configuration changes.
#include "support_block.hpp"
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
namespace sb=support_block;
using Clock=std::chrono::steady_clock;
void check(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
constexpr Vec3 gravity{0,-9.81,0};
constexpr double h=1./240,slop=.0015;
void controls() {
    std::array<cb::Node,2> b{{{},{1,Mat3::identity(),{},{}}}};
    std::array<sb::Load,2> m{{{},{1,Mat3::identity()}}};
    std::array<cb::Point,1> p{{{0,1,{},{},{0,-1,0},0.,{}}}};
    std::array<cb::Reaction,1> out{};
    sb::Stats s;
    const auto solve=[&](Vec3 speed,double mu,double normal,double tx) {
        b[1].v=speed;
        check(sb::seed(b,m,p,mu,out,s)==cb::Result::accepted,"analytic solve");
        check(std::abs(out[0].normal-normal)<1e-10 && length(out[0].tangent-Vec3{tx,0,0})<1e-10,"analytic reaction");
    };
    solve({0,-2,0},.7,1.,0.);
    solve({1,-2,0},.7,1.,.5);
    const auto slide=.5*(2+3*.7)/(1+.7*.7);
    solve({3,-2,0},.7,slide,slide*.7);
    solve({1,-2,0},0.,1.,0.);
    solve({0,2,0},.7,0.,0.);
    p[0].rb={1,0,0};
    solve({0,-2,0},.7,.5,0.);
    p[0]={1,0,{1,0,0},{},{0,1,0},0.,{}};
    solve({0,-2,0},.7,.5,0.);
    const auto reject=[&](cb::Points rows,cb::Result reason) {
        out[0]={-7,{1,2,3}};
        check(sb::seed(b,m,rows,.7,out,s)==reason,"bad status");
        check(out[0].normal==-7 && out[0].tangent==Vec3{1,2,3},"non-atomic return");
    };
    std::array<cb::Point,sb::max_points+1> large{};
    reject(large,cb::Result::capacity);
    p[0].target=-1;reject(p,cb::Result::invalid);p[0].target=0;
    p[0].n.y=0;reject(p,cb::Result::invalid);p[0].n.y=1;
    p[0].seed.normal=-1;reject(p,cb::Result::invalid);p[0].seed.normal=0;
    m[1].inertia(0,0)=2;reject(p,cb::Result::invalid);m[1].inertia(0,0)=1;
    b[1].v.x=std::numeric_limits<double>::quiet_NaN();reject(p,cb::Result::invalid);
    const cb::Node body{1,Mat3::identity(),gravity*h,{}};
    std::array<cb::Node,3> chain{{{},body,body}};
    std::array<sb::Load,3> mass{{{},m[1],m[1]}};
    std::array<cb::Point,8> points{};
    for(unsigned i=0;i<8;++i)points[i]={i/4,i/4+1,{},{},{0,-1,0},0.,{1,{}}};
    const auto yes=[&]{return sb::slow(chain,mass,points,gravity,h,slop);};
    check(yes(),"chain");
    chain[1].w.z=1;check(!yes(),"rotation cost");chain[1].w.z=0;
    chain[2].v.x=1;check(!yes(),"linear cost");chain[2].v.x=0;
    points[6].a=0;check(!yes(),"cross link");points[6].a=1;
    for(unsigned j=0;j<4;++j)points[j].seed.normal=0;
    check(!yes(),"missing prior load");
}

Vec3 vec() {Vec3 v;std::cin>>v.x>>v.y>>v.z;return v;}
void read_one(unsigned repeat) {
    unsigned bn,rn;
    double mu;
    std::cin>>bn>>rn>>mu;
    check(bn>1 && bn<=217 && rn>0 && rn<=4096,"input size");
    std::vector<cb::Node> bodies(bn);
    std::vector<sb::Load> loads(bn);
    for(unsigned i=0;i<bn;++i) {
        auto& b=bodies[i];auto& m=loads[i];
        std::cin>>b.im>>m.mass;
        for(auto& z:m.inertia.a)std::cin>>z;
        for(auto& z:b.inv.a)std::cin>>z;
        b.v=vec();b.w=vec();
    }
    std::vector<cb::Point> rows(rn);
    for(auto& p:rows) {
        std::cin>>p.a>>p.b;
        p.ra=vec();p.rb=vec();p.n=vec();
        std::cin>>p.target>>p.seed.normal;p.seed.tangent=vec();
    }
    std::array<cb::Reaction,sb::max_points> reference{},out{};
    sb::Stats first{};
    std::vector<double> times;
    int result=-1;
    for(unsigned j=0;j<repeat;++j) {
        sb::Stats stats{};
        const auto start=Clock::now();
        const int status=sb::slow(bodies,loads,rows,gravity,h,slop)?
            static_cast<int>(sb::seed(bodies,loads,rows,mu,out,stats)):-1;
        times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
        if(j==0) {result=status;first=stats;reference=out;}
        check(result==status && first.steps==stats.steps && first.trials==stats.trials &&
              first.residual==stats.residual,"different work");
        if(status==0)for(unsigned k=0;k<rn;++k)
            check(reference[k].normal==out[k].normal && reference[k].tangent==out[k].tangent,"different impulse");
    }
    std::cout<<result<<' '<<first.steps<<' '<<first.trials<<' '<<first.residual;
    if(result==0)for(unsigned j=0;j<rn;++j) {
        const auto& a=reference[j];
        std::cout<<' '<<a.normal<<' '<<a.tangent.x<<' '<<a.tangent.y<<' '<<a.tangent.z;
    }
    std::cout<<'\n';
    for(unsigned j=0;j<times.size();++j)std::clog<<(j?" ":"")<<times[j];
    std::clog<<'\n';
}
}

int main(int argc,char** argv) try {
    std::ios::sync_with_stdio(false);
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<std::setprecision(17);std::clog<<std::setprecision(12);
    controls();
    if(argc==2 && std::string(argv[1])=="controls") {
        std::cout<<"7 analytical, 6 atomic failure and 5 admission controls passed\n";return 0;
    }
    unsigned repeat,count;std::cin>>repeat>>count;
    check(repeat>0 && repeat<=512 && count && count<=100000,"repetitions or records");
    for(unsigned i=0;i<count;++i)read_one(repeat);
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
