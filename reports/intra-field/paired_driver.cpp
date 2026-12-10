#include "tests/support_batch_field_exact.hpp"
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using Clock=std::chrono::steady_clock;
#ifdef INTRA_FIELD_PROBE
void reset_probe(bool fail);
void print_probe(const char*);
bool probe_steps=false;
#endif
constexpr auto field=CollisionFieldBuild::ReuseHalosAndTreeBounds;
struct Geometry {BrickMap map;IVec3 anchor,a,b;unsigned cargo;};
Geometry sample(bool large){
    if(!large)return {makeToySupportCells(),toy_support_anchor,toy_support_a,toy_support_b,12};
    BrickMap map({24,18,20},.1,{{0},{128}});
    for(int x=2;x<=20;++x)for(int z=2;z<=16;++z)map.setVoxel(x,15,z,0x401);
    unsigned cells=0;
    for(int x=2;x<=20;++x)for(int z=2;z<=16;++z)for(int y=5;y<=13;++y){
        const bool hole=x>=5&&x<=17&&y>=7&&y<=11&&z>=4&&z<=12;
        const bool notch=x>=16&&y<=8&&z%3!=0;
        if(hole||notch)continue;
        map.setVoxel(x,y,z,0xc01);++cells;
    }
    const IVec3 a{3,14,4},b{17,14,14};
    map.setVoxel(a,0x801);map.setVoxel(b,0x801);
    return {std::move(map),{3,15,4},a,b,cells};
}
struct Trial {
    World w;
    bool large;
    unsigned releases,token_cells;
    std::array<ToySupportModel,3> p;
    std::uint64_t baseline{},result{};
    static WorldConfig config(){
        WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=4;return c;
    }
    Trial(bool request_large,unsigned release):w(config()),large(request_large),releases(release){
        w.addStaticPlane();
        auto g=sample(large);
        token_cells=g.cargo;
        for(unsigned n=0;n<3;++n){
            const auto id=w.addBody(g.map,{{6.*n,.4,0},{}},true);
            p[n]={id,{g.anchor},{{g.b,2.,g.cargo*(n<release?.9:1.1)},{g.a,1.,g.cargo*.4}}};
        }
        while(w.tick()<20)w.step();
        for(const auto& m:p)
            if(!StaticSplitExperiment::cutWithFieldBuild(w,m.source,g.a,m.anchors,field).empty())
                throw std::logic_error("authored edit released a token");
        w.captureBaseline();
        baseline=w.stateHash();
    }
    void measure(unsigned round,unsigned index,bool record,unsigned policy=0){
        w.resetBaseline();
        if(w.stateHash()!=baseline)throw std::logic_error("baseline drift");
        const auto start=Clock::now();
        const auto schedule=policy?ToySupportFieldSchedule::ParallelNodesForSingleRelease:ToySupportFieldSchedule::ParallelFields;
#ifdef INTRA_FIELD_PROBE
        if(probe_steps)reset_probe(false);
#endif
        const auto r=stepToySupportBatch(w,p,field,schedule);
        const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        if(r.source_tick!=20||w.tick()!=21||w.bodies().size()!=4+releases||r.physics.geometry_refreshes!=4)
            throw std::logic_error("exact native batch changed");
        unsigned built=0,bricks=0;
        std::size_t bytes=0;
        for(unsigned i=0;i<p.size();++i){
            const auto& s=r.sources.at(i);
            if(s.source!=p[i].source||s.opened.has_value()!=(i<releases)||s.graph.rooted_reaction!=token_cells||
               s.released!=(i<releases?std::vector<BodyId>{4+i}:std::vector<BodyId>{}))
                throw std::logic_error("verified graph decision altered");
            if(s.opened){
                for(auto id:{s.source,s.released.front()}){
                    const auto& shape=*w.body(id).shape;
                    ++built;bricks+=shape.sdfBrickCount();bytes+=shape.memoryBytes();
                }
                if(w.body(s.released.front()).map.solidVoxelCount()!=token_cells)
                    throw std::logic_error("wrong released token size");
            }
        }
        const auto enc=w.stateHash();
        if(!result)result=enc;
        if(result!=enc)throw std::logic_error("repeated batch output changed");
#ifdef INTRA_FIELD_PROBE
        if(probe_steps)print_probe(policy?"nodes":"fields");
#endif
        if(record)std::cout<<round<<','<<index<<','<<(policy?"nodes":"fields")<<','<<(large?"large":"small")<<','<<releases<<','<<ns<<','<<baseline<<','
                           <<enc<<','<<token_cells<<','<<built<<','<<bricks<<','<<bytes<<','<<r.physics.geometry_refreshes<<'\n';
    }
    void verify(){
        measure(0,0,false);
        std::vector<std::shared_ptr<const CollisionShape>> shapes;
        for(const auto& body:w.bodies())shapes.push_back(body.shape);
        measure(0,0,false,1);
        std::size_t bricks=0;
        for(const auto& body:w.bodies()) {
            if(!body.shape){
                if(shapes.at(body.id))throw std::logic_error("collision field disappeared");
                continue;
            }
            if(!shapes.at(body.id)||!CollisionFieldReuseTestAccess::exact(*body.shape,*shapes[body.id]))
                throw std::logic_error("field bytes/coverage or certificate changed");
            if(body.id!=0)bricks+=body.shape->sdfBrickCount();
        }
        std::cout<<"verified "<<(large?"large":"small")<<" releases="<<releases<<" live_shapes="<<shapes.size()-1
                 <<" sdf_bricks="<<bricks<<" hash="<<result<<'\n';
    }
#ifdef INTRA_FIELD_PROBE
    void fault(){
        w.resetBaseline();
        std::vector<const CollisionShape*> identities;
        for(const auto& b:w.bodies())identities.push_back(b.shape.get());
        reset_probe(true);
        std::string reason;
        try {
            (void)stepToySupportBatch(w,p,field,ToySupportFieldSchedule::ParallelNodesForSingleRelease);
        } catch(const std::exception& e){reason=e.what();}
        if(reason!="injected node chunk 1"||w.tick()!=20||w.stateHash()!=baseline||
           w.bodies().size()!=identities.size())
            throw std::logic_error("failed independent job published state or wrong exception");
        for(const auto& b:w.bodies())if(b.shape.get()!=identities[b.id])
            throw std::logic_error("failed independent job published a field");
        print_probe("fault");
        std::cout<<"field failure atomically rejected at "<<w.tick()<<" with hash "<<w.stateHash()<<": "<<reason<<'\n';
        measure(0,0,false,1);
        std::cout<<"recovery reached "<<w.tick()<<" with previous output hash "<<w.stateHash()<<'\n';
    }
#endif
};
int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="verify"){
        for(bool large:{false,true})for(unsigned release:{0u,1u,2u})Trial(large,release).verify();
        return 0;
    }
