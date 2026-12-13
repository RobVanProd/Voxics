#include "state.hpp"
#include "release.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace voxics::lab::mill {
namespace {
// Keep a separate reduced elastic node for each face-connected portion
// of a piece of wall, deck or roof. The segmentation doesn't define cuts.
bool sameRegion(const Site& s,Cell a,Cell b) {
    Part t=s[a].part;
    if(t!=s[b].part) return false;
    auto p=index(a),q=index(b);
    switch(t) {
        case Part::Deck: case Part::Roof:
            return (p.x+94)/14==(q.x+94)/14 && (p.z+44)/13==(q.z+44)/13;
        case Part::Front: case Part::Back:
            return (p.x+88+(p.y/8%2)*6)/12==(q.x+88+(q.y/8%2)*6)/12 && p.y/8==q.y/8;
        case Part::East: case Part::West: case Part::Gable:
            return (p.z+44+(p.y/8%2)*6)/12==(q.z+44+(q.y/8%2)*6)/12 && p.y/8==q.y/8;
        case Part::Landing: return (p.y+3)/storey==(q.y+3)/storey;
        case Part::Stair: return (p.z+18)/6==(q.z+18)/6;
        default:
            return (p.x+88)/12==(q.x+88)/12 && (p.z+44)/12==(q.z+44)/12 && p.y/8==q.y/8;
    }
}
struct Arc { int other,joint; };
struct Patch {
    struct Cover {int tile,count;};
    std::vector<Cell> cells;
    std::vector<ReleasedPatches::Edge> boundary;
    std::vector<Cover> cover;
    std::vector<Arc> arcs;
    double mass{};
    Vec3 firstMoment{};
    bool ground{},changed{},held{};
    int source{};
};
struct FaceSet {
    int count{};
    double k{},up{},down{};
    Vec3 centroid{};
};
struct Joint {
    int a,b;
    FaceSet faces{};
    double tension{},damage{};
    bool broken{};
    bool joined() const {return !broken && faces.count!=0;}
};
struct Spring {
    int a,b;
    double k;
};
} // namespace

struct Support::Impl {
    Engine& w;
    // An individual cut clears a cell's label. A whole released patch
    // leaves immutable source labels behind, but permanently empties its
    // cell list. Patch IDs are never reassigned.
    std::vector<int> label=std::vector<int>(capacity);
    std::vector<Patch> nodes;
    std::vector<Joint> links;
    std::vector<int> dirty;
    std::vector<int> queue,group,active;
    std::vector<Spring> springs;
    std::vector<double> sag,r,z,p,ap,diag;
    bool rebalance=true;
    double peak{};

    explicit Impl(Engine& e):w(e) {
        nodes.reserve(4000);nodes.emplace_back();
        links.reserve(9000);
        for(Cell c:w.site.cells) if(!label[c]) {
            int id=int(nodes.size());
            auto& patch=nodes.emplace_back();
            label[c]=id;
            patch.cells.push_back(c);
            for(size_t n=0;n<patch.cells.size();++n) {
                auto v=patch.cells[n];
                for(int d:adj) if(!label[v+d] && w.owner[v+d]==0 && sameRegion(w.site,v,v+d)) {
                    label[v+d]=id;
                    patch.cells.push_back(v+d);
                }
            }
            touch(id);
        }
        rebuild(true);
    }

    void touch(int id) {
        if(!nodes[id].changed) {
            dirty.push_back(id);
            nodes[id].changed=true;
        }
    }

    int edge(int a,int b) const {
        for(auto t:nodes[a].arcs) if(t.other==b) return t.joint;
        return -1;
    }
    Joint& find(int a,int b) {
        int k=edge(a,b);
        if(k>=0) return links[k];
        int i=int(links.size());
        int u=nodes[a].source,v=nodes[b].source;
        int old=(u||v)?edge(u?u:a,v?v:b):-1;
        auto& l=links.emplace_back(Joint{a,b});
        if(old>=0) {
            l.broken=links[old].broken;
            l.damage=links[old].damage;
        }
        nodes[a].arcs.push_back({b,i});
        nodes[b].arcs.push_back({a,i});
        return l;
    }

