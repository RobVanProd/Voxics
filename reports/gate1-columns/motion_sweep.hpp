// Offline only. Included by motion_sat.cpp after PointCloud and depth().
namespace sweep {
constexpr double pad=1e-10, resolution=.00005;
constexpr unsigned limit_depth=15;
using Index=std::size_t;
constexpr Index stride=bodies+1;
constexpr Index index(unsigned a,unsigned b){return a*stride+b;}

struct Motion {
    Transform start{};
    Vec3 delta{},spin{};
    double rotation_travel{};
    Transform sample(double f)const {
        return {start.position+delta*f,integrateRotation(start.rotation,spin*f)};
    }
};

Motion motion(Transform start,const Body& end) {
    Motion r;
    r.start=start;
    r.delta=end.position-start.position;
    const auto turn=normalized(end.orientation*conjugate(start.rotation));
    const Vec3 axis{turn.x,turn.y,turn.z};
    const double s=length(axis),angle=2*std::atan2(s,turn.w);
    check(turn.w>0 && angle<1,"ambiguous orientation path");
    if(s>0)r.spin=axis*(angle/s);
    const auto target=r.sample(1).rotation;
    check(std::max({std::abs(target.w-end.orientation.w),std::abs(target.x-end.orientation.x),
                    std::abs(target.y-end.orientation.y),std::abs(target.z-end.orientation.z)})<1e-12,
          "rotation interpolation did not reproduce endpoint");
    const auto dims=end.map.dimensions();
    const auto extent=Vec3{double(dims.x),double(dims.y),double(dims.z)}*end.map.voxelSize();
    r.rotation_travel=length(max(abs(end.local_com),abs(extent-end.local_com)))*angle;
    return r;
}

// Upper bound on signed overlap using the same fixed world axes for all
// occupied cube pairs. A negative bound certifies separation at a sample.
double box_bound(const Aabb& a,const Aabb& b) {
    double upper=std::numeric_limits<double>::infinity();
    for(int i=0;i<3;++i)upper=std::min({upper,a.max[i]-b.min[i],b.max[i]-a.min[i]});
    return upper;
}

// Bound every cube pair, including disjoint ones. Freezing each separating
// axis at this sample gives a valid upper bound even when axes turn later.
// Use sphere separation as an optional cheaper signed upper bound.
double signed_upper(const PointCloud& a,const PointCloud& b) {
    const double box=box_bound(a.pose.bounds,b.pose.bounds);
    if(box<0)return box;
    const double h1=a.pose.body->map.voxelSize(),h2=b.pose.body->map.voxelSize();
    const PairAxes axes(a.pose.axes,h1,b.pose.axes,h2);
    const double radius=std::sqrt(3.)*.5*(h1+h2);
    double result=-std::numeric_limits<double>::infinity();
    for(auto p:a.centers)for(auto q:b.centers) {
        const auto delta=q-p;
        double upper=radius-length(delta);
        if(upper<=result)continue;
        for(unsigned i=0;i<axes.count && upper>result;++i)
            upper=std::min(upper,axes.radius_sums[i]-std::abs(dot(delta,axes.directions[i])));
        result=std::max(result,upper);
    }
    return result;
}

struct Proof {
    double lower{},upper{};
    std::uint64_t intervals{},midpoints{},unresolved{},witnesses{};
};

template<class Sample>
double bound(Proof& tally,double a,double b,double travel,double left,double right,
             double limit,Sample& sample,unsigned level,unsigned& budget) {
    // min(a + f*v, b + (1-f)*v) <= (a+b+v)/2 throughout.
    const double hi=.5*(a+b+travel*(right-left))+pad;
    const double measured=std::max({0.,a,b});
    check(hi+pad>=std::max(a,b) || std::max(a,b)<=0 || a<0 || b<0,
          "inconsistent positive endpoint upper bound");
    tally.lower=std::max(tally.lower,measured);
    if(hi<=limit || (measured>limit && hi<=measured+resolution))return std::max(0.,hi);
    if(level==limit_depth || budget==0) {
        ++tally.unresolved;
        return std::max(0.,hi);
    }
    const double f=.5*(left+right);
    --budget;++tally.midpoints;
    const double m=sample(f);
    const double l=bound(tally,a,m,travel,left,f,limit,sample,level+1,budget);
    const double r=bound(tally,m,b,travel,f,right,limit,sample,level+1,budget);
    return std::max(l,r);
}

void controls() {
    // Equal 100 mm cubes, one crosses the other at f=.375; both endpoints
    // are separated. A check of the endpoints (or any zero-motion estimate)
    // alone would miss the 100 mm depth. A lateral gap must stay clear.
    const auto crossing=[](double f){return .1-std::abs(.4*f-.15);};
    const auto miss=[](double f){return std::min(-.003,.1-std::abs(.4*f-.15));};
    for(const bool hit:{false,true}){
        const auto sample=[&](double f){return hit?crossing(f):miss(f);};
        Proof q;
        unsigned budget=1024;
        const auto upper=bound(q,sample(0),sample(1),.4,0,1,hit?.025:0.,sample,0,budget);
        check(!q.unresolved && q.midpoints && (hit?
              (std::abs(q.lower-.1)<pad && upper>=q.lower && upper-q.lower<=resolution):
              (q.lower==0 && upper==0)),"crossing/miss control");
    }
    Proof limited;
    unsigned budget=0;
    const auto high=bound(limited,crossing(0),crossing(1),.4,0,1,.025,crossing,0,budget);
    check(limited.unresolved && high>.025,"exhausted bound must remain open");
}

struct Audit {
    std::array<Transform,stride> last_pose{};
    std::array<Aabb,stride> last_bounds{};
    std::vector<double> previous=std::vector<double>(stride*stride);
    std::vector<double> current=std::vector<double>(stride*stride);
    std::array<Motion,stride> paths{};
    std::array<Proof,3> total{};
    std::vector<Body> proxy;