#ifdef INTRA_FIELD_PROBE
    if(argc==2&&std::string_view(argv[1])=="fault") {
        probe_steps=true;Trial a(true,1);a.verify();a.fault();return 0;
    }
    if(argc==2&&std::string_view(argv[1])=="counts") {
        probe_steps=true;
        for(bool large:{false,true})for(unsigned release:{0u,1u,2u}){
            std::cout<<"fixture "<<(large?"large":"small")<<" releases="<<release<<'\n';
            Trial(large,release).verify();
        }
        return 0;
    }
#endif
    const unsigned rounds=argc>1?std::stoul(argv[1]):12;
    const std::array<std::array<unsigned,3>,6> orders{{{0,1,2},{2,1,0},{1,0,2},{2,0,1},{1,2,0},{0,2,1}}};
    std::cout<<"round,position,policy,geometry,releases,elapsed_ns,pre_hash,end_hash,token_cells,fields,field_bricks,shape_bytes,stock_substeps\n";
    for(bool large:{false,true}){
        std::array<Trial,3> t{Trial(large,0),Trial(large,1),Trial(large,2)};
        for(unsigned i=0;i<rounds+2;++i)for(unsigned j=0;j<3;++j) {
            auto& scene=t[orders[i%orders.size()][j]];
            const unsigned first=i%2;
            scene.measure(i>=2?i-2:0,j,i>=2,first);
            scene.measure(i>=2?i-2:0,j,i>=2,1-first);
        }
    }
}