    void split(int id) {
        auto& cells=nodes[id].cells;
        std::erase_if(cells,[&](Cell c){return label[c]!=id;});
        if(cells.empty()) return;
        queue.clear();
        label[cells[0]]=-id;
        queue.push_back(cells[0]);
        for(size_t t=0;t<queue.size();++t) for(int d:adj) {
            int c=queue[t]+d;
            if(label[c]==id) {label[c]=-id;queue.push_back(c);}
        }
        if(queue.size()!=cells.size()) {
            auto all=std::move(cells);
            cells=queue;
            for(Cell v:all) if(label[v]==id) {
                int j=int(nodes.size());
                auto& patch=nodes.emplace_back();
                patch.source=id;
                label[v]=j;
                patch.cells.push_back(v);
                for(size_t i=0;i<patch.cells.size();++i) for(int d:adj) {
                    Cell n=patch.cells[i]+d;
                    if(label[n]==id) {
                        label[n]=j;
                        patch.cells.push_back(n);
                    }
                }
                touch(j);
            }
        }
        for(Cell v:queue) label[v]=id;
    }

    // Used only outside split(), when all temporary flood labels are gone.
    int neighbor(Cell c,int self=0) const {
        int id=label[c];
        return id!=self && !nodes[id].cells.empty()?id:0;
    }

    void stitch(int a) {
        auto& node=nodes[a];
        node.mass=0;
        node.firstMoment={};
        node.boundary.clear();
        node.cover.clear();
        node.ground=false;
        for(Cell c:node.cells) {
            int t=tile(c);
            auto at=std::find_if(node.cover.begin(),node.cover.end(),[&](auto item){return item.tile==t;});
            if(at==node.cover.end()) node.cover.push_back({t,1});
            else ++at->count;
            auto here=w.site[c];
            node.mass+=properties(here.material).mass;
            node.firstMoment+=center(c)*properties(here.material).mass;
            node.ground=node.ground || c<2*plane;
            for(int i=0;i<6;++i) {
                Cell n=c+adj[i];
                int b=neighbor(n,a);
                if(!b) continue;
                node.boundary.push_back({c,n});
                if(nodes[b].changed && b<a) continue;
                auto& l=find(a,b);
                auto& f=l.faces;
                auto there=w.site[n];
                double bond=std::min(properties(here.material).cohesion,properties(there.material).cohesion);
                bool seam=here.part!=there.part;
                bool axial=i/2==1;
                double joint=seam?.28:1.;
                double bearing=bond*(seam?.82:1.)*1100.;
                double lateral=bond*joint*135.,hanging=bond*joint*70.;
                bool above=(i==2)==(l.a==a);
                f.up+=!axial?lateral:above?bearing:hanging;
                f.down+=!axial?lateral:above?hanging:bearing;
                f.k+=bond*(axial?(seam?2.4:4.):.52*joint);
                f.centroid+=(center(c)+center(n))*.5;
                ++f.count;
            }
        }
    }

    void rebuild(bool initial=false) {
        size_t n=dirty.size();
        if(!initial) for(size_t k=0;k<n;++k) split(dirty[k]);
        for(int id:dirty) for(auto a:nodes[id].arcs) links[a.joint].faces={};
        for(int id:dirty) stitch(id);
        for(int id:dirty) {
            nodes[id].changed=false;
            nodes[id].source=0;
        }
        dirty.clear();
        rebalance=true;
    }

