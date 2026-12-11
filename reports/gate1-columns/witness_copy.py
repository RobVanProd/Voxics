#!/usr/bin/env python3
"""Emit the published offline calculation plus a post-projection observer."""
import argparse
import hashlib
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--sources', action='store_true', help='emit the separate proposal observer')
path = Path(__file__).with_name('joint_patch.cpp')
if parser.parse_args().sources:
    collision = path.parents[2]/'src/collision.cpp'
    if hashlib.sha256(collision.read_bytes()).hexdigest() != '12cff5188b8823f2af446adde9b7f6715ba9843c9015842acaefd52a0eeae28c':
        raise SystemExit('re-audit source emission')
    text = collision.read_text()
    mark = 'const auto emit=[&](const SurfaceSample& sample,Vec3 target_point,const SdfQuery& raw) {'
    if text.count(mark) != 1:
        raise SystemExit('ambiguous emit site')
    text = text.replace('namespace voxics {', 'namespace voxics {\nstd::vector<std::pair<bool,Vec3>> proposals;')
    print(text.replace(mark, mark+'\n            proposals.emplace_back(reverse,sample.local_position);'), end='')
    raise SystemExit

if hashlib.sha256(path.read_bytes()).hexdigest() != '3972510d0e16f5846c30cc6bef43eaa917dd14a41e8df8ba94e155b3baa8ae86':
    raise SystemExit('re-audit detached replay')
