#include "../src/research/linked_support.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace voxics;
namespace ls=linked_support;
namespace cb=contact_block;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}

// Matrix profiles are never assumed banded just because the contact graph
// is sparse. A distant edge and a fill-in edge test irregular elimination.
void profile() {
    for(unsigned n=2;n<=24;++n) {
        const auto dimensions=n*6;
        ls::detail::Profile p(dimensions);
        for(unsigned k=6;k<dimensions;k+=6) {
            p.edge(k-6,k);
            if(k%18==0)p.edge(0,k);
            if(k%24==0)p.edge(6,k);
        }
        p.allocate();
        ls::detail::Vector x{},b{};
        for(unsigned i=0;i<dimensions;++i)x[i]=std::sin(double(i*31+19));
        // Symmetric, strictly diagonally dominant, arbitrary signs.
        for(unsigned i=0;i<dimensions;++i)for(unsigned j=p.first[i];j<=i;++j) {
            if(i!=j && j/6+1<i/6 && j/6!=0 && j/6!=1)continue;
            const double v=i==j?2.*dimensions:std::sin(double(i*29+j*11));
            p.at(i,j)=v;b[i]+=v*x[j];if(i!=j)b[j]+=v*x[i];
        }
        check(p.solve(b),"profile rejected SPD");
        for(unsigned i=0;i<dimensions;++i)check(std::abs(b[i]-x[i])<1e-12,"profile solution");
        std::fill(p.cells.begin(),p.cells.end(),0.);
        check(!p.solve(b),"singular matrix accepted");
    }
}

struct Fixture {
    static constexpr Vec3 g{0,-9.81,0};
    static constexpr double h=1./240;
    std::vector<cb::Node> nodes{{}};
    std::vector<support_block::Load> mass{{}};
    std::vector<cb::Point> edges;
    Fixture() {
        for(unsigned i=1;i<=12;++i) {
            nodes.push_back({1,Mat3::identity(),g*h,{}});
            mass.push_back({1,Mat3::identity()});
            const auto below=i<=2?0:i-2;
            // Reversed endpoint every other row; center-to-center load.
            const bool flip=i%2;
            edges.push_back({flip?i:below,flip?below:i,{},{},{0,flip?1.:-1.,0},0,
                             {9.81*h*(6-(i-1)/2),{}}});
        }
        edges.push_back({11,12,{},{},{1,0,0},0,{}});
    }
    unsigned depth()const{return ls::horizon(nodes,mass,edges,g,h,.0015,4);}
};

void linked() {
    Fixture f;
    check(f.depth()==6,"loaded distance");
    auto nodes=f.nodes;
    std::vector<cb::Reaction> out(f.edges.size());
    ls::Stats info;
    const auto solve=[&]{return ls::seed(f.nodes,f.mass,f.edges,.7,6,out,info);};
    check(solve()==cb::Result::accepted,"balanced component");
    for(unsigned i=0;i<f.edges.size();++i)
        check(std::abs(out[i].normal-f.edges[i].seed.normal)<1e-12 &&
              length(out[i].tangent)<1e-12,"gravity or spurious side load");
    // Symmetric horizontal approach. An open 1 mm gap and h=1/240 s
    // should not be held shut, while closed anchors should transfer load.
    f.nodes[11].v.x=-.05;f.nodes[12].v.x=.05;
    check(f.depth()==6 && solve()==cb::Result::accepted && out.back().normal>0,"side load missing");
    f.edges.back().target=-.001/Fixture::h;
    check(solve()==cb::Result::accepted && out.back().normal==0,"gap consumed prematurely");
    f.nodes[12].v.x=1;
    check(!f.depth(),"moving component admitted");
    f.nodes=nodes;
    f.edges[0].seed.normal=0;
    check(!f.depth(),"unloaded second root admitted");
    f.edges[0].seed.normal=.1;
    f.edges[7].seed.normal=0;
    check(!f.depth(),"missing load path");
    f.edges[7].seed.normal=.1;
    check(!ls::horizon(f.nodes,f.mass,f.edges,Fixture::g,Fixture::h,.0015,6),"short horizon");
    f.edges.back().target=1;
    for(auto& r:out)r.normal=47;
    check(solve()==cb::Result::invalid,"restitution should fall back");
    f.edges.resize(ls::max_rows+1);
    check(solve()==cb::Result::capacity,"over-capacity");
    for(auto& r:out)check(r.normal==47,"failure wrote partial reactions");
}
}

int main() try {
    profile();linked();
    std::cout<<"linked support: profile, load, gap and admission controls passed\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
