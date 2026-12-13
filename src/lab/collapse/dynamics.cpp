#include "dynamics.hpp"
#include "contact.hpp"
#ifndef __EMSCRIPTEN__
#include "voxics/narrowphase_executor.hpp"
#endif

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string>

namespace voxics::lab::collapse {
namespace {
using Clock=std::chrono::steady_clock;
constexpr double skin=.002,slop=.0015,friction=.62;
constexpr double max_travel=2*cell;
constexpr int quiet_ticks=24;

struct Velocity {
    Vec3 v,w;
    Vec3 at(Vec3 arm) const { return v+cross(w,arm); }
};

struct State {
    Velocity speed{},correction{};
    double im{};
    Mat3 inv{};
    void push(Velocity& dest,Vec3 arm,Vec3 p) const {
        dest.v+=p*im;
        dest.w+=inv*cross(arm,p);
    }
    Vec3 response(Vec3 arm,Vec3 p) const {
        return p*im+cross(inv*cross(arm,p),arm);
    }
};

struct Geometry {
    Aabb bounds;
    std::array<collision::Shape,2> boxes;
    int count{};
    double margin{};
    std::span<const collision::Shape> shapes() const { return {boxes.data(),size_t(count)}; }
};

struct Pair { int a,b; };

struct Contact {
    Vec3 point,normal,friction_impulse;
    double impulse{};
};
struct CachedPatch {
    Pair pair;
    std::array<Contact,8> contacts;
    int count{};
};

struct Row {
    Vec3 ra,rb,normal,normal_response;
    Vec3 t1,t2;
    double mass,inv11,inv12,inv22;
    double gap,target,closing,split;
    double lambda;
    Vec3 lateral;

    void init(const State& a,const State& b) {
        auto kernel=[&](Vec3 p){return a.response(ra,p)+b.response(rb,p);};
        normal_response=kernel(normal);
        mass=1/dot(normal,normal_response);
        t1=std::abs(normal.x)>.7?normalized(Vec3{normal.y,-normal.x,0}):
                                    normalized(Vec3{0,normal.z,-normal.y});
        t2=cross(normal,t1);
        Vec3 u=kernel(t1),v=kernel(t2);
        double xx=dot(u,t1),xy=dot(u,t2),yy=dot(v,t2);
        double det=xx*yy-xy*xy;
        inv11=yy/det;
        inv12=-xy/det;
        inv22=xx/det;
    }
    void normalSolve(State& a,State& b,double relaxation) {
        Vec3 relative=b.speed.at(rb)-a.speed.at(ra);
        double error=target-dot(normal,relative);
        if(error<=0 && !split) return;
        double next=std::max(0.,split+relaxation*mass*error);
        Vec3 diff=normal*(next-split);
        a.push(a.speed,ra,-diff);
        b.push(b.speed,rb,diff);
        lambda+=next-split;
        split=next;
    }
    void solve(State& a,State& b) {
        Vec3 relative=b.speed.at(rb)-a.speed.at(ra);
        double next=std::max(0.,lambda+mass*(target-dot(normal,relative)));
        if(next==0 && lambda==0) return;
        double delta=next-lambda;
        lambda=next;
        relative+=normal_response*delta;
        double u=dot(relative,t1),v=dot(relative,t2);
        Vec3 slide=lateral-t1*(inv11*u+inv12*v)-t2*(inv12*u+inv22*v);
        double bound=friction*lambda;
        if(lengthSquared(slide)>bound*bound) slide*=bound/length(slide);
        Vec3 diff=normal*delta+(slide-lateral);
        a.push(a.speed,ra,-diff);
        b.push(b.speed,rb,diff);
        lateral=slide;
    }
};

struct Block { Pair pair; int start,count; };
struct Rest {
    double overlap{},shift{},turn{};
    bool supported{},awake{};
    int quiet{};
};
struct Islands {
    std::vector<int> p;
    void reset(int count) {
        p.resize(count);
        std::iota(p.begin(),p.end(),0);
    }
    int root(int i) {
        while(p[i]!=i) { p[i]=p[p[i]]; i=p[i]; }
        return i;
    }
    void join(int a,int b) {
        a=root(a); b=root(b);
        if(a!=b) p[std::max(a,b)]=std::min(a,b);
    }
};
} // namespace

// Internal index zero is the analytical plane. Positive indices map to the
// kit via i-1, including dormant slots. The input order never names a thread.
struct Dynamics::Solver {
    Simulation& sim;
    int substeps{4};
    static constexpr int iterations=8;
    double h{dt/4},warm_scale{1};
    const int count;
    std::vector<State> state;
    std::vector<Geometry> geo;
    std::vector<Rest> rest;
    std::vector<int> order,index;
    std::vector<Pair> pairs,touching;
    std::vector<collision::Patch> hits;
    std::vector<collision::Hints> hints;
    std::vector<Row> rows;
    std::vector<Block> blocks;
    std::vector<CachedPatch> cache;
    Islands islands;
#ifndef __EMSCRIPTEN__
    std::unique_ptr<DeterministicPairExecutor> pool;
#endif
    explicit Solver(Simulation& s): sim(s),count(int(s.body_.size())+1),
        state(count),geo(count),rest(count),index(count*count,-1) {
        if(!s.config_.workers || s.config_.workers>64) throw std::invalid_argument("bad worker count");
#ifndef __EMSCRIPTEN__
        if(s.config_.workers>1) pool=std::make_unique<DeterministicPairExecutor>(s.config_.workers);
#else
        if(s.config_.workers!=1) throw std::invalid_argument("browser build is single threaded");
#endif
        order.reserve(count);
        pairs.reserve(count*6);
        hits.reserve(count*6);
        blocks.reserve(count*4);
        cache.reserve(count*4);
        rows.reserve(count*12);
        reset();
    }

