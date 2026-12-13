#include "state.hpp"
#include "features.hpp"
#include "../collapse/contact.hpp"
#include "../collapse/constraints.hpp"
#include "../collapse/dynamics.hpp"
#ifndef __EMSCRIPTEN__
#include "voxics/narrowphase_executor.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <numeric>

namespace voxics::lab::mill {
namespace {
namespace sat=collapse::collision;
using namespace collapse::impulse;
using collapse::detail::rotateStep;
constexpr double border=.002,slop=.0015;
constexpr int quietTicks=24;

struct Branch {
    Aabb bounds;
    int leaf=-1,left{},right{},size{};
};

// A balanced BVH on occupied runs, with a deterministic tie-breaker
// independent of nth_element implementation. Only bounds move each step.
struct Tree {
    std::vector<Box> local;
    std::vector<sat::Shape> boxes;
    std::vector<Branch> nodes;
    std::vector<int> order;
    double reach{};
    Aabb bounds{};

    int build(int first,int end) {
        int ix=int(nodes.size());
        auto& n=nodes.emplace_back();
        n.size=end-first;
        if(n.size==1) {n.leaf=order[first];return ix;}
        Aabb b;
        for(int i=first;i<end;++i) b.include(local[order[i]].center);
        Vec3 d=b.max-b.min;
        int k=d.x>=d.y?0:1;
        if(d.z>d[k]) k=2;
        int mid=first+(end-first)/2;
        std::nth_element(order.begin()+first,order.begin()+mid,order.begin()+end,[&](int a,int b) {
            double x=local[a].center[k],y=local[b].center[k];
            return x==y?a<b:x<y;
        });
        int l=build(first,mid),r=build(mid,end);
        nodes[ix].left=l;
        nodes[ix].right=r;
        return ix;
    }
    void seal() {
        int count=int(local.size());
        nodes.clear();
        nodes.reserve(2*count);
        boxes.resize(count);
        order.resize(count);
        std::iota(order.begin(),order.end(),0);
        if(count) build(0,count);
    }
    void transform(const Transform& t) {
        std::array<Vec3,3> axis={rotate(t.rotation,axes[0]),rotate(t.rotation,axes[1]),rotate(t.rotation,axes[2])};
        Vec3 x=abs(axis[0]),y=abs(axis[1]),z=abs(axis[2]);
        for(size_t i=0;i<boxes.size();++i) {
            auto [p,h]=local[i];
            Vec3 c=t.apply(p),r=x*h.x+y*h.y+z*h.z;
            boxes[i]={axis,c,h,{c-r,c+r}};
        }
        for(int i=int(nodes.size())-1;i>=0;--i) {
            auto& n=nodes[i];
            if(n.leaf>=0) n.bounds=boxes[n.leaf].bounds;
            else {
                n.bounds=nodes[n.left].bounds;
                n.bounds.include(nodes[n.right].bounds.min);
                n.bounds.include(nodes[n.right].bounds.max);
            }
        }
        bounds=nodes.empty()?Aabb{}:nodes.front().bounds;
    }
};

struct Pair {
    int a,b;
    bool floor;
    std::uint64_t key() const {return (std::uint64_t(a)<<32)+2ull*b+floor;}
};
struct Witness {
    Vec3 point,normal;
    double impulse{};
    Vec3 lateral;
};
struct Warm {
    std::uint64_t key;
    std::array<Witness,8> hits;
    int count;
};
struct Block {
    Pair pair;
    int first,count;
};
struct Progress {
    bool supported{},awake{};
    int quiet=quietTicks;
    double shift{},turn{},overlap{};
};

struct Candidate {
    sat::Hit h;
    double distance=1.e20;
    bool covered=false;
};

// A frozen separating feature for each near run pair, including
// transitions where face clipping has produced no active solver row.
struct Limit {
    Vec3 normal;
    double gap;
    int i,j;
};
struct Drift {
    Vec3 dx,turn,momentum;
    double travel{},remainder{};
};
struct Search {
    detail::Features features;
    std::vector<Limit>* limits{};
    std::vector<Candidate> pool;
    sat::Patch patch{};
    int queries{};

