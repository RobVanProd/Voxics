// Independent exactness/work corpus for the default-off field construction.
#include "voxics/collision.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cfenv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace voxics {
struct CollisionFieldReuseTestAccess {
    static CollisionShape independent(const BrickMap& map,DeterministicPairExecutor& workers) {
        return CollisionShape(map,CollisionFieldBuild::ReuseHalosAndTreeBounds,workers);
    }
    static CollisionShape retained(const BrickMap& map,const CollisionShape& old,IVec3 first,IVec3 last) {
        const CollisionShape::RetainedFieldSource prior{old,first,last};
        return CollisionShape(map,CollisionFieldBuild::ReuseHalosAndTreeBounds,prior);
    }
    static std::optional<std::int8_t> node(const CollisionShape& s,IVec3 p){return s.fieldNode(p);}
    static bool compatibleArithmetic(const CollisionShape& s){return s.nearest_binary64_field_;}

    struct Work {
        std::uint64_t bricks{},nodes{},copied{},regions{},negative_bricks{},no_predecessor{};
        std::uint64_t certificates{},certificate_rows{},certificate_planes{},certificate_bytes{},owned_bytes{},field_hash{14695981039346656037ULL};
        bool operator==(const Work&) const=default;
    };
    static void hash(std::uint64_t& h,std::uint64_t n) {
        for(unsigned b=0;b<8;++b){h^=(n>>(b*8))&255u;h*=1099511628211ULL;}
    }
    static bool exact(const CollisionShape& a,const CollisionShape& b) {
        const auto same_brick=[](const auto& x,const auto& y){return x.values==y.values;};
        if(a.h_!=b.h_||a.field_spacing_!=b.field_spacing_||a.revision_!=b.revision_||a.dimensions_!=b.dimensions_||
           a.table_dimensions_!=b.table_dimensions_||a.occupancy_table_dimensions_!=b.occupancy_table_dimensions_||
           a.bounds_.min!=b.bounds_.min||a.bounds_.max!=b.bounds_.max||a.solid_cuboid_!=b.solid_cuboid_||
           a.sdf_table_!=b.sdf_table_||a.occupancy_table_!=b.occupancy_table_||a.occupancy_!=b.occupancy_||
           !std::ranges::equal(a.sdf_bricks_,b.sdf_bricks_,same_brick))return false;
        const auto st=[](const auto& x){return std::tie(x.considered_tiles,x.field_node_reads,x.scalar_queries,
                                            x.boundary_tiles,x.unavailable_sign_tiles,x.owned_capacity_bytes);};
        if(st(a.projectionCacheStats())!=st(b.projectionCacheStats()))return false;
        const auto tile=[](const auto& x){return std::tie(x.j,x.k,x.kind);};
        const auto plane=[](const auto& x){return std::tie(x.plane,x.first,x.count,x.row_first,x.row_count);};
        const auto row=[](const auto& x){return std::tie(x.j,x.first,x.count);};
        for(unsigned axis=0;axis<3;++axis)
            if(!std::ranges::equal(a.projection_tiles_[axis],b.projection_tiles_[axis],{},tile,tile)||
               !std::ranges::equal(a.projection_rows_[axis],b.projection_rows_[axis],{},row,row)||
               !std::ranges::equal(a.projection_planes_[axis],b.projection_planes_[axis],{},plane,plane))return false;
        const auto sample=[](const SurfaceSample& x){return std::tie(x.local_position,x.feature_id,x.incident_normal_mask,x.is_corner);};
        const auto group=[](const SurfaceSampleGroup& x){return std::tie(x.bounds.min,x.bounds.max,x.first,x.count);};
        const auto patch=[](const SurfacePatch& x){return std::tie(x.origin,x.edge_u,x.edge_v,x.feature_id,
                                                               x.incident_normal_mask,x.corner_masks,x.edge_masks);};
        return std::ranges::equal(a.samples_,b.samples_,{},sample,sample)&&
               std::ranges::equal(a.groups_,b.groups_,{},group,group)&&
               std::ranges::equal(a.patches_,b.patches_,{},patch,patch);
    }
    static Work observe(const CollisionShape& s){
        Work w;
        const auto d=s.table_dimensions_;
        const auto index=[&](IVec3 p){return static_cast<std::size_t>(p.x+d.x*(p.y+d.y*p.z));};
        const auto contained=[&](IVec3 p){
            return p.x>=0&&p.y>=0&&p.z>=0&&p.x<d.x&&p.y<d.y&&p.z<d.z;
        };
        const auto id=[&](IVec3 p){return contained(p)?s.sdf_table_[index(p)]:-1;};
        const auto predecessor=[&](IVec3 p,int current){const auto n=id(p);return n>=0&&n<current;};
        constexpr std::array faces{IVec3{-1,0,0},IVec3{1,0,0},IVec3{0,-1,0},
                                    IVec3{0,1,0},IVec3{0,0,-1},IVec3{0,0,1}};
        std::vector<std::uint8_t> visited(s.sdf_table_.size());
        std::vector<IVec3> component;
        for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x){
            const IVec3 here{x,y,z};
            const int current=id(here);
            hash(w.field_hash,static_cast<std::uint64_t>(current));
            if(current<0)continue;
            ++w.bricks;
            if(x<2||y<2||z<2)++w.negative_bricks;
            const std::array prior{predecessor({x-1,y,z},current),predecessor({x,y-1,z},current),
                                   predecessor({x,y,z-1},current)};
            if(std::ranges::none_of(prior,[](bool v){return v;}))++w.no_predecessor;
            // Count real eligible stored slots explicitly, independent of
            // the production builder's byte-copy/index implementation.
            for(int k=0;k<12;++k)for(int j=0;j<12;++j)for(int i=0;i<12;++i){
                ++w.nodes;
                if((i<4&&prior[0])||(j<4&&prior[1])||(k<4&&prior[2]))++w.copied;
                w.field_hash^=static_cast<std::uint8_t>(s.sdf_bricks_[current].values[i+12*(j+12*k)]);
                w.field_hash*=1099511628211ULL;
            }
            if(visited[index(here)])continue;
            ++w.regions;
            component.clear();component.push_back(here);visited[index(here)]=1;
            for(std::size_t i=0;i<component.size();++i)for(auto delta:faces){
                const auto n=component[i]+delta;
                if(id(n)<0||visited[index(n)])continue;
                visited[index(n)]=1;component.push_back(n);
            }
        }
        for(unsigned i=0;i<3;++i){
            w.certificates+=s.projection_tiles_[i].size();
            w.certificate_rows+=s.projection_rows_[i].size();
            w.certificate_planes+=s.projection_planes_[i].size();
        }
        w.certificate_bytes=s.projectionCacheStats().owned_capacity_bytes;
        w.owned_bytes=s.memoryBytes();
        return w;
    }
};
} // namespace voxics