    Motion& body(int i) { return sim.body_[i-1]; }
    const Part& part(int i) const { return sim.scene_.pieces[i-1]; }
    bool loose(int i) { return i && body(i).phase==Phase::Loose; }
    bool moving(int i) { return loose(i) && !body(i).sleeping; }

    void reset() {
        substeps=4;h=dt/substeps;warm_scale=1;
        cache.clear();
        hints.assign(count*count,{});
        touching.clear();
        std::fill(index.begin(),index.end(),-1);
        state[0]={};
        islands.reset(count);
    }

    void activate(int i) {
        auto& b=body(i);
        if(b.sleeping) ++sim.stats_.wakeups;
        b.quiet=0;
        b.sleeping=false;
    }

    void wake(int id) {
        // An edited support wakes only its touching dynamic islands. Static
        // neighbours and the ground never merge otherwise unrelated heaps.
        int target=id+1;
        std::array<unsigned char,nodes*12+1> mark{};
        if(count>int(mark.size())) throw std::length_error("building exceeds wake table");
        if(loose(target)) mark[islands.root(target)]=1;
        for(auto [a,b]:touching) {
            if(a==target && loose(b)) mark[islands.root(b)]=1;
            if(b==target && loose(a)) mark[islands.root(a)]=1;
        }
        for(int i=1;i<count;++i) if(loose(i) && mark[islands.root(i)]) activate(i);
    }