    void test(const Tree& a,const Tree& b,int i,int j,double margin) {
        auto& y=b.boxes[j];
        if(i>=0) {
            auto& x=a.boxes[i];
            sat::Feature best;
            if(!features.closest(x,y,margin,best)) return;
            limits->push_back({best.normal,best.gap,i,j});
            sat::clipFeature(patch,x,y,margin,best);
        } else {
            limits->push_back({axes[1],y.bounds.min.y,i,j});
            sat::Hints hint{};
            sat::discover(patch,{},{&y,1},margin,hint);
        }
        ++queries;
        for(int k=0;k<patch.count;++k) pool.push_back({patch.hits[k]});
    }
    void visit(const Tree& a,const Tree& b,int i,int j,double margin) {
        const auto& x=a.nodes[i];
        const auto& y=b.nodes[j];
        if(!x.bounds.expanded(margin).overlaps(y.bounds)) return;
        if(x.leaf>=0 && y.leaf>=0) test(a,b,x.leaf,y.leaf,margin);
        else if(x.size>=y.size) {
            visit(a,b,x.left,j,margin);
            visit(a,b,x.right,j,margin);
        } else {
            visit(a,b,i,y.left,margin);
            visit(a,b,i,y.right,margin);
        }
    }

    // Deepest first, then unrepresented penetrating normals, then span
    // the footprint. Reduce the union, not just the first run in a tree.
    void reduce(sat::Patch& p) {
        p.count=0;
        if(pool.empty()) return;
        int best=0;
        for(int i=1;i<int(pool.size());++i)
            if(pool[i].h.gap<pool[best].h.gap) best=i;
        while(best>=0 && p.count<8) {
            sat::Hit h=p.hits[p.count++]=pool[best].h;
            pool[best].distance=-1;
            double score=0;
            best=-1;
            for(int i=0;i<int(pool.size());++i) {
                auto& x=pool[i];
                if(x.distance<0) continue;
                x.covered=x.covered || dot(x.h.normal,h.normal)>.94;
                x.distance=std::min(x.distance,lengthSquared(x.h.point-h.point));
                if(x.covered && x.distance<1.e-10) continue;
                double s=x.h.gap<0 && !x.covered?1.e6-x.h.gap:
                         x.distance*(x.h.gap>border?.14:1.);
                if(s>score) {score=s;best=i;}
            }
        }
    }
    int query(sat::Patch& p,const Tree& a,const Tree& b,bool floor,
              std::vector<Limit>& out) {
        pool.clear();
        out.clear();
        limits=&out;
        features.reset();
        queries=0;
        double margin=border+a.reach+b.reach;
        if(floor) {
            for(int i=0;i<int(b.boxes.size());++i)
                if(b.boxes[i].bounds.min.y<margin) test(a,b,-1,i,margin);
        } else visit(a,b,0,0,margin);
        reduce(p);
        return queries;
    }
};
} // namespace


struct Rigid::Impl {
    Engine& w;
    std::vector<State> states;
    std::vector<Tree> trees;
    std::vector<Progress> progress;
    std::vector<Drift> drifts;
    std::vector<std::vector<Limit>> limits;
    std::vector<int> sorted,counts;
    std::vector<Pair> pairs;
    std::vector<sat::Patch> hits;
    std::vector<Warm> previous,next;
    std::vector<Row> rows;
    std::vector<Block> blocks;
    Islands islands;
    double h=tickTime/4,ratio=1;
#ifndef __EMSCRIPTEN__
    std::unique_ptr<DeterministicPairExecutor> workers;
#endif
    explicit Impl(Engine& world):w(world) {
#ifndef __EMSCRIPTEN__
        if(w.cfg.workers>1) workers=std::make_unique<DeterministicPairExecutor>(w.cfg.workers);
#else
        if(w.cfg.workers!=1) throw std::invalid_argument("one mill physics worker in wasm");
#endif
    }

    void build() {
        auto n=w.bodies.size();
        states.resize(n);
        drifts.resize(n);
        trees.resize(n);
        for(size_t i=1;i<n;++i)
            if(!w.bodies[i].skin && !trees[i].local.empty()) trees[i]={};
        if(w.remesh) {
        auto& fixed=trees[0];
        fixed.local.clear();
        for(auto& t:w.tiles) if(t.skin) {
            auto& boxes=t.skin->solids;
            fixed.local.insert(fixed.local.end(),boxes.begin(),boxes.end());
        }
        fixed.seal();
        fixed.transform({});
        w.remesh=false;
        }
        for(int i:w.live) if(trees[i].local.empty()) {
            auto& tree=trees[i];
            tree.local=w.bodies[i].skin->solids;
            tree.seal();
        }
    }

