#include "game.hpp"
#include "pipeline.hpp"
#include "mill_oracle.hpp"
#include "../src/lab/mill/features.hpp"
#include "../src/lab/mill/broadphase.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace voxics;
using namespace voxics::millgame;
namespace {
void check(bool condition,const char* text) {if(!condition) throw std::runtime_error(text);}

void candidateOrder() {
    // Brute force all leaves, in the required traversal order. No
    // interior node or approximate bound participates in the reference.
    using Tree=lab::mill::detail::RunTree<lab::publish::Proxy>;
    unsigned seed=501;
    auto real=[&] {return 2*variation(seed++)-1;};
    auto point=[&] {return Vec3{real(),real(),real()};};
    std::size_t count=0;
    auto compare=[&](const Tree& a,const Tree& b,double margin) {
        std::vector<std::pair<int,int>> expected,observed;
        auto walk=[&](auto self,int i,int j)->void {
            const auto& x=a.nodes.at(i);
            const auto& y=b.nodes.at(j);
            if(x.leaf>=0 && y.leaf>=0) {
                if(a.boxes[x.leaf].bounds.expanded(margin).overlaps(b.boxes[y.leaf].bounds))
                    expected.emplace_back(x.leaf,y.leaf);
            } else if(x.size>=y.size) {
                self(self,x.left,j);self(self,x.right,j);
            } else {
                self(self,i,y.left);self(self,i,y.right);
            }
        };
        if(!a.boxes.empty() && !b.boxes.empty()) walk(walk,0,0);
        a.pairs(b,margin,[&](int i,int j){observed.emplace_back(i,j);});
        check(expected==observed,"missing, extra or reordered collision candidate");
        count+=expected.size();
    };
    for(int rep=0;rep<64;++rep) {
        Tree a,b;
        for(auto* t:{&a,&b}) {
            int n=t==&a?rep%41:1+(rep*17)%51;
            for(int j=0;j<n;++j)
                t->local.push_back({point(),abs(point())*.25+Vec3{.01,.01,.01}});
            t->seal();
        }
        for(double offset:{0.,31.9999,-32.,1.e6,-1.e7}) {
            Vec3 p{offset,offset,-offset};
            a.transform({p,normalized(Quat{1,real(),real(),real()})});
            b.transform({p+point()*.2,normalized(Quat{1,real(),real(),real()})});
            for(double m:{0.,1./1024,.002,.184,.402,40.}) compare(a,b,m);
        }
    }
    // Exact touch and one representable value on either side of it.
    for(double x:{.125,.125+1./1024,.125+.002,.125+.402}) {
        Tree a,b;
        for(int i=0;i<8;++i) {
            a.local.push_back({{0.,double(i),0.},{.0625,.0625,.0625}});
            b.local.push_back({{x,double(i),0.},{.0625,.0625,.0625}});
        }
        a.seal();b.seal();
        a.transform({});b.transform({});
        double gap=x-.125;
        for(double m:{std::nextafter(gap,0.),gap,std::nextafter(gap,1.)}) compare(a,b,m);
    }
    check(count>80000,"insufficient intersecting run coverage");
}

void separatingFeatures() {
    // Compare the shared-rotation cache with the original one-run path,
    // including parallel edges, shallow tilt and edge-on-edge cases.
    namespace sat=lab::collapse::collision;
    lab::mill::detail::Features axes;
    unsigned seed=74;
    auto random=[&] {return 2*variation(seed++)-1;};
    auto v=[&] {return Vec3{random(),random(),random()};};
    int hits=0,edges=0;
    for(int pair=0;pair<64;++pair) {
        Quat q=normalized(Quat{1,random(),random(),random()});
        Quat r=pair==0?q:pair==1?normalized(Quat{1,1.e-7,0,0}*q):
            normalized(Quat{1,random(),random(),random()});
        axes.reset();
        for(int run=0;run<200;++run) {
            auto size=[&]{return abs(v())*.4+Vec3{.05,.05,.05};};
            auto a=sat::transform({{},size()},{},q);
            auto b=sat::transform({{},size()},v()*.95,r);
            constexpr double margin=.055;
            sat::Patch reference{},cached{};
            sat::Hints hints{};
            sat::discover(reference,{&a,1},{&b,1},margin,hints);
            sat::Feature feature{};
            if(a.bounds.expanded(margin).overlaps(b.bounds) && axes.closest(a,b,margin,feature)) {
                sat::clipFeature(cached,a,b,margin,feature);
                edges+=feature.axis>=6;
            }
            check(reference.count==cached.count,"run feature count");
            hits+=cached.count;
            for(int i=0;i<cached.count;++i) {
                auto& x=reference.hits[i];
                auto& y=cached.hits[i];
                check(x.point==y.point && x.normal==y.normal && x.gap==y.gap,"run witness drift");
            }
        }
    }
    check(hits>1000 && edges>100,"run sample coverage");
}

void auditMaterial(const Site& site,const lab::mill::World& world,const Frame& frame) {
    auto owner=world.owners();
    std::vector<unsigned char> used(capacity);
    std::vector<Fragment> fragments;
    std::vector<double> mass(frame.chips.size());
    std::vector<int> count(frame.chips.size());
    double sum=0;
    for(std::size_t i=0;i<frame.chips.size();++i) fragments.push_back(world.fragment(i));
    Inventory rebuilt{};
    for(auto [c,id]:world.contributions()) {
        check(c>=0 && c<capacity && site[c].material!=lab::mill::Material::Air,"missing chip source");
        check(owner[c]<0 && !used[c],"cell assigned to two recipients");
        check(id>=0 && id<int(fragments.size()),"missing chip");
        auto& g=fragments[id];
        ++count[id];
        mass[id]+=properties(site[c].material).mass;
        ++rebuilt[std::size_t(site[c].material)].chips.at(std::size_t(g.origin));
        used[c]=1;
    }
    for(std::size_t i=0;i<fragments.size();++i) {
        auto& g=fragments[i];
        check(count[i]>0 && count[i]==g.count && mass[i]==g.mass,"chip has missing or extra mass");
        sum+=g.mass;
    }
    for(Cell c:site.cells) {
        auto& row=rebuilt[std::size_t(site[c].material)];
        if(owner[c]<0) check(used[c],"unclaimed material");
        else if(!owner[c]) ++row.fixed;
        else ++row.rigid;
    }
    for(auto& p:frame.parts) sum+=p.skin->mass;
    check(std::abs(sum-site.mass)<site.mass*1.e-10,"unbalanced total mass");
    check(rebuilt==world.inventory() && rebuilt==frame.inventory,"incorrect material ledger");
}

void auditSkin(const Site& s,const lab::mill::World& world,const Frame& frame) {
    auditMaterial(s,world,frame);
    std::vector<unsigned char> faces(capacity);
    auto owner=world.owners();
    int total=0;
    for(auto& part:frame.parts) {
        auto& skin=*part.skin;
        check(finite(skin.inverse)&&finite(skin.inertia)&&skin.mass>0,"invalid mass");
        auto product=skin.inverse*skin.inertia-Mat3::identity();
        for(double x:product.a) check(std::abs(x)<1.e-8,"inverse inertia");
        int count=0;
        for(auto& b:skin.solids) {
            auto cell=[](double n){return int(std::round(n*10));};
            Vec3 a=b.center-b.half,c=b.center+b.half;
            for(int y=cell(a.y);y<cell(c.y);++y)
                for(int z=cell(a.z);z<cell(c.z);++z)
                    for(int x=cell(a.x);x<cell(c.x);++x) {
                        int i=key(x,y,z);
                        check(owner[i]==part.id && !faces[i],"collision run leaks or duplicates cells");
                        faces[i]=64;++count;
                    }
        }
        check(count==skin.count,"collision volume");
        total+=count;
        for(auto& panel:skin.panels) {
            int n=panel.normal,k=n/2;
            auto p=panel.origin;
            if(!(n&1)) --p[k];
            for(int j=0;j<panel.height;++j) for(int i=0;i<panel.width;++i) {
                Cell c=key(p)+stride[(k+1)%3]*i+stride[(k+2)%3]*j;
                check(owner[c]==part.id && owner[c+adj[n]]!=part.id,"hidden or floating skin");
                check(panel.material==s[c].material,"material drift");
                check(panel.scar==(s[c+adj[n]].material!=lab::mill::Material::Air),"wrong fracture cap");
                check((faces[c]&64)&&!(faces[c]&(1<<n)),"duplicate face");
                faces[c]|=1<<n;
            }
        }
    }
    for(int c:s.cells) if(owner[c]>=0) {
        int expected=64;
        for(int n=0;n<6;++n) if(owner[c]!=owner[c+adj[n]]) expected|=1<<n;
        check(faces[c]==expected,"incomplete skin or collider");
        --total;
    }
    check(!total,"volume totals");
}

void controls(const Site& s) {
    Player player(s);
    Frame f;
    auto& w=player.simulation();
    w.capture(f);
    auditSkin(s,w,f);
    check(s.cells.size()>200000,"asset too small");
    auto intact=w.hash();
    for(int i=0;i<240;++i) {
        auto trial=player.advance(1,{},f);
        auto& m=trial.metrics;
        check(!m.removed&&!m.released&&!m.bonds_failed&&m.fixed==int(s.cells.size()),"intact failed");
    }
    player.reset();
    check(intact==w.hash(),"reset");
    auto ray=[&] {return f.pick({1.5,8.,20.},{0,0,-1});};
    auto front=ray();
    check(front.valid&&std::abs(front.point.z-3.8)<1.e-6,"wall pick");
    auto cut=player.advance(1,front.brush(1.2),f);
    check(cut.metrics.removed>=900 && f.retained>.98 && !f.chips.empty(),"local cut");
    auto rear=ray();
    check(rear.valid&&std::abs(rear.point.z-.2)<1.e-6,"ray through cut");
    auditSkin(s,w,f);
    Renderer a(959,541,1),b(959,541,3);
    std::vector<Color> x(959*541),y(x.size());
    Controls ui;
    a.draw(f,ui.camera,x);b.draw(f,ui.camera,y);
    check(x==y,"render worker count");
    // Reuse the opaque pass while the chips move. Compare with a cold
    // draw after motion, camera changes, and an edit of the far partition.
    auto compare=[&] {
        Renderer cold(959,541,1);
        cold.draw(f,ui.camera,x);b.draw(f,ui.camera,y);
        check(x==y,"stale depth, shadow or color after cache reuse");
    };
    compare();
    auto saved=f;
    // Same camera, no new skin allocations. Remove a tile, move
    // another across bands, then restore the previous view verbatim.
    check(f.parts.size()>2,"missing standing render tiles");
    f.parts.erase(f.parts.begin()+f.parts.size()/2);
    compare();
    f.parts.front().pose.position={1.37,3.,.1};
    compare();
    f=saved;
    compare();
    compare();
    f.chips.front().material=lab::mill::Material::Copper;
    f.chips.front().half*=1.5;
    compare();
    f=saved;
    f.chips.front().position.y+=1;
    compare();
    ui.orbit(88.,-42.);
    compare();
    ui.home();
    compare();
    f=std::move(saved);
    auto tape=writeTape(player.actions());
    auto hash=w.hash();
    player.reset(parseTape(tape));
    player.advance(1,{},f);
    check(w.hash()==hash && writeTape(player.actions())==tape,"round trip");
    compare();
    player.advance(1,rear.brush(.6),f);
    compare();
    player.replay();
    player.advance(1,front.brush(.28),f);
    check(player.actions().size()==1 && w.hash()!=hash,"branch");
    player.advance(360,{},f);
    check(f.loose==0 && f.retained>.99,"small trim control");
    for(auto input:{"","VOXICS-MILL 1\n", "VOXICS-MILL 1\n0 0 0 0 0 0 1 99\n",
                    "VOXICS-MILL 1\n2 1 2 3 0 1 0 2\n2 2 3 2 1 0 0 2\n",
                    "VOXICS-MILL 1\n1 2 3 4 0 1 0 1 extra\n"}) {
        bool failed=false;
        try {(void)parseTape(input);} catch(const std::invalid_argument&) {failed=true;}
        check(failed,"invalid take accepted");
    }
    std::cout<<"PASS intact, local edit, cut-through picking, mesh, render, replay and trim\n";
}

void longTake(const Site& s,bool audit,unsigned workers,std::vector<std::uint64_t>& hashes) {
    Player p(s,workers);
    p.reset(demonstration());
    auto& world=p.simulation();
    Frame f;
    int hits=0,fractures=0,awake=0,misses=0,removed=0,first=0,chips=0;
    double penetration=0,travel=0;
    mill_audit::Check oracle(s);
    std::vector<int> before(world.owners().begin(),world.owners().end());
    std::size_t claimed=0;
    std::uint64_t revision=0;
    std::optional<Pipeline> pipe;
    if(workers>1) pipe.emplace(p);
    for(int i=0;i<2700;++i) {
        Step result;
        if(pipe) {
            pipe->begin(1,{},true);
            const Frame& visible=pipe->published();
            check(visible.tick==std::uint64_t(i+1) && visible.poseTick==std::uint64_t(i),
                  "incorrect published step");
            result=pipe->finish();
            world.capture(f);
            check(visible.revision==f.revision && visible.inventory==f.inventory &&
                  visible.parts.size()==f.parts.size() && visible.chips.size()==f.chips.size(),
                  "material changed during integration");
            for(std::size_t j=0;j<f.parts.size();++j)
                check(visible.parts[j].id==f.parts[j].id && visible.parts[j].skin==f.parts[j].skin,
                      "displayed obsolete shape");
            for(std::size_t j=0;j<f.chips.size();++j)
                check(visible.chips[j].seed==f.chips[j].seed &&
                      visible.chips[j].material==f.chips[j].material &&
                      visible.chips[j].half==f.chips[j].half,"incorrect chip generation");
        } else result=p.advance(1,{},f);
        check(f.tick==f.poseTick,"unfinished pose");
        auto& m=result.metrics;
        auto hash=world.hash();
        if(workers==1) hashes.push_back(hash);
        else check(hash==hashes.at(i),"worker or replay divergence");
        check(m.detached+m.grains+m.fixed==int(s.cells.size()),"lost cells");
        check(std::isfinite(f.drop)&&std::isfinite(f.retained),"invalid score");
        removed+=m.removed;misses+=result.misses;
        hits+=m.rubble_hits;fractures+=m.fractures;
        if(m.awake) {awake=i+1;if(!first) first=awake;}
        if(m.active_chips) chips=i+1;
        if(i==2219) {
            check(!m.awake,"rigid bodies still awake at 37 seconds");
            std::cout<<"37 s hash "<<hash<<" moving chips "<<m.active_chips<<'\n';
        }
        penetration=std::max(penetration,m.overlap);
        travel=std::max(travel,m.travel);
        bool changed=m.removed||m.crushed||m.shed||m.fractures||m.released;
        check(changed==(m.transfers>0),"incorrect transfer flag");
        if(changed) revision=f.tick;
        check(f.revision==revision,"stale material revision");
        if(audit && changed) {
            check(m.ready_ms>=m.ownership_ms && m.ready_ms>=m.tree_ms,"incorrect stage clocks");
            for(auto [cell,chip]:world.contributions().subspan(claimed))
                check(world.fragment(chip).parent==before.at(cell),"chip from wrong source");
            claimed=world.contributions().size();
            int moved=0;
            for(auto c:s.cells) {
                auto id=world.owners()[c];
                if(before[c]!=id) ++moved;
                before[c]=id;
            }
            check(moved==m.transfers,"owner map and transfer counts disagree");
            auditSkin(s,world,f);
        }
        if(audit && (m.awake || changed || awake==i)) oracle.sample(world,f,changed);
        if(i==630||i==1680||i==1760||i==2219) auditSkin(s,world,f);
    }
    auto& r=oracle.result;
    std::cout<<std::fixed<<std::setprecision(4)<<"workers "<<workers<<" ticks "<<f.tick
             <<" cut "<<removed<<" missed "<<misses<<" retained "<<f.retained
             <<" drop "<<f.drop<<" chips "<<f.chips.size()<<" loose "<<f.loose
             <<" awake "<<f.awake<<" motion "<<first<<"-"<<awake<<" last moving chip "<<chips
             <<" fractures "<<fractures<<" rubble strikes "<<hits<<" travel "<<travel
             <<" solver mm "<<1000*penetration<<" hash "<<world.hash()<<'\n';
    if(audit) std::cout<<"SAT tests "<<r.tests<<" moving/retained/floor mm "<<r.moving*1000
                       <<'/'<<r.retained*1000<<'/'<<r.floor*1000<<" peak at tick "<<r.tick
                       <<" ids "<<r.worstA<<'/'<<r.worstB<<'\n';
    check(!p.pending() && !misses && p.played()==int(demonstration().size()),"incomplete take");
    check(f.loose>10 && f.retained>.12 && f.retained<.7 && f.drop>.25,"missing collapse");
    check(hits>0 && fractures>0,"no secondary fracture / rubble interaction");
    check(!f.awake,"rigid bodies still awake at end");
    check(chips>0 && chips<=2640,"secondary debris did not settle and stay still for a second");
    check(travel<=.2 && penetration<=.025 && r.max()<=.025,"motion or overlap");
}
} // namespace

int main(int argc,char** argv) {
    try {
        candidateOrder();
        separatingFeatures();
        Site site;
        controls(site);
        if(argc>1) {
            std::vector<std::uint64_t> hashes;
            longTake(site,true,1,hashes);
            if(std::string_view(argv[1])=="--full") longTake(site,false,4,hashes);
        }
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
