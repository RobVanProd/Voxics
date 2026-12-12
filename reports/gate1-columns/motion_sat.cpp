// Offline occupied-cube audit of recorded poses. No World is stepped here.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <map>
#include <set>

namespace {
using namespace overlap_oracle_detail;
using Link=std::pair<unsigned,unsigned>;
constexpr unsigned bodies=216;

void check(bool v,const char* reason) {
    if (!v) throw std::runtime_error(reason);
}

struct PointCloud {
    explicit PointCloud(const Body& b):pose(frame(b)){
        const double edge=b.map.voxelSize();
        for(auto cell:pose.occupied)
            centers.push_back(pose.grid.apply({(cell.x+.5)*edge,(cell.y+.5)*edge,(cell.z+.5)*edge}));
    }
    Frame pose;
    std::vector<Vec3> centers;
};

double depth(const PointCloud& a,const PointCloud& b) {
    if (a.centers.size()>b.centers.size()) return depth(b,a);
    if (!a.pose.bounds.overlaps(b.pose.bounds)) return 0;
    const double h1=a.pose.body->map.voxelSize(),h2=b.pose.body->map.voxelSize();
    const PairAxes axes(a.pose.axes,h1,b.pose.axes,h2);
    // Deliberately independent of the gate's inverse-grid candidate lookup.
    // The sphere filter is rounded out; 15-axis SAT retains the original cubes.
    const double radius2=.75*(h1+h2)*(h1+h2)+1e-12;
    double result=0;
    for(auto p:a.centers)for(auto q:b.centers) {
        if(lengthSquared(q-p)>radius2)continue;
        const auto overlap=axes.overlap(q-p);
        if(overlap)result=std::max(result,*overlap);
    }
    return result;
}

double floorDepth(const PointCloud& cloud){
    const auto& axes=cloud.pose.axes;
    const double h=cloud.pose.body->map.voxelSize();
    const double y=.5*h*(std::abs(axes[0].y)+std::abs(axes[1].y)+std::abs(axes[2].y));
    double result=0;
    for(auto point:cloud.centers)result=std::max(result,y-point.y);
    return result;
}
}

#include "motion_sweep.hpp"
int main() try {
    sweep::controls();
    sweep::Audit audit;
    std::ios::sync_with_stdio(false);
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout.precision(17);
    std::vector<Body> values(bodies+1);
    Rng rng{0x564f5849U};
    std::size_t total=0;
    for(unsigned i=1;i<=bodies;++i) {
        auto& b=values[i];
        std::size_t size=0;
        b.id=i;
        b.map=chunk(i-1,rng,size);total+=size;
        for(unsigned axis=0;axis<3;++axis)(void)rng.signedUnit();
        b.local_com=b.map.massProperties().center;
    }
    check(total==23368,"wrong occupied shapes");
    std::set<Link> queries;
    std::map<Link,unsigned> rows;
    std::array<double,bodies+1> previous_motion{},budgets{};
    std::array<Transform,bodies+1> previous_pose{};
    for(unsigned n=0;n<40*4*4;++n) {
        char tag; unsigned t,sub,phase;
        std::cin>>tag>>t>>sub>>phase;
        check(tag=='F' && t==n/16+1 && sub==n/4%4 && phase==n%4,"incomplete sample");
        std::vector<PointCloud> clouds;
        clouds.reserve(bodies);
        for(unsigned id=1;id<=bodies;++id) {
            unsigned index;double motion,budget;bool exceeded;
            auto& b=values[id];auto& p=b.position;auto& q=b.orientation;
            std::cin>>index>>p.x>>p.y>>p.z>>q.w>>q.x>>q.y>>q.z>>motion>>budget>>exceeded;
            check(id==index && finite(p) && finite(q) && motion>=0 && motion<=.2 && budget>=.0025,
                  "invalid pose or motion");
            if(phase==0){
                check(!motion && !exceeded,"nonzero start");
                if(n)check(previous_pose[id].position==p && previous_pose[id].rotation==q,"pose discontinuity");
                budgets[id]=budget;
            } else check(budget==budgets[id] && motion>=previous_motion[id],"budget or path discontinuity");
            const double eps=64*std::numeric_limits<double>::epsilon()*std::max(budget,b.map.voxelSize());
            check(exceeded==(motion>budget+eps),"envelope disagreement");
            if(exceeded && phase==3)std::cout<<"E "<<t<<' '<<sub<<' '<<id<<' '<<motion<<' '<<budget<<'\n';
            previous_motion[id]=motion;
            previous_pose[id]={p,q};
            clouds.emplace_back(b);
        }
        if(!phase){
            unsigned count,kept;
            std::cin>>count>>kept;
            check(count<=bodies*(bodies+1)/2 && kept<=8*count,"invalid contact budget");
            queries.clear();rows.clear();
            for(unsigned k=0;k<count+kept;++k) {
                unsigned a,b;std::cin>>a>>b;
                check(a<b && b<=bodies,"pair outside domain");
                if(k<count)check(queries.emplace(a,b).second,"duplicate query");
                else check(queries.contains({a,b}) && ++rows[{a,b}]<=8,"constraint not discovered");
            }
        }
        audit.clear();
        double sat=0,floor=0;
        auto record=[&](unsigned a,unsigned b,double distance) {
            audit.current[sweep::index(a,b)]=distance;
            if(distance<=0)return;
            std::cout<<"P "<<a<<' '<<b<<' '<<distance<<' '<<queries.contains({a,b})<<' '<<rows[{a,b}]<<'\n';
        };
        std::cout<<"S "<<t<<' '<<sub<<' '<<phase<<'\n';
        for(unsigned i=0;i<bodies;++i) {
            const double ground=floorDepth(clouds[i]);
            record(0,i+1,ground);floor=std::max(floor,ground);
            for(unsigned j=i+1;j<bodies;++j) {
                const double overlap=depth(clouds[i],clouds[j]);
                record(i+1,j+1,overlap);sat=std::max(sat,overlap);
            }
        }
        audit.advance(phase,values,clouds,queries);
        std::cout<<"M "<<sat<<' '<<floor<<'\n';
    }
    std::cin.exceptions(std::ios::badbit);
    std::cin>>std::ws;
    check(std::cin.eof(),"stale suffix");
    audit.print();
    return std::cout.flush()?0:1;
} catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 1;
}