    void clear() {std::fill(current.begin(),current.end(),0);}
    void advance(unsigned phase,const std::vector<Body>& values,const std::vector<PointCloud>& clouds,
                 const std::set<Link>& queries) {
        if(proxy.empty())proxy=values;
        if(phase) {
            for(unsigned id=1;id<=bodies;++id)paths[id]=motion(last_pose[id],values[id]);
            for(unsigned a=0;a<bodies;++a)for(unsigned b=a+1;b<=bodies;++b) {
                const bool queried=queries.contains({a,b});
                const unsigned category=queried?(a?0:1):2;
                auto& tally=total[category];
                ++tally.intervals;
                const double limit=queried?.025:0.;
                const auto slot=index(a,b);
                double l=previous[slot],r=current[slot];
                if(!queried) {
                    if(a) {
                        l=std::min(l,box_bound(last_bounds[a],last_bounds[b]));
                        r=std::min(r,box_bound(clouds[a-1].pose.bounds,clouds[b-1].pose.bounds));
                    } else {
                        l=std::min(l,-last_bounds[b].min.y);r=std::min(r,-clouds[b-1].pose.bounds.min.y);
                    }
                }
                const double travel=length(paths[a].delta-paths[b].delta)
                    +paths[a].rotation_travel+paths[b].rotation_travel;
                const auto at=[&](unsigned id,double f) {
                    auto& body=proxy.at(id);
                    const auto t=paths[id].sample(f);
                    body.position=t.position;body.orientation=t.rotation;
                    return PointCloud(body);
                };
                const auto sample=[&](double f) {
                    const auto other=at(b,f);
                    if(a)return signed_upper(at(a,f),other);
                    const auto& axes=other.pose.axes;
                    const double h=other.pose.body->map.voxelSize();
                    const double y=.5*h*(std::abs(axes[0].y)+std::abs(axes[1].y)+std::abs(axes[2].y));
                    double value=-std::numeric_limits<double>::infinity();
                    for(auto p:other.centers)value=std::max(value,y-p.y);
                    return value;
                };
                unsigned budget=1024;
                Proof pair;
                // Keep improving the largest certified interval in each
                // class, not just the intervals that approach the gate.
                const double target=queried?std::min(limit,std::max({tally.lower,l,r})+resolution):0.;
                const auto hi=bound(pair,l,r,travel,0,1,target,sample,0,budget);
                tally.lower=std::max(tally.lower,pair.lower);tally.upper=std::max(tally.upper,hi);
                tally.midpoints+=pair.midpoints;
                tally.witnesses+=pair.lower>limit;
                if(pair.unresolved)++tally.unresolved;
                check(hi+pad>=pair.lower,"sample escaped interval bound");
            }
        }
        for(unsigned i=1;i<=bodies;++i){
            last_pose[i]={values[i].position,values[i].orientation};
            last_bounds[i]=clouds[i-1].pose.bounds;
        }
        previous.swap(current);
    }
    void print()const {
        for(unsigned k=0;k<total.size();++k) {
            const auto& p=total[k];
            std::cout<<"W "<<k<<' '<<p.intervals<<' '<<p.midpoints<<' '<<p.lower<<' '
                     <<p.upper<<' '<<p.unresolved<<' '<<p.witnesses<<'\n';
        }
    }
};
} // namespace sweep