    void geometry() {
        order.clear();
        pairs.clear();
        for(int i=1;i<count;++i) {
            const auto& b=body(i);
            if(!b.visible()) continue;
            const Part& p=part(i);
            auto& g=geo[i];
            g.count=0;
            g.bounds={};
            for(auto box:p.solids) {
                if(g.count==int(g.boxes.size())) throw std::length_error("kit shape overflow");
                auto& t=g.boxes[g.count++];
                t=collision::transform(box,b.position,b.rotation);
                g.bounds.include(t.bounds.min);
                g.bounds.include(t.bounds.max);
            }
            const auto& m=p.mass;
            auto& x=state[i];
            x.speed={b.velocity,b.omega};
            x.correction={};
            x.im=loose(i)?m.inverse_mass:0;
            Mat3 r=rotationMatrix(b.rotation);
            x.inv=loose(i)?r*m.inverse_inertia*transpose(r):Mat3{};
            const double spin=h*length(b.omega)*p.radius;
            const double travel=h*length(b.velocity)+spin;
            if(!std::isfinite(travel) || travel>max_travel) throw std::runtime_error("predicted motion exceeds two cells");
            g.margin=travel+h*h*length(sim.config_.gravity);
            const auto shift=b.velocity*h;
            g.bounds={g.bounds.min+min(shift,{}),g.bounds.max+max(shift,{})};
            g.bounds=g.bounds.expanded(skin*.5+spin+h*h*length(sim.config_.gravity));
            if(x.im && g.bounds.min.y<=skin*.5) pairs.push_back({0,i});
            order.push_back(i);
        }
        std::sort(order.begin(),order.end(),[&](int i,int j){
            auto x=geo[i].bounds.min.x,y=geo[j].bounds.min.x;
            return x==y?i<j:x<y;
        });
        for(int u=0;u<int(order.size());++u) {
            int i=order[u];
            auto& box=geo[i].bounds;
            for(int v=u+1;v<int(order.size());++v) {
                int j=order[v];
                if(geo[j].bounds.min.x>box.max.x) break;
                if(!state[i].im && !state[j].im) continue;
                if(box.overlaps(geo[j].bounds)) pairs.push_back({std::min(i,j),std::max(i,j)});
            }
        }
        // Reuse result storage. Only the first pairs.size() slots are read.
        // Each unordered pair occurs once, so the same worker also owns
        // its hint slot. Both arrays are sized before dispatch.
        if(hits.size()<pairs.size()) hits.resize(pairs.size());
        auto find=[&](size_t k) {
            auto [a,b]=pairs[k];
            collision::discover(hits[k],geo[a].shapes(),geo[b].shapes(),
                                skin+geo[a].margin+geo[b].margin,hints[count*a+b]);
        };
#ifndef __EMSCRIPTEN__
        if(pool && pairs.size()>=32) {
            // Amortize the executor's atomic work selection over small
            // consecutive batches. Constraint order remains the pair order.
            constexpr size_t batch=16;
            pool->parallelFor((pairs.size()+batch-1)/batch,[&](size_t group) {
                auto end=std::min((group+1)*batch,pairs.size());
                for(size_t k=group*batch;k<end;++k) find(k);
            });
        }
        else
#endif
            for(size_t k=0;k<pairs.size();++k) find(k);
        sim.stats_.pairs+=int(pairs.size());
    }

    void connect() {
        islands.reset(count);
        for(int i=1;i<count;++i) {
            rest[i].supported=rest[i].awake=false;
            rest[i].quiet=quiet_ticks;
        }
        touching.clear();
        for(size_t k=0;k<pairs.size();++k) if(hits[k].count) {
            auto [a,b]=pairs[k];
            touching.push_back({a,b});
            if(loose(a) && loose(b)) islands.join(a,b);
        }
        for(int i=1;i<count;++i) if(moving(i)) rest[islands.root(i)].awake=true;
        for(int i=1;i<count;++i) if(loose(i)) {
            if(body(i).sleeping && rest[islands.root(i)].awake) activate(i);
            if(moving(i)) state[i].speed.v+=sim.config_.gravity*h;
        }
    }

    void prepare() {
        int cursor=0;
        blocks.clear();
        for(size_t k=0;k<pairs.size();++k) if(hits[k].count) {
            auto [i,j]=pairs[k];
            State& a=state[i];
            State& b=state[j];
            if(!a.im || !b.im) rest[islands.root(a.im?i:j)].supported=true;
            if(!moving(i) && !moving(j)) continue;
            int old=index[count*i+j];
            int used=0;
            Block block{{i,j},cursor,0};
            int end=cursor+hits[k].count;
            if(end>int(rows.size())) rows.resize(end);
            for(int t=0;t<hits[k].count;++t) {
                const auto& hit=hits[k].hits[t];
                const Vec3 normal=hit.normal;
                auto& r=rows[cursor++];
                ++block.count;
                r.ra=i?hit.point-body(i).position:Vec3{};
                r.rb=hit.point-body(j).position;
                r.normal=normal;
                r.init(a,b);
                r.gap=hit.gap;
                rest[i].overlap=std::max(rest[i].overlap,-hit.gap);
                rest[j].overlap=std::max(rest[j].overlap,-hit.gap);
                sim.stats_.peak_overlap=std::max(sim.stats_.peak_overlap,-hit.gap);
                r.split=0;
                r.closing=dot(normal,a.speed.at(r.ra)-b.speed.at(r.rb));
                r.target=-std::max(0.,hit.gap)/h;
                r.lambda=0;
                r.lateral={};
                if(old>=0 && hit.gap<skin) {
                    const auto& prev=cache[old];
                    int winner=-1;
                    double distance=.06*.06;
                    for(int l=0;l<prev.count;++l) {
                        const auto& c=prev.contacts[l];
                        if((used&(1<<l)) || dot(normal,c.normal)<.95) continue;
                        double d=lengthSquared(hit.point-c.point);
                        if(d<distance) { distance=d;winner=l; }
                    }
                    if(winner>=0) {
                        used|=1<<winner;
                        const auto& c=prev.contacts[winner];
                        r.lambda=c.impulse*warm_scale;
                        r.lateral=(c.friction_impulse-normal*dot(normal,c.friction_impulse))*warm_scale;
                    }
                }
            }
            blocks.push_back(block);
        }
        sim.stats_.contacts+=cursor;
    }