    void geometry() {
        pairs.clear();
        sorted=w.live;
        for(int i:sorted) {
            const auto& b=w.bodies[i];
            auto& tree=trees[i];
            if(!b.sleeping) tree.transform(b.pose());
            auto& x=states[i];
            x.im=1/b.skin->mass;
            auto r=rotationMatrix(b.rotation);
            x.inv=r*b.skin->inverse*transpose(r);
            double speed=length(b.velocity)+b.skin->radius*length(b.omega);
            tree.reach=h*(speed+h*length(w.cfg.gravity));
            if(!(tree.reach<=2*pitch)) throw std::runtime_error("mill prediction exceeds two cells");
            w.stats.max_speed=std::max(w.stats.max_speed,speed);
            auto box=tree.bounds.expanded(tree.reach+border);
            if(box.min.y<=0) pairs.push_back({0,i,true});
            if(!trees[0].nodes.empty() && box.overlaps(trees[0].bounds))
                pairs.push_back({0,i,false});
        }
        auto lo=[&](int i){return trees[i].bounds.min.x-trees[i].reach;};
        std::sort(sorted.begin(),sorted.end(),[&](int i,int j) {
            return lo(i)==lo(j)?i<j:lo(i)<lo(j);
        });
        for(size_t m=0;m<sorted.size();++m) {
            int i=sorted[m];
            auto box=trees[i].bounds.expanded(trees[i].reach+border);
            for(size_t n=m+1;n<sorted.size();++n) {
                int j=sorted[n];
                if(lo(j)>box.max.x) break;
                if(box.expanded(trees[j].reach).overlaps(trees[j].bounds))
                    pairs.push_back({std::min(i,j),std::max(i,j),false});
            }
        }
        std::sort(pairs.begin(),pairs.end(),[](auto a,auto b){return a.key()<b.key();});
        counts.resize(pairs.size());
        if(hits.size()<pairs.size()) {
            hits.resize(pairs.size());
            limits.resize(pairs.size());
        }
        auto dispatch=[&](size_t k) {
            thread_local Search query;
            auto [a,b,floor]=pairs[k];
            counts[k]=query.query(hits[k],trees[a],trees[b],floor,limits[k]);
        };
#ifndef __EMSCRIPTEN__
        if(workers && pairs.size()>1) workers->parallelFor(pairs.size(),dispatch);
        else
#endif
            for(size_t i=0;i<pairs.size();++i) dispatch(i);
        w.stats.pairs+=std::accumulate(counts.begin(),counts.end(),0);
    }

    void prepare() {
        islands.reset(int(states.size()));
        for(int id:w.live) {
            progress[id].awake=false;
            progress[id].supported=false;
            progress[id].quiet=quietTicks;
        }
        for(size_t k=0;k<pairs.size();++k) if(hits[k].count && pairs[k].a)
            islands.join(pairs[k].a,pairs[k].b);
        for(int id:w.live) if(!w.bodies[id].sleeping) progress[islands.root(id)].awake=true;
        for(int id:w.live) {
            auto& b=w.bodies[id];
            if(b.sleeping && progress[islands.root(id)].awake) {b.sleeping=false;b.quiet=0;}
            auto& x=states[id];
            x.speed={b.velocity,b.omega};
            x.correction={};
            if(!b.sleeping) x.speed.v+=w.cfg.gravity*h;
        }
        int cursor=0;
        size_t old=0;
        blocks.clear();
        for(size_t k=0;k<pairs.size();++k) if(hits[k].count) {
            auto pair=pairs[k];
            auto [a,b,floor]=pair;
            auto& body=w.bodies[b];
            if(body.sleeping) continue;
            while(old<previous.size() && previous[old].key<pair.key()) ++old;
            bool warm=old<previous.size() && previous[old].key==pair.key();
            unsigned used=0;
            int n=hits[k].count;
            blocks.push_back({pair,cursor,n});
            if(cursor+n>int(rows.size())) rows.resize(cursor+n);
            auto& x=states[a];auto& y=states[b];
            for(int j=0;j<n;++j) {
                auto hit=hits[k].hits[j];
                auto& row=rows[cursor++];
                row.ra=a?hit.point-w.bodies[a].position:Vec3{};
                row.rb=hit.point-body.position;
                row.normal=hit.normal;
                row.init(x,y);
                row.gap=hit.gap;
                row.closing=dot(hit.normal,x.speed.at(row.ra)-y.speed.at(row.rb));
                row.target=-std::max(0.,row.gap)/h;
                row.split=0;row.lambda=0;row.lateral={};
                w.stats.overlap=std::max(w.stats.overlap,-row.gap);
                progress[a].overlap=std::max(progress[a].overlap,-row.gap);
                progress[b].overlap=std::max(progress[b].overlap,-row.gap);
                if(warm && row.gap<border) {
                    auto& cache=previous[old];
                    double best=.06*.06;
                    int pick=-1;
                    for(int t=0;t<cache.count;++t) {
                        auto c=cache.hits[t];
                        if((used&(1u<<t)) || dot(c.normal,hit.normal)<.95) continue;
                        double d=lengthSquared(c.point-hit.point);
                        if(d<best) {best=d;pick=t;}
                    }
                    if(pick>=0) {
                        used|=1u<<pick;
                        auto c=cache.hits[pick];
                        row.lambda=c.impulse*ratio;
                        row.lateral=(c.lateral-row.normal*dot(row.normal,c.lateral))*ratio;
                    }
                }
            }
        }
        w.stats.witnesses+=cursor;
    }