    std::vector<Cell> seam(std::span<const int> patches,const ReleasedPatches& release) {
        auto& mask=w.baker.marks;
        std::vector<Cell> crushed;
        // The first failed interface can only meet another patch. A
        // neighboring patch can lose cells, never gain a new adjacency.
        // Preserve patch order, then cell order, for fragment creation.
        for(int n:patches) {
            const auto& edges=release.active()?release.boundary(n):nodes[n].boundary;
            for(auto [c,other]:edges) {
                // The whole group has already left the standing structure.
                // Consult the current label in case a neighbor split or left.
                if(!neighbor(other)) continue;
                w.tiles[tile(other)].dirty=true;
                if(mask[c]<2) {
                    mask[c]=2;
                    crushed.push_back(c);
                }
            }
        }
        return crushed;
    }
    void separate(std::vector<Cell> piece,std::vector<Cell> crushed,const Edit& e,
                  ReleasedPatches& release) {
        auto& mask=w.baker.marks;
        constexpr int span=2;
        auto unbroken=[&](Cell c) {
            return release.active()?(!mask[c] && release.contains(label[c])):mask[c]==1;
        };
        for(size_t j=0;j<crushed.size();++j) {
            Cell c=crushed[j];
            if(mask[c]>span) continue;
            for(int d:adj) if(unbroken(c+d)) {
                mask[c+d]=mask[c]+1;
                crushed.push_back(c+d);
            }
        }
        if(!release.active()) for(Cell c:crushed) mask[c]=0;
        if(!crushed.empty()) {
            w.stats.crushed+=int(crushed.size());
            w.disperse(crushed,nullptr,Origin::Seam);
        }
        auto parts=release.active()?release.islands(w.baker,label,crushed)
                                   :w.baker.islands(piece,e.radius>0);
        for(auto& cells:parts) {
            Vec3 impulse{},moment{};
            double mass=0;
            Vec3 com{};
            if(e.radius>0) for(Cell c:cells) {
                double m=properties(w.site[c].material).mass;
                mass+=m;
                auto p=center(c);
                com+=p*m;
                double d=length(p-e.point);
                if(d<e.radius+.65) {
                    Vec3 j=(p-e.point)/std::max(.12,d)*(m*2.8*(e.radius+.65-d));
                    impulse+=j;
                    moment+=cross(p,j);
                }
            }
            // Only the directly struck pieces kept flood order until
            // this point, for the unmodified impulse reduction above.
            if(e.radius>0 && int(cells.size())>=Baker::chipLimit) w.baker.canonicalize(cells);
            if(auto* b=w.release(std::move(cells)); b && mass>0) {
                b->velocity+=impulse/mass;
                b->angularImpulse=moment-cross(com/mass,impulse);
            }
        }
    }
    void connected(const Edit& e) {
        queue.clear();
        for(int i=1;i<int(nodes.size());++i) {
            auto& node=nodes[i];
            node.held=node.ground && !node.cells.empty();
            if(node.held) queue.push_back(i);
        }
        auto visit=[&] {
            for(size_t i=0;i<queue.size();++i) for(auto t:nodes[queue[i]].arcs) {
                if(nodes[t.other].held || !links[t.joint].joined()) continue;
                nodes[t.other].held=true;
                queue.push_back(t.other);
            }
        };
        visit();
        for(int i=1;i<int(nodes.size());++i) if(!nodes[i].held && !nodes[i].cells.empty()) {
            queue={i};
            nodes[i].held=true;
            visit();
            std::vector<Cell> piece;
            size_t count=0;
            for(int n:queue) count+=nodes[n].cells.size();
            // Direct impulses need the original per-cell discovery order.
            // Small pieces are cheaper to walk than to index as a graph.
            ReleasedPatches release;
            if(e.radius<=0 && count>=32768) release.reserve(nodes.size(),queue.size());
            else piece.reserve(count);
            // Every surviving cell of these patches leaves the structure,
            // including the chips at the failed interface. Retire each
            // patch once and debit its precomputed tile intersections.
            w.dirty=true;
            for(int n:queue) {
                auto& patch=nodes[n];
                for(auto [id,quantity]:patch.cover) {
                    w.tiles[id].count-=quantity;
                    w.tiles[id].dirty=true;
                }
                if(release.active()) {
                    auto& part=release.take(n,patch.cells,patch.boundary);
                    part.neighbors.reserve(patch.arcs.size());
                    // A failed joint still has touching cells. Save every
                    // physical adjacency before rebuild retires the links.
                    for(auto a:patch.arcs) if(links[a.joint].faces.count)
                        part.neighbors.push_back(a.other);
                } else {
                    for(Cell c:patch.cells) w.baker.marks[c]=1;
                    piece.insert(piece.end(),patch.cells.begin(),patch.cells.end());
                    patch.cells.clear();
                }
                touch(n);
            }
            auto crushed=seam(queue,release);
            if(count>=4096 && w.cfg.workers>1 &&
               std::none_of(nodes.begin()+i+1,nodes.end(),[](const Patch& p) {
                   return !p.held && !p.cells.empty();
               })) {
                // The remaining support graph is complete. Solve its
                // loads alongside the last large release. The seam and
                // all tile debits were captured before retiring the arcs.
                rebuild();
                w.run(2,[&](std::size_t job) {
                    if(job) balance();
                    else separate(std::move(piece),std::move(crushed),e,release);
                });
                return;
            }
            separate(std::move(piece),std::move(crushed),e,release);
        }
        if(!dirty.empty()) rebuild();
    }