    void rolling() {
        constexpr double lever=.040,twist=.020;
        for(auto [pair,start,size]:blocks) {
            auto [i,j]=pair;
            double impulse=0;
            for(int t=0;t<size;++t) impulse+=rows[start+t].lambda;
            if(impulse>0) {
                // Rough faces resist rolling. Equal and opposite angular
                // impulses are bounded by the current normal impulse
                // times a 40 mm rolling or 20 mm twisting arm, and by
                // the energy-minimising impulse along each direction.
                // No torque without load, and no drag in free flight.
                State& a=state[i]; State& b=state[j];
                Vec3 relative=b.speed.w-a.speed.w;
                Vec3 n=rows[start].normal;
                Vec3 roll=relative-n*dot(relative,n);
                if(lengthSquared(roll)>1e-20) {
                    Vec3 axis=normalized(roll);
                    Vec3 ia=a.inv*axis,ib=b.inv*axis;
                    double k=dot(axis,ia+ib);
                    double torque=std::min(impulse*lever,length(roll)/k);
                    a.speed.w+=ia*torque;
                    b.speed.w-=ib*torque;
                }
                double spin=dot(b.speed.w-a.speed.w,n);
                if(std::abs(spin)>1.e-9) {
                    Vec3 ia=a.inv*n,ib=b.inv*n;
                    double torque=std::clamp(spin/dot(ia+ib,n),-twist*impulse,twist*impulse);
                    a.speed.w+=ia*torque;
                    b.speed.w-=ib*torque;
                }
            }
        }
    }

    void velocity() {
        for(auto block:blocks) {
            auto& a=state[block.pair.a];
            auto& b=state[block.pair.b];
            for(int k=block.start;k<block.start+block.count;++k) {
                auto& r=rows[k];
                if(!r.lambda) continue;
                Vec3 p=r.normal*r.lambda+r.lateral;
                a.push(a.speed,r.ra,-p);
                b.push(b.speed,r.rb,p);
            }
        }
        for(int iter=0;iter<iterations;++iter) {
            // A final unopposed torque can drive a corner straight through
            // the floor. Resolve contact again on the SAME witnesses.
            if(iter==iterations-2) rolling();
            for(auto block:blocks) {
                auto& a=state[block.pair.a];
                auto& b=state[block.pair.b];
                for(int k=block.start;k<block.start+block.count;++k) rows[k].solve(a,b);
            }
        }
    }

    std::vector<unsigned char> focus;
    std::vector<Block> local;
    void refine() {
        // An impact can trap a light piece between two massive slabs.
        // Flag a projected residual over 20 mm that is still growing.
        // Keep the original witnesses and friction impulses. This extra
        // nonnegative normal impulse can only enlarge the friction disk.
        focus.assign(count,0);
        bool needed=false;
        for(auto [pair,begin,n]:blocks) {
            auto& a=state[pair.a];
            auto& b=state[pair.b];
            for(int k=begin;k<begin+n;++k) {
                const auto& r=rows[k];
                double approach=h*dot(r.normal,a.speed.at(r.ra)-b.speed.at(r.rb));
                if(approach-r.gap>.020 && approach>.0005) {
                    needed=true;
                    if(a.im) focus[pair.a]=1;
                    if(b.im) focus[pair.b]=1;
                    break;
                }
            }
        }
        if(!needed) return;
        // Include one ring of dynamic neighbours. The ground must not
        // link unrelated parts. No second collision search or time lost.
        for(auto block:blocks) {
            auto [a,b]=block.pair;
            if(focus[a]==1 && !focus[b] && state[b].im) focus[b]=2;
            if(focus[b]==1 && !focus[a] && state[a].im) focus[a]=2;
        }
        local.clear();
        for(auto block:blocks)
            if(focus[block.pair.a] || focus[block.pair.b]) local.push_back(block);
        ++sim.stats_.refinements;
        for(int iter=0;iter<32;++iter) for(auto [pair,begin,n]:local) {
            auto& a=state[pair.a];
            auto& b=state[pair.b];
            for(int k=begin;k<begin+n;++k) rows[k].normalSolve(a,b,1.35);
        }
    }