    void roll(const Block& b) {
        double force=0;
        for(int j=b.first;j<b.first+b.count;++j) force+=rows[j].lambda;
        if(force<=0) return;
        auto& x=states[b.pair.a];
        auto& y=states[b.pair.b];
        Vec3 n=rows[b.first].normal;
        Vec3 w=y.speed.w-x.speed.w;
        Vec3 tangent=w-n*dot(n,w);
        auto oppose=[&](Vec3 axis,double cap) {
            Vec3 ia=x.inv*axis,ib=y.inv*axis;
            double want=dot(y.speed.w-x.speed.w,axis)/dot(axis,ia+ib);
            double m=std::clamp(want,-cap,cap);
            x.speed.w+=ia*m;
            y.speed.w-=ib*m;
        };
        if(lengthSquared(tangent)>1.e-20) oppose(normalized(tangent),.04*force);
        oppose(n,.02*force);
    }

    void impulses() {
        for(auto [pair,begin,n]:blocks) for(int j=begin;j<begin+n;++j) {
            auto& a=states[pair.a];auto& b=states[pair.b];
            auto& r=rows[j];
            if(r.lambda) {
                Vec3 p=r.normal*r.lambda+r.lateral;
                a.push(a.speed,r.ra,-p);b.push(b.speed,r.rb,p);
            }
        }
        constexpr int iterations=12;
        for(int i=0;i<iterations;++i) {
            if(i==iterations-2) for(auto& b:blocks) roll(b);
            for(auto [pair,begin,n]:blocks) for(int j=begin;j<begin+n;++j)
                rows[j].solve(states[pair.a],states[pair.b]);
        }
    }

    void report() {
        next.resize(blocks.size());
        int cursor=0;
        for(auto [pair,begin,n]:blocks) {
            auto [a,b,floor]=pair;
            auto& cache=next[cursor++];
            cache.key=pair.key();cache.count=n;
            double impulse=0,closing=0,work=0;
            Vec3 point{};
            for(int k=0;k<n;++k) {
                auto& r=rows[begin+k];
                Vec3 p=w.bodies[b].position+r.rb;
                cache.hits[k]={p,r.normal,r.lambda,r.lateral};
                if(r.lambda<=0) continue;
                if(!a && r.normal.y>.1) progress[islands.root(b)].supported=true;
                auto load=[&](Body& z,Vec3 arm) {
                    double moment=length(cross(arm,r.normal))*r.lambda;
                    z.load+=moment;
                    if(moment>z.peakLoad) {z.peakLoad=moment;z.fulcrum=p;}
                };
                if(a) load(w.bodies[a],r.ra);
                load(w.bodies[b],r.rb);
                impulse+=r.lambda;
                point+=p*r.lambda;
                closing=std::max(closing,r.closing);
                work+=.5*r.lambda*std::max(0.,r.closing);
            }
            if(impulse<=0) continue;
            point/=impulse;
            auto& x=w.bodies[a];auto& y=w.bodies[b];
            if(floor) y.grounded=true;
            if(closing<1.25) continue;
            if(a && x.grounded!=y.grounded && impulse>.25*std::min(x.skin->mass,y.skin->mass))
                ++w.stats.rubble_hits;
            if(impulse>125) {
                ++w.stats.impacts;
                if(!a && !floor) w.graph->stress(point,impulse,closing);
                if(work>1500) w.puff(point,{},std::min(3.,work*.0001),scatter(a+113u*b+unsigned(w.tick)));
            }
            auto stress=[&](Body& p) {
                if(work>p.shock) {p.shock=work;p.stressPoint=point;}
            };
            if(a) stress(x);
            stress(y);
        }
        next.swap(previous);
    }


