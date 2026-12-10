#include "voxics/lab/connectivity.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
void check(bool v,const std::string& message) { if (!v) throw std::runtime_error(message); }
void put(BrickMap& m,std::vector<IVec3> cells) { for (auto c : cells) m.setVoxel(c,1); }

// Independent oracle: dense, single-grid DFS using the public per-voxel getter.
// No brick access, word decoding, union-find, component iteration, or sorting shared with implementation.
std::vector<VoxelIsland> oracle(const BrickMap& m,const std::vector<IVec3>& anchors) {
    auto d=m.dimensions();
    auto location=[&](IVec3 c){ return c.x+d.x*(c.y+d.y*c.z); };
    const int n=d.x*d.y*d.z;
    std::vector<int> labels(n,-1), stack;
    std::vector<bool> anchored(n,false);
    for(auto a:anchors) if(m.inBounds(a)) anchored[location(a)]=true;
    std::vector<VoxelIsland> out;
    for(int i=0;i<n;++i) {
        const IVec3 start{i%d.x,(i/d.x)%d.y,i/(d.x*d.y)};
        if(labels[i]!=-1 || !m.voxel(start)) continue;
        const int label=static_cast<int>(out.size());
        out.emplace_back(); labels[i]=label; stack.push_back(i);
        while(!stack.empty()) {
            const auto j=stack.back(); stack.pop_back();
            const IVec3 p{j%d.x,(j/d.x)%d.y,j/(d.x*d.y)};
            for(int axis=2;axis>=0;--axis) for(int sign : {1,-1}) {
                auto q=p; q[axis]+=sign;
                if(!m.inBounds(q) || !m.voxel(q)) continue;
                int k=location(q); if(labels[k]==-1) {labels[k]=label;stack.push_back(k);}
            }
        }
    }
    for(int i=0;i<n;++i) if(labels[i]!=-1) {
        auto& group=out[labels[i]];
        group.cells.push_back({i%d.x,(i/d.x)%d.y,i/(d.x*d.y)});
        group.anchored_cells+=anchored[i];
    }
    return out;
}
Connectivity audit(const BrickMap& m,const std::vector<IVec3>& anchors,const std::string& name) {
    const auto hash=m.stateHash(), rev=m.revision();
    const auto actual=analyzeConnectivity(m,anchors);
    check(actual.islands==oracle(m,anchors),name+": differs from dense oracle");
    std::size_t count=0; for(const auto& group:actual.islands) count+=group.cells.size();
    check(count==m.solidVoxelCount(),name+": cell conservation");
    check(hash==m.stateHash()&&rev==m.revision(),name+": input map changed");
    return actual;
}
void fixtureCases() {
    {
        BrickMap m({17,18,19});
        check(audit(m,{},"empty").islands.empty(),"empty result");
        m.setVoxel(9,9,9,1); m.setVoxel(9,9,9,0);
        check(m.allocatedBrickCount()==1&&audit(m,{},"empty allocated").active_bricks==0,"empty slot must not connect");
    }
    {
        BrickMap m({8,8,8});
        for(int z=0;z<8;++z) for(int y=0;y<8;++y) for(int x=0;x<8;++x) if((x+y+z)%2==0) m.setVoxel(x,y,z,1);
        const auto checker=audit(m,{{0,0,0}},"checkerboard");
        check(checker.islands.size()==256&&checker.local_components==256,"all diagonal cells should be separate");
        for(int z=0;z<8;++z) for(int y=0;y<8;++y) for(int x=0;x<8;++x) m.setVoxel(x,y,z,0x401);
        const auto full=audit(m,{{7,7,7}},"full flagged brick");
        check(full.islands.size()==1&&full.islands[0].cells.size()==512&&full.islands[0].anchored(),"all occupied payloads should connect");
    }
    for(int axis=0;axis<3;++axis) {
        BrickMap m({10,10,10});
        IVec3 a{4,4,4}; a[axis]=7;
        auto b=a; ++b[axis]; auto diag=b; ++diag[(axis+1)%3];
        auto corner=diag; ++corner[(axis+2)%3];
        put(m,{a,diag,corner});
        auto r=audit(m,{a},"nonmatching face");
        check(r.islands.size()==2&&r.face_bonds==0,"edge/corner contact must not bond");
        m.setVoxel(b,1); r=audit(m,{a,b,b,{-1,0,0},{55,55,55}},"matching face");
        check(r.islands.size()==1&&r.islands[0].anchored_cells==2&&r.face_bonds==1,"matching face merges exactly");
    }
    {
        BrickMap m({17,8,8});
        put(m,{{7,1,2},{8,1,2},{6,5,5},{7,5,5},{8,5,5},{9,5,5},{16,0,0}});
        auto r=audit(m,{{7,1,2},{7,1,2},{8,3,3}},"two distinct channels");
        check(r.local_components==5&&r.active_bricks==3&&r.face_bonds==2&&r.islands.size()==3,"brick-local labels must stay distinct");
        check(r.islands[1].anchored()&&r.islands[1].cells.size()==2&&!r.islands[2].anchored()&&r.islands[2].cells.size()==4,"independent anchor groups");
    }
    {
        // One continuous shape was authored. Non-severing and severing edits are alternatives from the same baseline.
        BrickMap m({20,4,4});
        for(int x=1;x<=18;++x) m.setVoxel(x,1,1,1);
        m.setVoxel(2,2,1,1);
        const std::vector<IVec3> anchors{{1,1,1}};
        const auto initial=audit(m,anchors,"bridged");
        check(initial.islands.size()==1&&initial.islands[0].cells.size()==19,"initial component");
        m.captureBaseline(); m.setVoxel(2,2,1,0);
        const auto off=audit(m,anchors,"off-bridge control");
        check(off.islands.size()==1&&off.islands[0].anchored(),"control did not release");
        m.resetBaseline();
        m.setVoxel(8,1,1,0);
        const auto sever=audit(m,anchors,"bridge cut");
        check(sever.islands.size()==2&&sever.islands[0].anchored()&&!sever.islands[1].anchored()&&sever.islands[1].cells.size()==10,"released exact island");
        m.resetBaseline(); check(audit(m,anchors,"restored").islands==initial.islands,"snapshot did not restore connectivity");
        m.setVoxel(8,1,1,0); check(audit(m,anchors,"replayed").islands==sever.islands,"release not replayable");
    }
}
void seededCases() {
    // All dimensions straddle 8; densities exercise isolated cells through nearly solid maps.
    for(std::uint32_t seed=0;seed<96;++seed) {
        std::mt19937 rng(0xcc81u+seed); const IVec3 d{9+int(rng()%11),9+int(rng()%9),9+int(rng()%9)};
        const unsigned density=3+seed%94;
        BrickMap a(d), b(d); std::vector<IVec3> cells, anchors;
        for(int z=0;z<d.z;++z) for(int y=0;y<d.y;++y) for(int x=0;x<d.x;++x) {
            if(rng()%100 < density) cells.push_back({x,y,z});
            if(rng()%64 == 0) anchors.push_back({x,y,z});
        }
        put(a,cells); std::reverse(cells.begin(),cells.end()); put(b,cells);
        const auto r=audit(a,anchors,"seed "+std::to_string(seed));
        std::reverse(anchors.begin(),anchors.end());
        const auto reverse=audit(b,anchors,"reverse seed "+std::to_string(seed));
        check(r.islands==reverse.islands&&r.local_components==reverse.local_components&&r.face_bonds==reverse.face_bonds,
              "insertion/anchor order changed topology at seed "+std::to_string(seed));
    }
}
} // namespace
int main() {
    try {
        fixtureCases(); seededCases();
        std::cout<<"PASS: 3-axis true/false face joins, separate intrabrick channels, empty slots, anchors, "
                    "side vs bridge cut, snapshot replay; 96 seeded multibrick grids x 2 insertion orders "
                    "matched the independent dense oracle exactly.\n";
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