    void report() {
        for(const auto& prev:cache) index[count*prev.pair.a+prev.pair.b]=-1;
        cache.resize(blocks.size());
        int cursor=0;
        auto& stats=sim.stats_;
        for(auto [pair,start,size]:blocks) {
            auto [i,j]=pair;
            index[count*i+j]=cursor;
            auto& patch=cache[cursor++];
            patch.pair=pair;
            patch.count=size;
            double impulse=0,closing=0;
            Vec3 center{};
            for(int t=0;t<size;++t) {
                auto& r=rows[start+t];
                auto point=body(j).position+r.rb;
                patch.contacts[t]={point,r.normal,r.lateral,r.lambda};
                impulse+=r.lambda;
                if(r.lambda>0) closing=std::max(closing,r.closing);
                center+=point*r.lambda;
            }
            if(impulse>0) {
                center/=impulse;
                stats.peak_impulse=std::max(stats.peak_impulse,impulse);
                if(i==0) body(j).touched_ground=true;
                if(loose(i)&&loose(j)) {
                    ++stats.impulses;
                    if(levelOf(part(i).node)!=levelOf(part(j).node)) {
                        ++stats.cross_level_impulses;
                        // Separate load-bearing rows from a new, energetic
                        // strike on debris that already touched the ground.
                        if(body(i).touched_ground!=body(j).touched_ground && closing>1.25 &&
                           impulse>0.25*std::min(part(i).mass.mass,part(j).mass.mass))
                            ++stats.rubble_impacts;
                    }
                }
                sim.impact(i-1,center,impulse,closing);
                sim.impact(j-1,center,impulse,closing);
            }
        }
    }

    void correct() {
        // Split correction never changes physical velocities. Use the same
        // frozen local witnesses after the velocity solve, not a second pass
        // through the geometry. Bound the per-substep surface displacement.
        for(auto [pair,start,size]:blocks) {
            State& a=state[pair.a];
            State& b=state[pair.b];
            for(int k=start;k<start+size;++k) {
                auto& r=rows[k];
                r.gap+=h*dot(r.normal,b.speed.at(r.rb)-a.speed.at(r.ra));
                r.target=std::min(.005,-r.gap-slop);
                if(r.target>0) r.target*=.65;
                r.split=0;
            }
        }
        for(int iteration=0;iteration<6;++iteration) for(auto [pair,start,size]:blocks) {
            State& a=state[pair.a];
            State& b=state[pair.b];
            for(int k=start;k<start+size;++k) {
                auto& r=rows[k];
                double error=r.target-dot(r.normal,b.correction.at(r.rb)-a.correction.at(r.ra));
                if(error<=0 && !r.split) continue;
                double next=std::max(0.,r.split+error*r.mass);
                Vec3 p=r.normal*(next-r.split);
                r.split=next;
                a.push(a.correction,r.ra,-p);
                b.push(b.correction,r.rb,p);
            }
        }
    }