source = path.read_text().replace('../../apps/gate1_bench.cpp', 'apps/gate1_bench.cpp')
source = source.replace('namespace voxics {', 'namespace voxics {\nextern std::vector<std::pair<bool,Vec3>> proposals;')
observer = r'''
struct Winner {
    double depth{},runner{},axis_gap{};
    IVec3 p{},q{};
    Vec3 n{};
    unsigned axis{};
};
Winner limiting(const Body& a,const Body& b) {
    using namespace overlap_oracle_detail;
    const auto l=frame(a),r=frame(b);
    const double h=a.map.voxelSize();
    check(h==b.map.voxelSize(),"edge length");
    const PairAxes axes(l.axes,h,r.axes,h);
    check(axes.count==15,"parallel axes: re-audit axis indices");
    Winner best;
    for(auto p:l.occupied)for(auto q:r.occupied) {
        const Vec3 x=l.grid.apply({(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h});
        const Vec3 y=r.grid.apply({(q.x+.5)*h,(q.y+.5)*h,(q.z+.5)*h});
        const auto depth=axes.overlap(y-x);
        if(!depth)continue;
        if(*depth<=best.depth) {
            best.runner=std::max(best.runner,*depth);
            continue;
        }
        best.runner=best.depth;
        best.depth=*depth;
        best.p=p;best.q=q;
        std::array<std::pair<double,unsigned>,15> scores;
        for(unsigned i=0;i<15;++i)
            scores[i]={axes.radius_sums[i]-std::abs(dot(y-x,axes.directions[i])),i};
        std::sort(scores.begin(),scores.end());
        best.axis=scores[0].second;
        best.axis_gap=scores[1].first-best.depth;
        best.n=axes.directions[best.axis];
        if(dot(best.n,y-x)>0)best.n=-best.n; // B -> A
    }
    check(best.depth>0,"no occupied overlap");
    return best;
}

double distanceToVoxel(Vec3 x,IVec3 p,double h) {
    const Vec3 lo{p.x*h,p.y*h,p.z*h},hi{(p.x+1)*h,(p.y+1)*h,(p.z+1)*h};
    return length(max(max(lo-x,x-hi),Vec3{}));
}

// Recover the independent crossed-edge support points by translating the
// two boxes to first touch along the SAT axis. For each edge also count
// other occupied cells incident across either face or across the diagonal.
struct Edge {
    Vec3 point{},along{};
    unsigned adjacent{};
};
Edge support(const Body& body,IVec3 cell,unsigned axis,Vec3 outward) {
    const auto axes=overlap_oracle_detail::boxAxes(body.orientation);
    const double h=body.map.voxelSize();
    Edge edge;
    edge.along=axes[axis];
    IVec3 diagonal=cell;
    for(unsigned k=0;k<3;++k) {
        edge.point[k]=(cell[k]+.5)*h;
        if(k==axis)continue;
        const int sign=dot(axes[k],outward)>0?1:-1;
        edge.point[k]+=sign*.5*h;
        auto next=cell;
        next[k]+=sign;diagonal[k]+=sign;
        edge.adjacent+=body.map.occupied(next);
    }
    edge.adjacent+=body.map.occupied(diagonal);
    return edge;
}

void attribute(const Bodies& integrated,const std::array<Bodies,2>& native,
               const std::array<Bodies,2>& joint,const std::vector<Anchor>& anchors,
               const std::vector<double>& radius,const WorldConfig& cfg) {
    // Both sweeps on both branches are over. Read only the original
    // discovery pose B, saved feature IDs and their discovery separations.
    unsigned i;
    std::cin>>i;
    const unsigned j=i+1;
    Bodies discovery=integrated;
    const double base=cfg.contact_margin_voxels*discovery.at(i).map.voxelSize();
    const double h=cfg.fixed_dt/cfg.substeps;
    double margin=base;
    for(unsigned id:{i,j}) {
        Pose p;p.read();p.set(discovery.at(id));
        const auto v=vectorIn(),w=vectorIn();
        double budget;
        std::cin>>budget;
        const auto travel=(length(v)+length(w)*radius[id]+length(cfg.gravity)*h)*h;
        check(travel+.5*base==budget,"discovery travel");
        margin+=travel;
    }
    const auto& a=discovery[i];const auto& b=discovery[j];
    NarrowphaseStats stats;
    std::vector<Contact> raw;
    // History only affects reduction. Discard the returned manifold; the
    // authoritative four selected rows are the actual recorded ones.
    proposals.clear();
    (void)collide({a.shape.get(),a.gridTransform(),false},
                  {b.shape.get(),b.gridTransform(),false},margin,stats,base,&raw,nullptr);
    check(stats.candidate_contacts==raw.size(),"candidate accounting");
    std::vector<bool> selected(raw.size());
    unsigned found=0;
    for(auto row:anchors)if(row.a==i && row.b==j) {
        std::uint64_t feature;
        double depth;
        std::cin>>feature>>depth;
        const auto& c=row.c;
        auto match=std::find_if(raw.begin(),raw.end(),[&](const Contact& v){
            return v.feature_id==feature && v.normal==c.normal && v.local_a==c.local_a
                   && v.local_b==c.local_b && v.separation==depth;
        });
        check(match!=raw.end(),"logged selection not among original candidates");
        const auto m=match-raw.begin();
        check(!selected[m],"duplicate selection");
        selected[m]=true;
        ++found;
    }
    check(found==4,"retained count");
    std::cout<<"R "<<raw.size()<<' '<<stats.duplicate_contacts<<' '<<margin<<' '<<proposals.size()<<'\n';
    for(auto [reverse,p]:proposals)
        std::cout<<"T "<<reverse<<' '<<p.x<<' '<<p.y<<' '<<p.z<<'\n';
    const auto vec=[](auto x){std::cout<<' '<<x.x<<' '<<x.y<<' '<<x.z;};
    std::vector<Anchor> frozen;
    for(unsigned k=0;k<raw.size();++k) {
        const auto& c=raw[k];
        const auto ra=rotate(a.orientation,c.local_a-a.local_com);
        const auto rb=rotate(b.orientation,c.local_b-b.local_com);
        frozen.push_back({i,j,c,c.separation-dot(a.position-b.position+ra-rb,c.normal)});
        std::cout<<"F "<<c.feature_id<<' '<<selected[k]<<' '<<c.separation;
        vec(c.local_a);vec(c.local_b);vec(c.normal);std::cout<<'\n';
    }
    const auto inspect=[&](const char* phase,const Bodies& bodies) {
        const auto& u=bodies[i];const auto& v=bodies[j];
        const Winner win=limiting(u,v);
        std::cout<<"S "<<phase<<' '<<win.depth<<' '<<win.depth-win.runner
                 <<' '<<win.axis<<' '<<win.axis_gap;
        vec(win.p);vec(win.q);vec(win.n);std::cout<<'\n';
        const double edge=u.map.voxelSize();
        const auto tu=u.gridTransform(),tv=v.gridTransform();
        if(win.axis>=6) {
            const unsigned l=(win.axis-6)/3,r=(win.axis-6)%3;
            auto x=support(u,win.p,l,-win.n),y=support(v,win.q,r,win.n);
            const auto d=tv.apply(y.point)-tu.apply(x.point)-win.n*win.depth;
            const double c=dot(x.along,y.along);
            const double beta=(c*dot(x.along,d)-dot(y.along,d))/(1-c*c);
            const double alpha=dot(x.along,d)+c*beta;
            x.point[l]+=alpha;y.point[r]+=beta;
            const auto error=length(tv.apply(y.point)-tu.apply(x.point)-win.n*win.depth);
            check(std::abs(alpha)<edge/2 && std::abs(beta)<edge/2 &&
                  error<1e-12,"crossed-edge witness");
            std::cout<<"E "<<x.adjacent<<' '<<y.adjacent<<' '<<error;
            vec(x.point);vec(y.point);std::cout<<'\n';
        }
        for(auto& row:frozen) {
            const auto& c=row.c;
            const auto p=tu.apply(c.local_a),q=tv.apply(c.local_b);
            const double da=distanceToVoxel(c.local_a,win.p,edge);
            const double db=distanceToVoxel(c.local_b,win.q,edge);
            std::cout<<"C "<<-row.update(bodies)<<' '<<da<<' '<<db
                     <<' '<<length(c.normal-win.n)<<' '<<win.depth-dot(q-p,win.n)
                     <<' '<<length(cross(q-p,win.n))<<'\n';
        }
    };
    inspect("B",discovery);inspect("I",integrated);
    inspect("P",native[0]);inspect("Q",native[1]);
    inspect("U",joint[0]);inspect("V",joint[1]);
}
'''
marker = '            const auto& a=original[k];const auto& b=test[k];'
if source.count(marker) != 1 or source.count('struct Sample {') != 1:
    raise SystemExit('ambiguous observation site')
source = source.replace('struct Sample {', observer+'\nstruct Sample {')
print(source.replace(marker, '            if(!k)attribute(body,native,joint,rows,radius,cfg);\n'+marker), end='')
