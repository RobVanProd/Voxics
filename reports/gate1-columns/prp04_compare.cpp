// C2. Ask the geometry function about captured inputs, never a live World.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "prp04_edge_contact.hpp"

#include <map>
#include <memory>
#include <set>

namespace {
using namespace voxics::open_edge;
void insist(bool ok,const char* why){ if(!ok)throw std::runtime_error(why); }
void close(double a,double b){ insist(std::abs(a-b)<1.e-10,"scalar invariance"); }
void close(Vec3 a,Vec3 b){ insist(length(a-b)<1.e-10,"vector invariance"); }
void get(std::istream& in,Vec3& v){in>>v.x>>v.y>>v.z;}
void vec(Vec3 v){std::cout<<','<<v.x<<','<<v.y<<','<<v.z;}

void synthetic() {
    // Every possible 2x2 cross section around a z segment, including
    // internal seams, either diagonal convention, and re-entrant edges.
    for(unsigned solid=1;solid<16;++solid){
        BrickMap m({2,2,1},.1);
        for(unsigned i=0;i<4;++i)if(solid&(1U<<i))m.setVoxel(i%2,i/2,0,1);
        CollisionShape shape(m);
        unsigned count=0;
        std::set<unsigned> ids;
        features(shape,[&](const Edge& e){
            insist(ids.insert(e.id).second,"duplicate key");
            if(e.axis==2 && length(e.local-Vec3{.1,.1,0})<1.e-12)++count;
        });
        insist(count==unsigned(std::has_single_bit(solid)),"bad convex incidence");
    }
    BrickMap box({10,10,10},.1);
    for(int i=0;i<1000;++i)box.setVoxel(i%10,i/10%10,i/100,1);
    CollisionShape large(box);
    Pose p{&large,{},{},{},{}};
    auto bad=search(p,p,.005,1./240);
    insist(bad.unsupported && !bad.pairs && !bad.eligible,"capacity partial");
}

void audit(Pose a,Pose b,double margin) {
    constexpr double h=1./240;
    const auto x=search(a,b,margin,h),y=search(b,a,margin,h);
    insist(!x.unsupported && !y.unsupported && x.eligible==y.eligible,"symmetry");
    std::cout<<','<<x.pairs<<','<<x.tested<<','<<x.geometric<<','<<x.approaching<<','<<x.eligible;
    if(!x.eligible)return;
    const auto& p=x.first;
    close(p.a,y.first.b);close(p.b,y.first.a);close(p.n,-y.first.n);
    close(p.gap,y.first.gap);close(p.vn,y.first.vn);close(p.clearance,y.first.clearance);
    close(p.entry,y.first.entry);
    close(a.frame.apply(p.a)-b.frame.apply(p.b),p.n*p.gap);
    close(length(p.n),1.);
    std::cout<<','<<p.gap<<','<<p.vn<<','<<p.clearance<<','<<p.entry;
    vec(p.a);vec(p.b);vec(p.n);
    const Vec3 d={1.,-4.,3.5};
    a.frame.position+=d;a.com+=d;b.frame.position+=d;b.com+=d;
    const auto t=search(a,b,margin,h);
    insist(t.eligible==x.eligible && t.first.feature==p.feature,"translation");
    close(p.a,t.first.a);close(p.b,t.first.b);close(p.n,t.first.n);close(p.gap,t.first.gap);
    close(p.vn,t.first.vn);
    a.w=b.w={};
    a.v=b.v={13,-25,9};
    insist(!search(a,b,margin,h).eligible,"stationary pair");
    if(x.geometric==1 && p.gap>1.e-9){
        a.v=b.v+p.n;
        insist(!search(a,b,margin,h).eligible,"separation");
        a.v=b.v+cross(p.n,{1,0,0});
        insist(!search(a,b,margin,h).eligible,"slide");
        a.v=b.v-p.n*(.5*p.gap/h);
        insist(!search(a,b,margin,h).eligible,"too slow");
        a.v=b.v-p.n*(2*p.gap/h);
        insist(!search(a,b,p.gap*.5,h).eligible,"too far");
    }
    std::cout<<','<<(x.geometric==1 && p.gap>1.e-9);
}
}

int main(int argc,char** argv)try {
    if(argc==1){synthetic();return 0;}
    if(argc!=2)throw std::invalid_argument("seed or no arguments");
    std::cout<<std::setprecision(17);
    Rng rng{std::uint32_t(std::stoul(argv[1]))};
    std::vector<BrickMap> maps;
    std::map<unsigned,std::unique_ptr<CollisionShape>> fields;
    for(int i=0;i<216;++i){
        std::size_t count=0;
        maps.push_back(chunk(i,rng,count));
        for(int n=0;n<3;++n)rng.next();
    }
    std::string line;
    while(std::getline(std::cin,line)){
        if(!line.starts_with("E,"))continue;
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream in(line);
        char kind{};unsigned t,s,i,j;double reach,margin;
        unsigned spec,pen,queries,invalid;
        in>>kind>>t>>s>>i>>j>>reach>>margin>>spec>>pen>>queries>>invalid;
        auto readPose=[&](unsigned k) {
            auto& ref=fields[k];
            if(!ref)ref=std::make_unique<CollisionShape>(maps.at(k-1));
            Pose p{ref.get(),{},{},{},{}};
            get(in,p.frame.position);
            auto& q=p.frame.rotation;
            in>>q.w>>q.x>>q.y>>q.z;
            get(in,p.com);get(in,p.v);get(in,p.w);
            double mass,radius;
            in>>mass>>radius;
            close(mass,maps.at(k-1).massProperties().mass);
            return p;
        };
        Pose a=readPose(i),b=readPose(j);
        insist(in && !invalid && queries && i<j && reach>margin,"event");
        std::cout<<t<<','<<s<<','<<i<<','<<j;
        audit(a,b,margin);
        std::cout<<'\n';
    }
    return std::cin.eof() && std::cout.flush()?0:1;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 2;
}
