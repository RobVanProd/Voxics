#include "voxics/lab/publish/capture.hpp"

#include <cmath>

namespace voxics::lab::publish {
namespace {
void check(bool ok,const char* why) {
    if(!ok) throw std::logic_error(why);
}
bool close(double a,double b) {
    return std::abs(a-b)<1.e-9*std::max(std::abs(a),std::abs(b)) || a==b;
}
void auditTree(const Hierarchy<>& tree) {
    auto size=tree.local.size();
    check(tree.boxes.size()==size && tree.nodes.size()==(size?size*2-1:0),"wrong tree size");
    if(!size) return;
    std::vector<bool> seen(size);
    auto visit=[&](auto&& self,int ix)->Aabb {
        const auto& n=tree.nodes.at(ix);
        Aabb bounds;
        if(n.leaf>=0) {
            const auto& src=tree.local.at(n.leaf);
            const auto& proxy=tree.boxes.at(n.leaf);
            check(!seen[n.leaf] && n.size==1,"duplicate collision leaf");
            seen[n.leaf]=true;
            bounds={src.center-src.half,src.center+src.half};
            check(src.center==proxy.center && src.half==proxy.half &&
                  proxy.bounds.min==bounds.min && proxy.bounds.max==bounds.max,
                  "stale proxy");
        } else {
            check(n.left>ix && n.right>ix && n.left!=n.right,"bad tree child");
            bounds=self(self,n.left);
            auto b=self(self,n.right);
            bounds.include(b.min);bounds.include(b.max);
            check(n.size==tree.nodes[n.left].size+tree.nodes[n.right].size,"wrong subtree volume");
        }
        check(n.bounds.min==bounds.min && n.bounds.max==bounds.max,"stale hierarchy");
        return bounds;
    };
    auto b=visit(visit,0);
    check(b.min==tree.bounds.min && b.max==tree.bounds.max && tree.nodes[0].size==int(size),
          "incomplete collision tree");
}
} // namespace

void audit(const Volume& v) {
    const auto& l=v.layout();
    auto s=l.extent;
    auto owner=v.owners();
    auto tags=v.materials();
    std::vector<unsigned char> mask(owner.size());
    int step[3]={1,s.x*s.z,s.x};
    auto key=[&](IVec3 p) {
        auto q=p-l.origin;
        for(int a=0;a<3;++a) check(q[a]>0 && q[a]<s[a]-1,"geometry outside volume");
        return q.x+q.y*step[1]+q.z*step[2];
    };
    auto grid=[&](Vec3 point) {
        IVec3 p;
        for(int i=0;i<3;++i) {
            double r=point[i]/l.pitch;
            check(std::abs(r-std::round(r))<1.e-6 && std::abs(r)<(1<<28),"box outside lattice");
            p[i]=int(std::round(r));
        }
        return p;
    };
    auto expand=[&](int id,const Skin<Tag>& g,const Hierarchy<>& tree,std::size_t& offset) {
        int count=0;
        double mass=0;
        for(auto b:g.solids) {
            const auto& proxy=tree.local.at(offset++);
            check(proxy.center==b.center && proxy.half==b.half,"tree and visible owner disagree");
            auto lo=grid(b.center-b.half),hi=grid(b.center+b.half);
            for(int a=0;a<3;++a) check(hi[a]>lo[a],"empty collision run");
            for(int y=lo.y;y<hi.y;++y) for(int z=lo.z;z<hi.z;++z) for(int x=lo.x;x<hi.x;++x) {
                int c=key({x,y,z});
                check(owner[c]==id && !mask[c],"overlap or wrong collision owner");
                mask[c]=64;
                ++count;
                mass+=l.mass[tags[c]];
            }
        }
        check(count==g.count && close(mass,g.mass),"mass or collision volume mismatch");
        for(auto f:g.panels) {
            auto p=f.origin;
            int n=f.normal;
            check(n>=0 && n<6 && f.width>0 && f.height>0,"bad panel");
            int a=n/2;
            if(!(n&1)) --p[a];
            for(int j=0;j<f.height;++j) for(int i=0;i<f.width;++i) {
                auto q=p;
                q[(a+1)%3]+=i;
                q[(a+2)%3]+=j;
                int c=key(q),other=c+((n&1)?-1:1)*step[a];
                check(owner[c]==id && owner[other]!=id && tags[c]==f.material &&
                      (tags[other]!=0)==f.scar,"incorrect face, finish or cut cap");
                check((mask[c]&64) && !(mask[c]&(1<<n)),"floating or repeated panel");
                mask[c]|=1<<n;
            }
        }
    };
    auto& fixed=*v.fixedTree();
    auditTree(fixed);
    std::size_t offset=0;
    for(auto& g:v.tiles()) if(g) expand(0,*g,fixed,offset);
    check(offset==fixed.local.size(),"extra fixed collider");
    for(auto& [id,m]:v.members()) {
        auditTree(*m->tree);
        offset=0;
        expand(id,*m->skin,*m->tree,offset);
        check(offset==m->tree->local.size() && int(m->cells.size())==m->skin->count,
              "incorrect member volume");
        int last=-1;
        for(auto c:m->cells) {
            check(c>last && c<int(owner.size()) && owner[c]==id,"wrong source list");
            last=c;
        }
    }
    Balance bins{};
    std::map<int,std::pair<int,double>> chips;
    for(int i=0;i<int(owner.size());++i) {
        int id=owner[i];
        check((tags[i]==0)==(id==-1),"material disappeared");
        if(id==-1) continue;
        int expected=0;
        if(id>=0) {
            expected=64;
            for(int n=0;n<6;++n) if(owner[i+((n&1)?-1:1)*step[n/2]]!=id) expected|=1<<n;
            ++bins[tags[i]][id!=0];
        } else {
            auto& sink=v.secondary().at(id);
            ++bins[tags[i]].at(2+sink.cause);
            ++chips[id].first;
            chips[id].second+=l.mass[tags[i]];
        }
        check(mask[i]==expected,"missing or extra face or collision cell");
    }
    check(chips.size()==v.secondary().size() && bins==v.inventory(),"stale material inventory");
    for(auto [id,p]:chips) {
        auto& r=v.secondary().at(id);
        check(p.first==r.count && close(p.second,r.mass),"secondary mass mismatch");
    }
}
} // namespace voxics::lab::publish