    void correct() {
        for(auto [pair,begin,n]:blocks) for(int j=begin;j<begin+n;++j) {
            auto& r=rows[j];
            auto& a=states[pair.a];auto& b=states[pair.b];
            double gap=r.gap+h*dot(r.normal,b.speed.at(r.rb)-a.speed.at(r.ra));
            r.target=std::min(.005,-gap-slop);
            if(r.target>0) r.target*=.65;
            r.split=0;
        }
        for(int i=0;i<6;++i) for(auto [pair,begin,n]:blocks) for(int j=begin;j<begin+n;++j) {
            auto& a=states[pair.a];auto& b=states[pair.b];
            auto& r=rows[j];
            double error=r.target-dot(r.normal,b.correction.at(r.rb)-a.correction.at(r.ra));
            if(error<=0 && !r.split) continue;
            double next=std::max(0.,r.split+error*r.mass);
            Vec3 p=r.normal*(next-r.split);
            r.split=next;
            a.push(a.correction,r.ra,-p);
            b.push(b.correction,r.rb,p);
        }
    }

    // Bound the support of a run along the saved axis after a proposed
    // velocity update. The linear term maximizes over all eight corners.
    // The angular remainder follows from |d²(Rp)/dt²| <= |turn|² radius.
    // No new feature or contact is selected here.
    double advanceAlong(int id,int run,Vec3 n) const {
        if(!id) return 0;
        const auto& d=drifts[id];
        const auto& box=trees[id].boxes[run];
        Vec3 change=cross(n,d.turn);
        double u=dot(n,d.dx)+dot(change,box.center-w.bodies[id].position);
        for(int k=0;k<3;++k) {
            double a=dot(n,box.axis[k]);
            double b=dot(change,box.axis[k]);
            u+=box.half[k]*(std::abs(a+b)-std::abs(a));
        }
        return u+d.remainder;
    }

    bool admissible() {
        // A missed broadphase pair had a gap greater than the sum of
        // the two predicted reaches plus border. Bound any extra travel
        // following an impact, including the positional correction.
        constexpr double depth=.017;
        for(int i:w.live) {
            auto& b=w.bodies[i];
            auto& d=drifts[i];
            if(b.sleeping) {d={};continue;}
            auto& x=states[i];
            const auto& s=*b.skin;
            double ds=length(x.correction.v)+length(x.correction.w)*s.radius;
            if(ds>.005) {x.correction.v*=.005/ds;x.correction.w*=.005/ds;}
            auto r=rotationMatrix(b.rotation);
            d.momentum=(r*s.inertia*transpose(r))*x.speed.w;
            if(lengthSquared(x.speed.w)*h*h>1.) return false;
            Mat3 mid=rotationMatrix(rotateStep(b.rotation,x.speed.w*(h*.5)));
            d.turn=(mid*s.inverse*transpose(mid)*d.momentum)*h+x.correction.w;
            d.dx=x.speed.v*h+x.correction.v;
            d.remainder=.5*lengthSquared(d.turn)*s.radius;
            d.travel=length(d.dx)+length(d.turn)*s.radius;
            if(!std::isfinite(d.travel)) throw std::runtime_error("invalid proposed motion");
            if(d.travel>trees[i].reach+depth*.5 || d.travel>2*pitch || lengthSquared(d.turn)>1.)
                return false;
        }
        for(size_t k=0;k<pairs.size();++k) {
            auto [a,b,floor]=pairs[k];
            double combined=drifts[a].travel+drifts[b].travel;
            for(const auto& test:limits[k]) {
                if(combined<=test.gap+depth) continue;
                if(advanceAlong(a,test.i,test.normal)+advanceAlong(b,test.j,-test.normal)>
                   test.gap+depth) return false;
            }
        }
        return true;
    }

