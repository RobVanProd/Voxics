#include "state.hpp"
#include "neighborhood.hpp"
#include "features.hpp"
#include "../collapse/contact.hpp"
#include "../collapse/constraints.hpp"
#include "../collapse/dynamics.hpp"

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

using Tree=detail::RunTree<sat::Shape>;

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
            if(p.count==8) break;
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
              std::vector<Limit>& out,detail::Neighborhood& list,
              const detail::RunMotion& x,const detail::RunMotion& y) {
        pool.clear();
        out.clear();
        limits=&out;
        features.reset();
        queries=0;
        double margin=border+a.reach+b.reach;
        if(floor) {
            for(int i=0;i<int(b.boxes.size());++i)
                if(b.boxes[i].bounds.min.y<margin) test(a,b,-1,i,margin);
        } else list.query(a,b,x,y,margin,[&](int i,int j){test(a,b,i,j,margin);});
        reduce(p);
        return queries;
    }
};
} // namespace


struct Rigid::Impl {
    Engine& w;
    std::vector<State> states;
    std::vector<Tree> trees;
    std::vector<detail::RunMotion> motion;
    detail::Neighborhoods nearby;
    std::vector<Progress> progress;
    std::vector<Drift> drifts;
    std::vector<std::vector<Limit>> limits;
    std::vector<int> sorted,counts;
    std::vector<Pair> pairs;
    std::vector<sat::Patch> hits;
    std::vector<Warm> previous,next;
    struct Seed {double lambda{};Vec3 lateral;};
    std::vector<Seed> seeds;
    std::vector<Row> rows;
    std::vector<Block> blocks;
    Islands islands;
    double h=tickTime/4;
    bool prepared=false;
    explicit Impl(Engine& world):w(world) {}

    void build() {
        auto n=w.bodies.size();
        states.resize(n);
        motion.resize(n);
        drifts.resize(n);
        trees.resize(n);
        for(size_t i=1;i<n;++i)
            if(!w.bodies[i].skin && !trees[i].local.empty()) trees[i]={};
        // Retain exactly the old median splits and witness order. The fixed
        // tree can be sealed while a released member builds its own tree.
        bool fixedChanged=w.remesh;
        // Body IDs are append-only. Fracture retires the parent's ID
        // and each child has its own immutable local tree. Only ID zero
        // can replace geometry under a surviving pair key.
        if(fixedChanged) nearby.clear();
        w.run(w.live.size()+int(fixedChanged),[&](std::size_t slot) {
            if(fixedChanged && slot==0) {
                auto& fixed=trees[0];
                fixed.local.clear();
                for(auto& t:w.tiles) if(t.skin) {
                    auto& boxes=t.skin->solids;
                    fixed.local.insert(fixed.local.end(),boxes.begin(),boxes.end());
                }
                fixed.seal();
                fixed.transform({});
                return;
            }
            // Newborns occupy the end of live and have the most work.
            int i=w.live[w.live.size()-1-(slot-int(fixedChanged))];
            auto& tree=trees[i];
            if(tree.local.empty()) {
                tree.local=w.bodies[i].skin->solids;
                tree.seal();
            }
            tree.transform(w.bodies[i].pose());
        });
        w.remesh=false;
        prepared=true;
    }

    void geometry() {
        pairs.clear();
        sorted=w.live;
        // Refit all moving runs at the same frozen pose before finding
        // pairs. The publication step already did the first substep.
        if(!prepared) w.run(w.live.size(),[&](size_t k){
            int i=w.live[w.live.size()-1-k];
            const auto& b=w.bodies[i];
            if(!b.sleeping) trees[i].transform(b.pose());
        });
        for(int i:sorted) {
            const auto& b=w.bodies[i];
            motion[i]={b.position,b.rotation,b.skin->radius};
            auto& tree=trees[i];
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
        prepared=false;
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
        nearby.begin(pairs);
        auto dispatch=[&](size_t k) {
            thread_local Search query;
            // New fragments often overlap many neighbors. Start at
            // that end, retaining original slots and witness order.
            k=pairs.size()-1-k;
            auto [a,b,floor]=pairs[k];
            counts[k]=query.query(hits[k],trees[a],trees[b],floor,limits[k],
                                  nearby[k],motion[a],motion[b]);
        };
        w.run(pairs.size(),dispatch);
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
            if(cursor+n>int(rows.size())) {
                rows.resize(cursor+n);
                seeds.resize(cursor+n);
            }
            auto& x=states[a];auto& y=states[b];
            for(int j=0;j<n;++j) {
                auto hit=hits[k].hits[j];
                auto& seed=seeds[cursor];
                seed={};
                auto& row=rows[cursor++];
                row.ra=a?hit.point-w.bodies[a].position:Vec3{};
                row.rb=hit.point-body.position;
                row.normal=hit.normal;
                row.init(x,y);
                row.gap=hit.gap;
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
                        seed={c.impulse,c.lateral-row.normal*dot(row.normal,c.lateral)};
                    }
                }
            }
        }
    }

    // Frozen geometry, effective mass and the nearest warm witnesses
    // do not depend on the trial duration. Every retry starts with the
    // original velocities and unscaled impulses, never a rejected solve.
    void restart(double ratio) {
        for(int id:w.live) {
            auto& b=w.bodies[id];
            auto& x=states[id];
            x.speed={b.velocity,b.omega};
            x.correction={};
            if(!b.sleeping) x.speed.v+=w.cfg.gravity*h;
        }
        for(auto [pair,begin,n]:blocks) {
            auto& x=states[pair.a];auto& y=states[pair.b];
            for(int j=begin;j<begin+n;++j) {
                auto& row=rows[j];
                row.closing=dot(row.normal,x.speed.at(row.ra)-y.speed.at(row.rb));
                row.target=-std::max(0.,row.gap)/h;
                row.split=0;
                row.lambda=seeds[j].lambda*ratio;
                row.lateral=seeds[j].lateral*ratio;
            }
            w.stats.witnesses+=n;
        }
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
            prepare();
            for(;;) {
                restart(h/prior);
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
void Rigid::publish() {impl->build();}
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