    // Each positive reaction goes from greater to lesser sag. Accumulate
    // the horizontal first moment down that acyclic graph. A cantilever
    // transfers both its weight and the residual lever arm left after
    // accounting for the actual positions of the supporting faces.
    void bending() {
        transfer.assign(nodes.size(),{});
        queue=active;
        std::sort(queue.begin(),queue.end(),[&](int a,int b) {
            return sag[a]>sag[b] || (sag[a]==sag[b] && a<b);
        });
        for(int i:queue) {
            auto& node=nodes[i];
            Vec3 net=node.firstMoment*(-w.cfg.gravity.y/9.81)+transfer[i];
            double out=0;
            auto eachSupport=[&](auto visit) {
                for(auto [other,k]:node.arcs) if(sag[other]<sag[i] && links[k].joined()) {
                    auto& l=links[k];
                    visit(other,l,l.faces.k*(sag[i]-sag[other]));
                }
            };
            eachSupport([&](int,const Joint& l,double force) {
                net-=l.faces.centroid*(force/l.faces.count);
                out+=force;
            });
            if(!(out>0)) continue;
            net.y=0;
            Vec3 arm=net/out;
            // Inverse lever lengths of the fictional assemblies. Thin
            // roof runs carry less bending than a full masonry return.
            auto part=w.site[node.cells[0]].part;
            eachSupport([&](int other,Joint& l,double force) {
                transfer[other]+=(l.faces.centroid/l.faces.count+arm)*force;
                auto to=w.site[nodes[other].cells[0]].part;
                double scale=part==Part::Roof?1.38:part==Part::Deck?.40:.18;
                if(part==Part::Gable) scale=to==Part::Roof?.35:1.25;
                double b=length(arm)*scale;
                l.tension*=std::sqrt(1+b*b);
                peak=std::max(peak,l.tension);
            });
        }
    }
    std::vector<Vec3> transfer;