    void integrate() {
        for(int i:w.live) {
            auto& b=w.bodies[i];
            if(b.sleeping) continue;
            auto& x=states[i];
            auto& s=*b.skin;
            const auto& d=drifts[i];
            auto& p=progress[i];
            p.shift+=length(x.correction.v);
            p.turn+=length(x.correction.w);
            w.stats.travel=std::max(w.stats.travel,d.travel);
            if(!(d.travel<=2*pitch)) throw std::runtime_error("mill integration exceeds two cells");
            b.position+=d.dx;
            b.velocity=x.speed.v;
            b.rotation=rotateStep(b.rotation,d.turn);
            auto r=rotationMatrix(b.rotation);
            b.omega=(r*s.inverse*transpose(r))*d.momentum;
            if(!finite(b.position)||!finite(b.rotation)||!finite(b.velocity)||!finite(b.omega))
                throw std::runtime_error("nonfinite mill state");
        }
    }

    void sleep() {
        if(!w.cfg.sleep) return;
        for(int i:w.live) {
            auto& b=w.bodies[i];
            if(b.sleeping) continue;
            auto& island=progress[islands.root(i)];
            auto& p=progress[i];
            bool still=island.supported && lengthSquared(b.velocity)<.05*.05 &&
                lengthSquared(b.omega)<.05*.05 && p.shift<tickTime*.05 &&
                p.turn<tickTime*.05 && p.overlap<=2*slop;
            b.quiet=still?b.quiet+1:0;
            island.quiet=std::min(island.quiet,b.quiet);
        }
        for(int i:w.live) if(progress[islands.root(i)].quiet>=quietTicks) {
            auto& b=w.bodies[i];
            if(b.sleeping) continue;
            b.velocity={};b.omega={};
            b.sleeping=true;
            trees[i].transform(b.pose());
        }
    }

    void advance() {
        if(w.live.empty()) {previous.clear();return;}
        bool any=false;
        for(int i:w.live) any|=!w.bodies[i].sleeping;
        if(!any) return;
        auto t=Clock::now();
        if(w.changed || trees.empty()) build();
        progress.assign(w.bodies.size(),{});
        double remaining=tickTime;
        while(remaining>1.e-12) {
            double speed=0;
            for(int id:w.live) {
                auto& b=w.bodies[id];
                speed=std::max(speed,length(b.velocity)+length(b.omega)*b.skin->radius);
            }
            int count=std::max(1,int(std::ceil(remaining*std::max(240.,speed/.095)-1.e-10)));
            double prior=h;
            h=remaining/count;
            geometry();
            w.stats.collision_ms+=ms(t);
            t=Clock::now();
            // Retry the time interval on exactly the same frozen candidates,
            // starting from the original velocities. Only accepted intervals
            // commit impulses, damage, warm starts and motion.
            int attempts=0;
            for(;;) {
                ratio=h/prior;
                prepare();
                impulses();
                correct();
                if(admissible()) break;
                if(++attempts>16) throw std::runtime_error("unresolved mill motion bound");
                h*=.5;
                ++w.stats.retries;
            }
            ++w.stats.substeps;
            report();
            integrate();
            remaining-=h;
            if(remaining<=1.e-12) sleep();
            w.stats.solve_ms+=ms(t);
            t=Clock::now();
        }
    }
};

Rigid::Rigid(Engine& e):impl(std::make_unique<Impl>(e)) {}
Rigid::~Rigid()=default;
void Rigid::advance() {impl->advance();}
void Rigid::wake() {
    for(int i:impl->w.live) {
        auto& b=impl->w.bodies[i];
        b.sleeping=false;
        b.quiet=0;
    }
}
std::uint64_t Rigid::hash(std::uint64_t h) const {
    hashReal(h,impl->h);
    for(auto& c:impl->previous) {
        mixHash(h,c.key);
        mixHash(h,c.count);
        for(int i=0;i<c.count;++i) {
            auto& x=c.hits[i];
            hashVec(h,x.point);
            hashVec(h,x.normal);
            hashReal(h,x.impulse);
            hashVec(h,x.lateral);
        }
    }
    return h;
}
} // namespace voxics::lab::mill