    void integrate() {
        for(int i:order) if(moving(i)) {
            auto& b=body(i);
            const auto& p=part(i);
            auto& x=state[i];
            double surface=length(x.correction.v)+length(x.correction.w)*p.radius;
            if(surface>.005) {
                x.correction.v*=.005/surface;
                x.correction.w*=.005/surface;
            }
            rest[i].shift+=length(x.correction.v);
            rest[i].turn+=length(x.correction.w);
            Vec3 shift=x.speed.v*h+x.correction.v;
            auto r=rotationMatrix(b.rotation);
            Vec3 angular_momentum=(r*p.mass.inertia*transpose(r))*x.speed.w;
            Mat3 mid=rotationMatrix(detail::rotateStep(b.rotation,x.speed.w*(h*.5)));
            Vec3 turn=(mid*p.mass.inverse_inertia*transpose(mid)*angular_momentum)*h+x.correction.w;
            double travel=length(shift)+length(turn)*p.radius;
            sim.stats_.peak_motion=std::max(sim.stats_.peak_motion,travel);
            if(!std::isfinite(travel) || travel>max_travel)
                throw std::runtime_error("actual motion exceeds two cells, part "+std::to_string(i-1));
            b.position+=shift;
            b.velocity=x.speed.v;
            b.rotation=detail::rotateStep(b.rotation,turn);
            r=rotationMatrix(b.rotation);
            b.omega=(r*p.mass.inverse_inertia*transpose(r))*angular_momentum;
            if(!finite(b.position) || !finite(b.rotation) || !finite(b.velocity) || !finite(b.omega))
                throw std::runtime_error("nonfinite rigid state");
        }
    }

    void sleep() {
        if(!sim.config_.sleep) return;
        for(int i:order) if(moving(i)) {
            auto& b=body(i);
            auto& group=rest[islands.root(i)];
            const auto& r=rest[i];
            bool quiet=group.supported && lengthSquared(b.velocity)<.05*.05 && lengthSquared(b.omega)<.05*.05
                && r.shift<dt*.05 && r.turn<dt*.05 && r.overlap<=2*slop;
            b.quiet=quiet?b.quiet+1:0;
            group.quiet=std::min(group.quiet,b.quiet);
        }
        for(int i:order) if(moving(i) && rest[islands.root(i)].quiet>=quiet_ticks) {
            auto& b=body(i);
            b.sleeping=true;
            b.velocity={};
            b.omega={};
        }
    }

    void run() {
        // Fixed 60 Hz boundaries. Spend finer substeps on fast angular
        // sweeps and rescale persistent support impulses by the step ratio.
        double speed=-1;
        for(int i=1;i<count;++i) if(moving(i)) {
            auto& b=body(i);
            speed=std::max(speed,length(b.velocity)+part(i).radius*length(b.omega));
        }
        if(speed<0) return;
        substeps=speed<8?4:speed<20?6:speed<36?8:10;
        warm_scale=(dt/substeps)/h;
        h=dt/substeps;
        std::fill(rest.begin(),rest.end(),Rest{});
        for(int step=0;step<substeps;++step) {
            const auto begin=Clock::now();
            geometry();
            const auto solve_start=Clock::now();
            connect();
            prepare();
            warm_scale=1;
            velocity();
            refine();
            report();
            correct();
            integrate();
            if(step==substeps-1) sleep();
            sim.stats_.collision_ms+=std::chrono::duration<double,std::milli>(solve_start-begin).count();
            sim.stats_.solver_ms+=std::chrono::duration<double,std::milli>(Clock::now()-solve_start).count();
        }
    }
};

Dynamics::Dynamics(Simulation& sim):solver_(std::make_unique<Solver>(sim)) {}
Dynamics::~Dynamics()=default;
void Dynamics::reset() { solver_->reset(); }
void Dynamics::solve() { solver_->run(); }
void Dynamics::wake(int id) { solver_->wake(id); }
std::uint64_t Dynamics::hash(std::uint64_t seed) const {
    auto add=[&](std::uint64_t v){seed=(seed^v)*1099511628211ULL;};
    auto real=[&](double v){add(std::bit_cast<std::uint64_t>(v));};
    auto vec=[&](Vec3 v){real(v.x);real(v.y);real(v.z);};
    add(solver_->substeps);
    for(int p:solver_->islands.p) add(p);
    for(auto [i,j]:solver_->touching) {add(i);add(j);}
    for(const auto& entry:solver_->cache) {
        add(entry.pair.a);add(entry.pair.b);add(entry.count);
        for(int k=0;k<entry.count;++k) {
            const auto& c=entry.contacts[k];
            vec(c.point);vec(c.normal);vec(c.friction_impulse);real(c.impulse);
        }
    }
    return seed;
}
} // namespace voxics::lab::collapse