    // Quasi-static weight transfer. Solve the scalar elastic network only
    // when its topology changes. Ground nodes impose zero vertical motion.
    // Sag is an internal force coordinate and never animates the building.
    void balance() {
        size_t n=nodes.size();
        springs.clear();
        active.clear();
        sag.resize(n);
        r.assign(n,0);p.assign(n,0);diag.assign(n,0);
        ap.resize(n);z.resize(n);
        for(auto& l:links) if(l.joined()) {
            int a=l.a,b=l.b;
            double k=l.faces.k;
            if(nodes[a].ground) a=0;
            if(nodes[b].ground) b=0;
            if(a!=b) {
                springs.push_back({a,b,k});
                diag[a]+=k;
                diag[b]+=k;
            }
        }
        for(int i=1;i<int(n);++i) {
            if(nodes[i].ground || nodes[i].cells.empty()) {
                sag[i]=0;
                continue;
            }
            if(!(diag[i]>0)) throw std::logic_error("unconnected support patch");
            active.push_back(i);
            diag[i]=1/diag[i];
        }
        auto apply=[&](const std::vector<double>& x) {
            std::fill(ap.begin(),ap.end(),0);
            for(auto s:springs) {
                double f=(x[s.a]-x[s.b])*s.k;
                ap[s.a]+=f;
                ap[s.b]-=f;
            }
        };
        apply(sag);
        double rho=0,scale=0;
        for(int i:active) {
            double load=nodes[i].mass*(-w.cfg.gravity.y/9.81);
            r[i]=load-ap[i];
            p[i]=r[i]*diag[i];
            scale+=load*load*diag[i];
            rho+=r[i]*p[i];
        }
        double limit=1.e-12*std::max(1.,scale);
        for(size_t k=0;rho>limit && k<n+20;++k) {
            apply(p);
            double sum=0;
            for(int i:active) sum+=ap[i]*p[i];
            if(!(sum>0)) throw std::runtime_error("singular support response");
            double alpha=rho/sum,next=0;
            for(int i:active) {
                sag[i]+=p[i]*alpha;
                r[i]-=ap[i]*alpha;
                z[i]=diag[i]*r[i];
                next+=r[i]*z[i];
            }
            double beta=next/rho;
            for(int i:active) p[i]=z[i]+beta*p[i];
            rho=next;
        }
        if(!(rho<=limit)) throw std::runtime_error("support did not converge");
        peak=0;
        for(auto& l:links) if(l.joined()) {
            double force=l.faces.k*(sag[l.b]-sag[l.a]);
            double capacity=force>0?l.faces.up:l.faces.down;
            l.tension=std::abs(force)/(w.cfg.strength*capacity);
            peak=std::max(peak,l.tension);
        }
        bending();
        rebalance=false;
    }

    bool connect(const Edit& action) {
        if(!dirty.empty()) rebuild();
        if(rebalance) connected(action);
        return rebalance;
    }
    void advance() {
        w.stats.stress=peak;
        w.stats.patches=int(active.size());
        for(auto& l:links) if(l.joined()) {
            if(l.tension>1) l.damage+=tickTime*6*(l.tension-1);
            if(l.damage>=1) {
                l.broken=true;
                rebalance=true;
                ++w.stats.bonds_failed;
                Vec3 c=l.faces.centroid/l.faces.count;
                w.puff(c,{},.4,scatter(l.a*123u+l.b));
            }
        }
    }
};

Support::Support(Engine& w):impl(std::make_unique<Impl>(w)) {}
Support::~Support()=default;
void Support::detach(Cell c) {
    auto& s=*impl;
    s.touch(s.label[c]);
    s.label[c]=0;
}
bool Support::connect(const Edit& edit) {return impl->connect(edit);}
void Support::balance() {impl->balance();}
void Support::advance() {impl->advance();}
void Support::stress(Vec3 point,double impulse,double speed) {
    if(speed<1.2 || impulse<120) return;
    for(auto& l:impl->links) if(l.joined()) {
        double d=lengthSquared(l.faces.centroid/l.faces.count-point);
        if(d<1.44) l.damage+=impulse*speed*(1.44-d)/(impl->w.cfg.strength*320*l.faces.count);
    }
}
std::uint64_t Support::hash(std::uint64_t h) const {
    for(auto& l:impl->links) {
        mixHash(h,l.a);mixHash(h,l.b);
        hashReal(h,l.tension);hashReal(h,l.damage);mixHash(h,l.broken);
    }
    for(double x:impl->sag) hashReal(h,x);
    mixHash(h,impl->rebalance);
    return h;
}
} // namespace voxics::lab::mill
