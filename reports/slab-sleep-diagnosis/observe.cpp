#include "probe.hpp"
#include "voxics/lab/toy_support_batch_fixture.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using namespace voxics::lab::batch_checkpoint;

struct CSV {
    std::ofstream file;
    CSV(const std::filesystem::path& path,const char* header):file(path){
        if(!file)throw std::runtime_error("cannot write observation file");
        file<<std::setprecision(17)<<header<<'\n';
    }
};
struct Output {
    CSV frames,phases,guards,rows;
    observe::Streams streams;
    explicit Output(const std::filesystem::path& out):
      frames(out/"frames.csv","tick,id,hash,sleeping,timer,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz,corner_floor,min_body_aabb_gap,linear_K,angular_K,potential,total"),
      phases(out/"substeps.csv","tick,sub,phase,id,sleeping,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz,linear_K,angular_K"),
      guards(out/"sleep.csv","tick,id,island,supported,quiet,enabled,mask,sleeping_prior,timer_prior,speed,angular,correction,correction_angular,penetration,discovery_penetration,envelope"),
      rows(out/"contacts.csv","tick,sub,phase,a,b,feature,kind,separation,normal_impulse,nx,ny,nz,tx,ty,tz,ax,ay,az,bx,by,bz,restitution_target,margin,kept"),
      streams{&phases.file,&guards.file,&rows.file}{}
};
struct CornerOracle {
    std::map<BodyId,std::vector<Vec3>> corners;
    double floor(const World& w,const Body& b){
        auto& samples=corners[b.id];
        if(samples.empty()){
            const auto h=b.map.voxelSize();
            for(auto p:b.map.solidVoxels())for(unsigned mask=0;mask<8;++mask)
                samples.push_back({h*(p.x+((mask&1)!=0)),h*(p.y+((mask&2)!=0)),h*(p.z+((mask&4)!=0))});
        }
        const auto t=b.gridTransform();
        const auto plane=w.body(0).gridTransform();
        const Vec3 n=rotate(plane.rotation,{0,1,0});
        double low=std::numeric_limits<double>::infinity();
        for(auto corner:samples)low=std::min(low,dot(n,t.apply(corner)-plane.position));
        return low;
    }
};
double gap(const World& w,const Body& b) {
    const auto x=transformed(b.shape->localBounds(),b.gridTransform());
    double result=std::numeric_limits<double>::infinity();
    for(const auto& o:w.bodies())if(o.id!=b.id&&o.kind==BodyKind::Voxel) {
        const auto y=transformed(o.shape->localBounds(),o.gridTransform());
        const double separation=std::max({y.min.x-x.max.x,y.min.y-x.max.y,y.min.z-x.max.z,
                                          x.min.x-y.max.x,x.min.y-y.max.y,x.min.z-y.max.z});
        result=std::min(result,separation);
    }
    return w.bodies().size()==2?1.e9:result; // pair absent in minimal world
}
void frame(Output& out,CornerOracle& oracle,const World& w){
    const auto hash=w.stateHash();
    for(const auto& b:w.bodies())if(!b.is_static){
        auto& f=out.frames.file;
        f<<w.tick()<<','<<b.id<<','<<hash<<','<<b.sleeping<<','<<b.sleep_timer;
        observe::vector(f,b.position);
        f<<','<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z;
        observe::vector(f,b.linear_velocity);observe::vector(f,b.angular_velocity);
        const auto local=inverseRotate(b.orientation,b.angular_velocity);
        const double linear=.5*b.mass*lengthSquared(b.linear_velocity);
        const double angular=.5*dot(local,b.inertia_local*local);
        const double potential=-b.mass*dot(w.config().gravity,b.position);
        f<<','<<oracle.floor(w,b)<<','<<gap(w,b)<<','<<linear<<','<<angular<<','<<potential
         <<','<<linear+angular+potential<<'\n';
    }
}
void batch(Output& out,std::string_view kind,unsigned workers,bool reverse){
    const bool mixed=kind=="mixed",compact=kind=="compact";
    Fixture fixture(workers,mixed,compact?Layout::Compact:Layout::Slabs);
    CornerOracle oracle;
    auto& w=fixture.w;
    const unsigned end=compact?260:600;
    std::vector<std::uint64_t> hashes;
    for(unsigned pass=0;pass<2;++pass){
        w.resetBaseline();
        if(w.stateHash()!=fixture.baseline||w.tick()!=boundary)throw std::logic_error("batch baseline drift");
        observe::active=pass?nullptr:&out.streams;
        (void)fixture.advance(ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse,reverse!=bool(pass));
        for(;;){
            const auto h=w.stateHash();
            if(!pass){hashes.push_back(h);frame(out,oracle,w);}
            else if(hashes.at(w.tick()-boundary-1)!=h)throw std::logic_error("observer or reverse replay changed state");
            if(w.tick()==end)break;
            w.step();
        }
        observe::active=nullptr;
    }
}
void minimal(Output& out,std::string_view kind,unsigned workers){
    const bool flat=kind=="flat",origin=kind=="origin",shifted=kind=="shifted";
    WorldConfig config;
    config.gravity={0,-1,0};
    config.narrowphase_threads=workers;
    World w(config);
    w.addStaticPlane({{shifted?5.:0.,0,0},{}});
    const IVec3 dims=flat?IVec3{4,1,3}:IVec3{1,4,3};
    BrickMap prop(dims,.125,{{0},{128},{256},{384}});
    for(int z=0;z<dims.z;++z)for(int y=0;y<dims.y;++y)for(int x=0;x<dims.x;++x)prop.setVoxel(x,y,z,0xc01);
    w.addBody(std::move(prop),{{origin?0.:5.,3.25,.25},{}});
    CornerOracle oracle;
    w.captureBaseline();
    std::vector<std::uint64_t> hashes;
    for(unsigned pass=0;pass<2;++pass){
        w.resetBaseline();
        observe::active=pass?nullptr:&out.streams;
        for(unsigned t=1;t<=580;++t){
            w.step();
            if(!pass){hashes.push_back(w.stateHash());frame(out,oracle,w);}
            else if(hashes.at(t-1)!=w.stateHash())throw std::logic_error("minimal observed/unobserved replay diverged");
        }
        observe::active=nullptr;
    }
}
int main(int argc,char** argv){
    try{
        if(argc!=5)throw std::invalid_argument("usage: observe <both|mixed|compact|origin|offset|shifted|flat> <1|4> <forward|reverse> <output-dir>");
        const std::string_view kind=argv[1],order=argv[3];
        const auto workers=std::stoul(argv[2]);
        if((workers!=1&&workers!=4)||(order!="forward"&&order!="reverse"))throw std::invalid_argument("bad observation policy");
        const auto path=std::filesystem::path(argv[4]);
        std::filesystem::create_directories(path);
        Output output(path);
        if(kind=="both"||kind=="mixed"||kind=="compact")batch(output,kind,workers,order=="reverse");
        else if(kind=="origin"||kind=="offset"||kind=="shifted"||kind=="flat")
            minimal(output,kind,workers);
        else throw std::invalid_argument("unknown observation kind");
        std::cout<<kind<<": exact probed/non-probed rollback, "<<workers<<" total workers\n";
    }catch(const std::exception& e){
        observe::active=nullptr;
        std::cerr<<"observation failed: "<<e.what()<<'\n';
        return 1;
    }
}
