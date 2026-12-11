// Standalone stock discovery audit. Never stepped; no changes to a solver.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <string_view>

namespace voxics {
extern std::vector<std::pair<bool,Vec3>> proposals; // witness_copy.py --sources
}

namespace {
void require(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
}
Vec3 vectorIn() {
    Vec3 v;
    std::cin>>v.x>>v.y>>v.z;
    return v;
}
void vec(Vec3 x) {std::cout<<' '<<x.x<<' '<<x.y<<' '<<x.z;}
struct Pose {
    Vec3 p;
    Quat q;
    void read() {
        p=vectorIn();
        std::cin>>q.w>>q.x>>q.y>>q.z;
    }
};
}

int main(int argc,char** argv) try {
    const bool neighbor=argc==2 && std::string_view(argv[1])=="--neighbor";
    require(argc==1 || neighbor,"usage: peak_geometry [--neighbor]");
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<std::setprecision(17);
    Rng rng{0x564f5849U};
    WorldConfig cfg;
    cfg.friction=.7;
    World fixture(cfg);
    for(int i=0;i<=172;++i) {
        std::size_t count=0;
        BrickMap map=chunk(i,rng,count);
        for(int k=0;k<3;++k)(void)rng.signedUnit();
        const int first=neighbor?130:136;
        if(i==first || i==first+36)fixture.addBody(std::move(map),{});
    }
    Body a=fixture.body(0),b=fixture.body(1);
    if(neighbor) {
        // Only the primary pair's voxel maps were archived. Export the
        // neighboring shapes before loading any external recorded poses.
        std::cout<<"[";snapshotBody(std::cout,a);
        std::cout<<",";snapshotBody(std::cout,b);std::cout<<"]\n";
    }
    const double base=cfg.contact_margin_voxels*a.map.voxelSize();
    const double h=cfg.fixed_dt/cfg.substeps;
    const std::array<Body*,2> members{&a,&b};
    unsigned count;
    std::cin>>count;
    for(unsigned sample=0;sample<count;++sample) {
        double margin=base;
        Pose pose[2][4]; // Discovery, integrated, first and second sweep
        Vec3 v[2],w[2];
        for(unsigned k=0;k<2;++k) {
            Body& body=*members[k];
            for(auto& p:pose[k])p.read();
            body.position=pose[k][0].p;
            body.orientation=pose[k][0].q;
            const Vec3 start=vectorIn(),spin=vectorIn();
            v[k]=vectorIn();w[k]=vectorIn();
            double mass,radius,budget;
            std::cin>>mass>>radius>>budget;
            const Aabb box=body.shape->localBounds();
            const double travel=(length(start)+length(spin)*radius+length(cfg.gravity)*h)*h;
            require(mass==body.mass && travel+.5*base==budget &&
                radius==length(max(abs(box.min-body.local_com),abs(box.max-body.local_com))),
                "geometry or discovery budget");
            margin+=travel;
        }
        ManifoldHistory history;
        history.match_distance_m=base;
        unsigned n;
        std::cin>>n;
        require(n<=8,"history cap");
        for(unsigned j=0;j<n;++j) {
            auto& c=history.previous.contacts[history.previous.count++];
            std::cin>>c.feature_id;
            c.local_a=vectorIn();c.local_b=vectorIn();c.normal=vectorIn();
        }
        proposals.clear();
        NarrowphaseStats stats;
        std::vector<Contact> raw;
        const auto kept=collide({a.shape.get(),a.gridTransform(),false},
                                {b.shape.get(),b.gridTransform(),false},margin,stats,base,&raw,n?&history:nullptr);
        require(stats.candidate_contacts==raw.size(),"raw count");
        std::cout<<"R "<<margin<<' '<<raw.size()<<' '<<stats.duplicate_contacts<<' '
                 <<proposals.size()<<' '<<stats.manifold_history_replacements<<' '
                 <<stats.rejected_penetrating_normals<<' '<<stats.rejected_speculative_normals<<'\n';
        for(auto [reverse,p]:proposals) {
            std::cout<<"T "<<reverse;vec(p);std::cout<<'\n';
        }
        for(const Contact& c:raw) {
            const bool selected=std::any_of(kept.contacts.begin(),kept.contacts.begin()+kept.count,
                [&](const Contact& k){return k.feature_id==c.feature_id;});
            const auto arm=[&](int k,int phase) {
                const auto local=k?c.local_b:c.local_a;
                return rotate(pose[k][phase].q,local-members[k]->local_com);
            };
            const auto project=[&](int phase) {
                return dot(pose[0][phase].p-pose[1][phase].p+arm(0,phase)-arm(1,phase),c.normal);
            };
            const double offset=c.separation-project(0);
            const Vec3 rel=v[0]+cross(w[0],arm(0,0))-v[1]-cross(w[1],arm(1,0));
            std::cout<<"F "<<c.feature_id<<' '<<selected<<' '<<c.separation;
            vec(c.local_a);vec(c.local_b);vec(c.normal);
            std::cout<<' '<<dot(rel,c.normal);
            for(int i=1;i<=3;++i)std::cout<<' '<<-(offset+project(i));
            std::cout<<'\n';
        }
    }
    return std::cout.flush()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