using namespace voxics;
namespace {
using Clock=std::chrono::steady_clock;
using Access=CollisionFieldReuseTestAccess;
enum Shape {Empty,Point,Separated,Jagged,Holed,Dense,ShapeCount};
constexpr std::array names{"empty","isolated-voxel","separated-islands","jagged","holed","dense-multibrick"};
void check(bool v,const std::string& message){if(!v)throw std::runtime_error(message);}
BrickMap fixture(Shape kind){
    if(kind==Empty)return BrickMap({1,1,1},.125);
    if(kind==Point){BrickMap m({1,1,1},.125);m.setVoxel(0,0,0,1);return m;}
    if(kind==Separated){
        BrickMap m({51,27,33},.125);
        for(auto origin:std::array{IVec3{0,0,0},IVec3{31,1,5},IVec3{4,22,28},IVec3{46,15,26}})
            for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x)
                if(x+y+z<3)m.setVoxel(origin+IVec3{x,y,z},1);
        return m;
    }
    if(kind==Jagged){
        BrickMap m({19,11,15},.1);
        for(int z=0;z<15;++z)for(int x=0;x<19;++x)
            for(int y=0;y<2+(3*x+5*z)%8;++y)
                if((x+2*y+z)%13!=0)m.setVoxel(x,y,z,std::uint16_t((y&3)*1024+1));
        return m;
    }
    if(kind==Holed){
        BrickMap m({21,15,19},.125);
        for(int z=0;z<19;++z)for(int y=0;y<15;++y)for(int x=0;x<21;++x){
            const bool internal=x>=4&&x<=16&&y>=4&&y<=10&&z>=4&&z<=14;
            const bool channel=y>=6&&y<=8&&z>=8&&z<=10;
            const bool notch=x>=16&&y>=11&&z<=4;
            if(!internal&&!channel&&!notch)m.setVoxel(x,y,z,1);
        }
        return m;
    }
    BrickMap m({19,16,17},.1);
    for(int x=0;x<19;++x)for(int y=0;y<16;++y)for(int z=0;z<17;++z)m.setVoxel(x,y,z,1);
    return m;
}
enum QueryGroup {Face,Edge,Corner,Seam,SignedNegative,Flood,GroupCount};
struct Query {Vec3 at;QueryGroup group;};
std::vector<Query> probes(const BrickMap& m){
    std::vector<Query> out;
    const double h=m.voxelSize();
    const auto dims=m.dimensions();
    const auto solid=m.solidVoxels();
    constexpr std::array faces{IVec3{-1,0,0},IVec3{1,0,0},IVec3{0,-1,0},
                                IVec3{0,1,0},IVec3{0,0,-1},IVec3{0,0,1}};
    const auto stride=std::max<std::size_t>(solid.size()/77,1);
    for(std::size_t i=0;i<solid.size();i+=stride){
        const auto p=solid[i];
        const Vec3 c{(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h};
        out.push_back({c,Flood});
        for(unsigned f=0;f<faces.size();++f){
            if(m.occupied(p+faces[f]))continue;
            const int a=f/2,b=(a+1)%3,d=(a+2)%3;
            const double sign=f%2?1.:-1.;
            Vec3 face=c;face[a]=h*(p[a]+(f%2));
            Vec3 delta{};delta[a]=sign*h/16;
            out.push_back({face,Face});
            out.push_back({face+delta,Face});
            out.push_back({face-delta,Face});
            for(double side:{-.5,.5}){
                auto side_edge=face;side_edge[b]+=side*h;
                out.push_back({side_edge,Edge});out.push_back({side_edge+delta,Edge});
                for(double side2:{-.5,.5}){
                    auto corner=side_edge;corner[d]+=side2*h;
                    out.push_back({corner,Corner});out.push_back({corner-delta,Corner});
                }
            }
        }
    }
    constexpr std::array nodes{-24,-17,-16,-15,-9,-8,-7,-1,0,1,7,8,9,15,16,17,23,24,31,32,47,48,63,64,95,96};
    for(int n:nodes)for(unsigned axis=0;axis<3;++axis)for(double phase:{-.125,0.,.125}){
        Vec3 q{dims.x*.31*h,dims.y*.37*h,dims.z*.43*h};
        q[axis]=(n+phase)*h*.5;
        out.push_back({q,n<0?SignedNegative:Seam});
        q[(axis+1)%3]=h*.25;
        out.push_back({q,n<0?SignedNegative:Seam});
    }
    std::uint32_t rng=0x5149ac31U;
    const auto sample=[&](){
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        return double(rng&0xffffU)/65535.;
    };
    for(unsigned i=0;i<128;++i)
        out.push_back({{((dims.x+18)*sample()-9)*h,((dims.y+18)*sample()-9)*h,((dims.z+18)*sample()-9)*h},Flood});
    return out;
}
std::array<std::uint64_t,17> fingerprint(const SdfQuery& q){
    const auto as_bits=[](double d){return std::bit_cast<std::uint64_t>(d);};
    return {as_bits(q.distance),as_bits(q.normal_local.x),as_bits(q.normal_local.y),as_bits(q.normal_local.z),
            as_bits(q.field_value),as_bits(q.field_gradient.x),as_bits(q.field_gradient.y),as_bits(q.field_gradient.z),
            static_cast<std::uint64_t>(q.status),q.boundary_normal,q.field_probes,q.projection_probes,
            q.projection_face_tests,q.scalar_field_probes,q.full_field_probes,
            q.projection_pruned_planes,q.projection_pruned_rows};
}
struct Queries {
    std::uint64_t hash{14695981039346656037ULL},count{},inside{},near{},negative{},negative_valid{},outside{};
    std::array<unsigned,GroupCount> groups{};
};
Queries checkQueries(const BrickMap& map,const CollisionShape& reference,const CollisionShape& reuse,
                     const CollisionShape& bounds){
    Queries result;
    for(const auto& p:probes(map)){
        const auto a=reference.querySdf(p.at),b=reuse.querySdf(p.at);
        const auto keyed=fingerprint(a);
        check(keyed==fingerprint(b)&&keyed==fingerprint(bounds.querySdf(p.at)),
              "public SDF query changed bits/normal/status/certifier work");
        for(auto v:keyed)Access::hash(result.hash,v);
        ++result.count;++result.groups[p.group];
        if(a.status==SdfStatus::OutsideBand)++result.outside;
        if(a.field_value<0)++result.inside;
        if(a.status==SdfStatus::Valid&&std::abs(a.field_value)<=.5*map.voxelSize())++result.near;
        if(p.at.x<0||p.at.y<0||p.at.z<0){
            ++result.negative;
            if(a.status==SdfStatus::Valid)++result.negative_valid;
        }
    }
    return result;
}
void header(std::ostream& out){
    out<<"shape,voxels,field_bricks,stored_nodes,distance_reference,distance_reuse,padded_components,negative_bricks,"
          "no_predecessor_bricks,certificates,certificate_rows,certificate_planes,certificate_bytes,owned_bytes,"
          "field_hash,query_hash,queries,face,edge,corner,"
          "positive_seam,signed_seam,flood,near,inside,negative,negative_valid,outside\n";
}
void row(std::ostream& out,const char* name,const BrickMap& m,const Access::Work& w,const Queries& q){
    out<<name<<','<<m.solidVoxelCount()<<','<<w.bricks<<','<<w.nodes<<','<<w.nodes<<','<<w.nodes-w.copied<<','
       <<w.regions<<','<<w.negative_bricks<<','<<w.no_predecessor<<','<<w.certificates<<','<<w.certificate_rows<<','
       <<w.certificate_planes<<','<<w.certificate_bytes<<','
       <<w.owned_bytes<<','<<w.field_hash<<','<<q.hash<<','<<q.count;
    for(auto v:q.groups)out<<','<<v;
    out<<','<<q.near<<','<<q.inside<<','<<q.negative<<','<<q.negative_valid<<','<<q.outside<<'\n';
}
void correctness(std::ostream* output){
    std::uint64_t near=0,inside=0,negative_valid=0,outside=0;
    if(output)header(*output);
    DeterministicPairExecutor one(1),four(4);
    for(unsigned i=0;i<ShapeCount;++i){
        const auto map=fixture(static_cast<Shape>(i));
        const CollisionShape old(map),opt(map,CollisionFieldBuild::ReuseCompletedHalos);
        const CollisionShape bounds(map,CollisionFieldBuild::ReuseHalosAndTreeBounds);
        const auto transposed_one=Access::independent(map,one),transposed_four=Access::independent(map,four);
        check(Access::exact(old,opt)&&Access::exact(old,bounds)&&Access::exact(old,transposed_one)&&
              Access::exact(old,transposed_four),std::string(names[i])+": native field/certificate differs");
        const auto a=Access::observe(old),b=Access::observe(opt);
        check(a==b&&a==Access::observe(bounds)&&a==Access::observe(transposed_four)&&
              a.nodes==a.bricks*1728&&a.bricks<=1000&&a.owned_bytes<=32ULL*1024*1024,
              "storage or exact-work envelope failed");
        if(i==Empty)check(a.nodes==0&&a.copied==0&&a.regions==0,"empty path allocated field work");
        else check(a.nodes>0&&a.copied>0&&a.copied<a.nodes&&a.certificate_bytes>0,"nonempty work envelope invalid");
        if(i==Separated)check(a.regions>=3,"the separated fixture did not form multiple disjoint padded regions");
        const auto q=checkQueries(map,old,opt,bounds);
        const auto transposed=checkQueries(map,old,transposed_one,transposed_four);
        check(q.count==transposed.count&&q.hash==transposed.hash,"independent node probe receipts changed");
        if(i!=Empty)check(q.groups[Face]&&q.groups[Edge]&&q.groups[Corner]&&q.groups[SignedNegative],
                          "surface or signed-seam query generation is incomplete");
        near+=q.near;inside+=q.inside;negative_valid+=q.negative_valid;outside+=q.outside;
        if(output)row(*output,names[i],map,a,q);
        std::cout<<names[i]<<" exact bytes="<<a.nodes<<" queries="<<q.count<<" certificates="<<a.certificates
                 <<" field_digest="<<a.field_hash<<" probe_digest="<<q.hash<<'\n';
    }
    check(near>0&&inside>0&&negative_valid>0&&outside>0,"corpus did not cover near/interior/valid negative/outside queries");
}
void retainedEditCorrectness(){
    constexpr auto newer=CollisionFieldBuild::ReuseHalosAndTreeBounds;
    // A newly exposed interior face changes a known old negative node more
    // than one full field brick away, despite that sample's sign staying solid.
    BrickMap cavity({24,24,24},.103,{{0},{128}});
    for(int z=0;z<24;++z)for(int y=0;y<24;++y)for(int x=0;x<24;++x)cavity.setVoxel(x,y,z,1);
    const CollisionShape closed(cavity); // native Reference as on initial World add
    const IVec3 drilled{3,16,12},distant{21,32,24}; // field half-coordinates, 6.5h from the nearest new face
    check(distant.x/8-drilled.x/4>=2,"distal probe must skip at least one whole field-brick index");
    cavity.setVoxel(drilled,0);
    const CollisionShape hole(cavity,newer),fast=Access::retained(cavity,closed,drilled,drilled);
    check(Access::exact(hole,fast),"retained hole/seam byte or certificate mismatch");
    const auto before=Access::node(closed,distant),after=Access::node(hole,distant);
    check(before&&after&&*before<*after&&*after<0,
          "hole test did not alter a non-adjacent previously stored inside node");
    checkQueries(cavity,hole,fast,fast);
    // Remove the unique closest exposed tip. The next face is farther away
    // from the same negative-coordinate outside node, not an occupancy change.
    BrickMap tip({24,16,16},.125,{{0},{128}});
    for(int z=0;z<16;++z)for(int y=0;y<16;++y)for(int x=1;x<24;++x)tip.setVoxel(x,y,z,1);
    const IVec3 peg{0,7,8},negative{-1,15,17};
    tip.setVoxel(peg,1);
    const CollisionShape with_tip(tip,newer);
    tip.setVoxel(peg,0);
    const CollisionShape without_tip(tip,newer),reuse_tip=Access::retained(tip,with_tip,peg,peg);
    check(Access::exact(without_tip,reuse_tip),"removed nearest face changed retained raw output");
    const auto near_tip=Access::node(with_tip,negative),next_face=Access::node(without_tip,negative);
    check(near_tip&&next_face&&*near_tip>0&&*near_tip<*next_face,
          "negative-coordinate test did not lose its uniquely closest face");
    checkQueries(tip,without_tip,reuse_tip,reuse_tip);

    const CollisionShape mismatched(BrickMap({2,1,1},.15));
    check(Access::exact(hole,Access::retained(cavity,mismatched,drilled,drilled)),
          "mismatched source metadata did not fall back to the whole rebuild");
    struct RoundingRestore {
        int prior=std::fegetround();
        ~RoundingRestore(){std::fesetround(prior);}
    };
    {
        const RoundingRestore restore;
        if(std::fesetround(FE_DOWNWARD)==0){
            tip.setVoxel(peg,1);
            const CollisionShape directed(tip,newer);
            check(!Access::compatibleArithmetic(directed),"non-nearest source was wrongly marked as reusable");
            check(std::fesetround(restore.prior)==0,"could not restore round-to-nearest mode");
            tip.setVoxel(peg,0);
            const CollisionShape rebuilt(tip,newer);
            check(Access::exact(rebuilt,Access::retained(tip,directed,peg,peg)),
                  "incompatible old arithmetic did not fall back to a whole rebuild");
        }
    }
    const IVec3 left_seam{7,16,12},right_seam{8,16,12};
    cavity.setVoxel(left_seam,0);cavity.setVoxel(right_seam,0);
    const CollisionShape seam(cavity,newer);
    check(Access::exact(seam,Access::retained(cavity,fast,left_seam,right_seam)),
          "a second exact edit across the signed brick seam changed the rebuilt result");

    std::cout<<"incremental hole changes distal raw node "<<int(*before)<<" to "<<int(*after)
             <<"; negative tip node "<<int(*near_tip)<<" to "<<int(*next_face)
             <<"; exact all fields/certificates and fallback.\n";
}
void profile(std::ostream& out,unsigned rounds,bool compare_bounds){
    check(rounds>=12,"at least 12 paired rounds required");
    std::vector<BrickMap> maps;
    std::vector<CollisionShape> refs;
    for(unsigned i=0;i<ShapeCount;++i){
        maps.push_back(fixture(static_cast<Shape>(i)));refs.emplace_back(maps.back());
        const CollisionShape warm(maps.back(),compare_bounds?CollisionFieldBuild::ReuseHalosAndTreeBounds:
                                                               CollisionFieldBuild::ReuseCompletedHalos);
        check(Access::exact(refs.back(),warm),"warmup profile policies differ");
    }
    out<<"round,sequence,shape,policy,elapsed_ns,owned_bytes,field_bricks\n";
    for(unsigned r=0;r<rounds;++r)for(unsigned i=0;i<ShapeCount;++i){
        const auto shape=(r+i)%ShapeCount;
        for(unsigned j=0;j<2;++j){
            const auto policy=(r+shape+j)%2;
            const auto kind=compare_bounds?
                (policy?CollisionFieldBuild::ReuseHalosAndTreeBounds:CollisionFieldBuild::ReuseCompletedHalos):
                (policy?CollisionFieldBuild::ReuseCompletedHalos:CollisionFieldBuild::Reference);
            const auto start=Clock::now();
            const CollisionShape s(maps[shape],kind);
            const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            check(Access::exact(refs[shape],s),"profile rerun changed field bytes or certificate");
            out<<r<<','<<j<<','<<names[shape]<<','<<policy<<','<<elapsed<<','<<s.memoryBytes()<<','<<s.sdfBrickCount()<<'\n';
        }
    }
}
} // namespace

int main(int argc,char** argv){
    try{
        if(argc==1){correctness(nullptr);retainedEditCorrectness();}
        else if(argc==2){
            std::ofstream out(argv[1]);check(bool(out),"cannot create field corpus receipts");
            correctness(&out);out.close();check(bool(out),"cannot save exact corpus receipts");
            retainedEditCorrectness();
        }else if((argc==3||argc==4)&&(std::string_view(argv[1])=="--profile"||
                                     std::string_view(argv[1])=="--profile-bounds")){
            std::ofstream out(argv[2]);check(bool(out),"cannot create paired corpus timings");
            profile(out,argc==4?std::stoul(argv[3]):12,std::string_view(argv[1])=="--profile-bounds");
            out.close();check(bool(out),"cannot save paired timings");
        }else throw std::invalid_argument("usage: test_field_reuse_corpus [corpus.csv | --profile or --profile-bounds timings.csv [rounds]]");
        std::cout<<"PASS: independent field corpus preserves all stored bytes, projection certificates and sampled query bits.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
