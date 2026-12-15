#include "game.hpp"
#include "palette.hpp"
#include "pipeline.hpp"
#include "pixels.hpp"
#include "mill_oracle.hpp"
#include "../src/lab/mill/features.hpp"
#include "../src/lab/mill/footprint.hpp"
#include "../src/lab/mill/grain_grid.hpp"
#include "../src/lab/mill/neighborhood.hpp"
#include "../src/lab/mill/release.hpp"
#include "../src/lab/mill/state.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace voxics;
using namespace voxics::millgame;
namespace {
void check(bool condition,const char* text) {if(!condition) throw std::runtime_error(text);}

void fractureOrder() {
    // Direct six-neighbor walk, independent of the run and strip searches.
    // Check cell order inside every member, including the small components
    // whose flood order determines which grains they become.
    lab::mill::Baker baker;
    auto work=baker.marks;
    std::vector<Cell> cells;
    auto add=[&](int x,int y,int z,int side) {
        auto c=lab::mill::key(x,y,z);
        cells.push_back(c);
        baker.marks[c]=static_cast<unsigned char>(side);
    };
    auto compare=[&](bool ordered) {
        for(Cell c:cells) work[c]=baker.marks[c];
        std::vector<std::vector<Cell>> expected;
        for(Cell c:cells) if(auto side=work[c]) {
            work[c]=0;
            auto& part=expected.emplace_back();
            part.push_back(c);
            for(size_t i=0;i<part.size();++i) for(int d:lab::mill::adj) {
                Cell other=part[i]+d;
                if(work[other]==side) {work[other]=0;part.push_back(other);}
            }
            if(!ordered && int(part.size())>=lab::mill::Baker::chipLimit)
                std::sort(part.begin(),part.end());
        }
        check(baker.islands(cells,ordered)==expected,"fracture changed component or source order");
        for(Cell c:cells) check(!baker.marks[c],"stale fracture mark");
        cells.clear();
    };
    for(int count:{559,560,561}) {
        for(int i=0;i<count;++i) add(i%40,i/40,0,1);
        add(41,14,0,2);
        compare(false);
    }
    for(unsigned trial=0;trial<80;++trial) {
        for(int y=0;y<9;++y) for(int z=0;z<11;++z) for(int x=0;x<36;++x) {
            auto r=scatter(unsigned(lab::mill::key(x,y,z))+trial*17);
            // Narrow bridges to a common back wall, adjacent fracture
            // sides and interrupted rows with varying amounts of damage.
            int side=trial<4?(z==10 || x%3==0?1:0):
                r%10<trial%6?0:((r>>8)%7<trial%7?1:2);
            add(x,y,z,side);
        }
        if(trial%4==1) std::reverse(cells.begin(),cells.end());
        compare(trial%9==1);
    }
}

void patchOrder() {
    using namespace lab::mill;
    Baker baker;
    std::vector<int> label(capacity);
    auto alive=baker.marks;
    constexpr int sections=8*3*4;
    std::vector<std::vector<Cell>> source(sections+1);
    for(int y=0;y<21;++y) for(int z=0;z<20;++z) for(int x=0;x<80;++x) {
        Cell c=key(x-40,y,z-10);
        label[c]=1+x/10+8*(z/5+4*(y/7));
        source[label[c]].push_back(c);
    }
    for(unsigned trial=0;trial<36;++trial) {
        ReleasedPatches group;
        group.reserve(source.size(),sections);
        std::vector<Cell> order,crushed;
        for(int k=0;k<sections;++k) {
            // A permutation of nonzero IDs. Some adjoining patches have
            // already fallen or stay behind and still have labels.
            int id=1+(53*k+7*int(trial))%sections;
            auto seed=scatter(unsigned(id)+trial*811);
            if(trial>1 && seed%5==0) continue;
            auto cells=source[id];
            std::rotate(cells.begin(),cells.begin()+seed%cells.size(),cells.end());
            std::vector<ReleasedPatches::Edge> edges;
            std::vector<int> adjacent;
            for(Cell c:cells) {
                order.push_back(c);
                auto pos=index(c);
                bool remove=trial==1 || (trial>1 && (pos.x==3 || (seed%3 &&
                    scatter(unsigned(c)+trial*67)%100<trial*2)));
                if(remove) {
                    crushed.push_back(c);
                    baker.marks[c]=static_cast<unsigned char>(2+(c%2));
                } else alive[c]=1;
                for(int d:adj) if(int other=label[c+d];other && other!=id) {
                    edges.push_back({c,c+d});
                    adjacent.push_back(other);
                }
            }
            auto& patch=group.take(id,cells,edges);
            check(cells.empty() && edges.empty(),"release left a second patch owner");
            std::sort(adjacent.begin(),adjacent.end());
            adjacent.erase(std::unique(adjacent.begin(),adjacent.end()),adjacent.end());
            patch.neighbors=std::move(adjacent);
        }
        // Ignore all saved edges, labels and graph components for the oracle.
        check(group.sameCells(order),"release rejected its source");
        if(order.size()>=2) {
            std::swap(order[0],order[1]);
            check(!group.sameCells(order),"release accepted a permutation");
            std::swap(order[0],order[1]);
            check(!group.sameCells(std::span(order).subspan(1)),"release accepted a subset");
        }
        std::vector<std::vector<Cell>> expected;
        for(Cell c:order) if(alive[c]) {
            alive[c]=0;
            auto& part=expected.emplace_back();
            part.push_back(c);
            for(size_t j=0;j<part.size();++j) for(int d:adj) {
                Cell other=part[j]+d;
                if(alive[other]) {alive[other]=0;part.push_back(other);}
            }
            if(int(part.size())>=Baker::chipLimit) std::sort(part.begin(),part.end());
        }
        check(group.islands(baker,label,crushed)==expected,"mixed release differs from fresh flood");
        for(Cell c:order) check(!baker.marks[c],"stale release contact");
    }
}

void debrisSupports(const Site& site,unsigned workers,int n) {
    using namespace lab::mill;
    // An isolated bed outside the building. The first sleeper deposits
    // second during this tick. Next tick both are asleep at the same
    // height, so the higher source index must win the tie.
    Engine sim(site,{workers});
    auto& grains=sim.aggregate->grains;
    Grain airborne{};
    airborne.radius=.1;
    airborne.chip.position={25,32,0};
    grains.assign(n,airborne);
    // A support on one side of a flight batch, its dependent in the
    // next batch and a pre-existing sleeper at the far end of the list.
    bool small=n==3;
    int first=small?0:95,dependent=small?2:96,last=small?1:n-2;
    Grain rest{};
    rest.radius=.1;
    rest.chip.position={21.3,5.1,.4};
    rest.normal={0,1,0};
    rest.support=-1;
    rest.quiet=23;
    grains[first]=rest;
    // The later support will fall asleep during this step, too late
    // to hold a dependent that precedes it in the source list.
    if(!small) {
        grains.back()=rest;
        grains.back().chip.position={24,11.8,0};
        grains[0]=rest;
        grains[0].support=-3-(n-1);
        grains[0].chip.position={24,12,0};
    }
    rest.support=0;
    rest.asleep=true;
    rest.quiet=24;
    grains[last]=rest;
    Grain falling{};
    falling.radius=.1;
    falling.chip.position=rest.chip.position+Vec3{0,.19,0};
    sim.changed=false;
    auto probe=[&](int expected) {
        grains[dependent]=falling;
        sim.aggregate->advance();
        check(grains[dependent].support==-3-expected,"incorrect debris support order");
        check(std::abs(grains[dependent].chip.position.y-5.3)<1.e-12,"debris bed height");
    };
    probe(first);
    check(grains[first].asleep && grains[last].asleep,"support did not become stationary");
    if(!small) check(grains.back().asleep && !grains[0].asleep && grains[0].chip.position.y<12,
                     "later settlement applied too soon");
    probe(last);
    probe(last);
    // Retiring a standing support wakes its chip. A fresh bed should
    // now uncover the other sleeper, including in the old hashed cell.
    sim.changed=true;
    probe(first);
    check(!grains[last].asleep && grains[last].chip.position.y<5.1,"obsolete debris support");
    sim.changed=false;
    probe(first);
}

void layers() {
#ifdef VOXICS_AVX2
    if(!game::pixels::available()) return;
    if(__builtin_cpu_supports("avx512f")) {
        // Use odd pitches, unaligned starts and exact texel boundaries.
        // Invalid lanes must not read the map, even for a 2x2 allocation.
        int shaded=0;
        for(int stride:{2,7,16,39}) {
            std::vector<float> map(stride*stride);
            for(int i=0;i<stride*stride;++i) map[i]=float((i%7)-2);
            for(int j=0;j<96;++j) {
                int x=j%3,last=x+48,end=last+j%16;
                std::vector<Color> pixels(end);
                std::vector<float> z(end);
                for(int i=0;i<end;++i) {
                    pixels[i]=scatter(i+256*j);
                    if(i%11==0) pixels[i]&=0xffffff;
                    z[i]=i%13?.25f*(1+i%5):0;
                }
                auto raw=pixels,reference=pixels;
                float u=(j%4)*.5f-.5f,v=j%2?float(stride-1):0.f;
                float dx=(j%6-2)*.03125f,dy=(j%9-4)*.015625f;
                int done=game::pixels::shadows(x,last,reference.data(),z.data(),map.data(),stride,
                                              u,v,-.068f,0,0,0,dx,dy,0);
                int stop=scan::sunlight(x,end,pixels.data(),z.data(),map.data(),stride,
                                        u,v,-.068f,0,0,0,dx,dy,0);
                check(done==last && stop==last && pixels==reference,"wide lighting, map edge or tail changed");
                for(int i=x;i<last;++i) shaded+=pixels[i]!=raw[i];
            }
        }
        check(shaded>1000,"wide shadow coverage");
    }
    // Repeated depth increments can round differently from z + k*dz.
    // Place the same run twice with different colours to test ties, and
    // let the last run end against the actual allocation for ASan.
    struct Run {int at,end;float z,dz;Color color;};
    for(int width=4;width<=35;++width) for(int length=1;length<=width;++length) {
        int left=width-length;
        for(int mask=0;mask<16;++mask) {
            std::vector<float> z(width);
            std::vector<Color> pixels(width);
            for(int i=0;i<width;++i) {
                pixels[i]=scatter(i+mask*width);
                z[i]=(mask>>(i%4))&1?.25f:.5f;
            }
            float dz=mask%2?.0000137f:-.0000137f;
            std::array<Run,4> runs{{
                {0,length,.5f,0.f,123},
                {left,width,.5f,dz,456},
                {left,width,.5f,dz,789},
                {left,width,.49998f,-dz,999}
            }};
            auto expected=z;
            auto paint=pixels;
            for(auto r:runs) for(int i=r.at;i<r.end;++i,r.z+=r.dz) {
                if(expected[i]<r.z) {expected[i]=r.z;paint[i]=r.color;}
            }
            scan::debris(runs,z.data(),pixels.data(),width);
            check(expected==z && paint==pixels,"fragment tie, tail or accumulated depth changed");
        }
    }
    // All 256 combinations of depth comparisons, including ties.
    // Vary both alignment and dust radius across each group of lanes.
    for(int code=0;code<256;++code) for(int start=0;start<8;++start) {
        std::array<Color,32> dst{},paint{};
        std::array<float,32> z{},layer{};
        for(int i=0;i<32;++i) {
            dst[i]=scatter(i+code*32);
            paint[i]=scatter(i+341);
            auto k=(i-start+8)&7;
            z[i]=(code>>k)&1?.25f:.5f;
            layer[i]=.5f;
        }
        auto old=dst;
        auto copy=z;
        int end=scan::compose(start,start+21,z.data(),dst.data(),layer.data(),paint.data());
        check(end==start+16,"unexpected depth batch");
        for(int i=0;i<32;++i) {
            bool use=i>=start && i<end && copy[i]<layer[i];
            check(dst[i]==(use?paint[i]:old[i]) && z[i]==(use?layer[i]:copy[i]),"depth tie or tail changed");
        }
        dst=old;
        double center=start+8+variation(code),radius=.0625+(code%23);
        float dy=float(variation(code+3));
        double opacity=(code%7)*.125;
        end=scan::smoke(start,start+21,copy.data(),dst.data(),731.,731.*.25,center,radius,dy,opacity);
        check(end==start+16,"unexpected smoke batch");
        for(int i=start;i<end;++i) if(copy[i]*731.<=731.*.25) {
            float dx=float((i-center)/radius);
            float t=1-dx*dx-dy*dy;
            if(t<=0) continue;
            int k=int(opacity*t*t*57);
            old[i]=dim(old[i],256-k)+dim(0xddc7ae,k);
        }
        check(dst==old,"changed smoke pixel");
    }
#endif
}

void restingOrder() {
    // Coplanar instances with distinct paint. A resting piece behind a
    // moving one in drawing order must never win the tie by going first.
    using Finish=lab::mill::Material;
    auto panel=[](Finish material) {
        auto s=std::make_shared<lab::mill::Skin>();
        s->panels.push_back({{-20,36,1},40,50,4,material,false});
        return s;
    };
    auto brick=panel(Finish::Brick),copper=panel(Finish::Copper);
    Frame frame;
    frame.parts={{7,brick,{},false},{8,copper,{},true}};
    constexpr int w=487,h=269;
    std::vector<Color> x(w*h),first(w*h),second(w*h);
    Renderer cached(w,h,3);
    auto alone=[&](Instance p,std::vector<Color>& dest) {
        Frame f;
        f.parts.push_back(p);
        Renderer(w,h,1).draw(f,{},dest);
    };
    alone(frame.parts[0],first);
    alone(frame.parts[1],second);
    check(first!=second,"tie control was invisible");
    auto compare=[&](const auto& expected) {
        cached.draw(frame,{},x);
        check(x==expected,"resting piece changed draw order");
    };
    compare(first);
    compare(first);
    frame.parts[0].sleeping=true;
    compare(first);
    std::swap(frame.parts[0],frame.parts[1]);
    compare(second);
    frame.parts[0].sleeping=false;
    compare(second);
    // Share a skin at a new pose. Moving or deleting a sleeper must
    // retire its old screen coverage and projected shadows as well.
    frame.parts[0].sleeping=true;
    frame.parts[0].skin=brick;
    for(double offset:{-5.,4.,0.}) {
        frame.parts[0].pose.position.x=offset;
        Renderer(w,h,1).draw(frame,{},second);
        compare(second);
    }
    frame.parts.erase(frame.parts.begin());
    compare(first);
}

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

void movingNeighbors() {
    using namespace lab::mill::detail;
    using Tree=RunTree<lab::publish::Proxy>;
    unsigned seed=74;
    auto random=[&] {return 2*variation(seed++)-1;};
    auto point=[&] {return Vec3{random(),random(),random()};};
    Tree a,b;
    for(auto t:{&a,&b}) {
        for(int i=0;i<53;++i) t->local.push_back({point(),abs(point())*.3});
        t->seal();
    }
    Neighborhood list;
    int reused=0,hits=0;
    for(int k=0;k<500;++k) {
        // Large common translation, small relative translation, two
        // independent rotations, and abrupt changes to the search margin.
        Vec3 base=point()*400;
        double t=k*.0009;
        RunMotion x{base,axisAngle({1,5,6},t),3};
        RunMotion y{base+Vec3{t,t,0},axisAngle({1,-5,-2},t),3};
        a.transform({x.center,x.orientation});
        b.transform({y.center,y.orientation});
        double margin=k%13?.002:.15;
        std::vector<std::pair<int,int>> fresh,observed;
        a.pairs(b,margin,[&](int i,int j){fresh.emplace_back(i,j);});
        reused+=list.query(a,b,x,y,margin,[&](int i,int j){observed.emplace_back(i,j);});
        check(fresh==observed,"stale or reordered moving run list");
        hits+=int(fresh.size());
    }
    check(reused>300 && hits>10000,"insufficient rotating list coverage");

    // After merging key 2, the old scratch slot contains retired key 6.
    // It must never supply the neighborhood for the new key 6.
    struct Pair {int id;std::uint64_t key() const {return id;}};
    Neighborhoods q;
    Tree at,away;
    at.local.push_back({{0,0,0},{.1,.1,.1}});
    away.local.push_back({{2,0,0},{.1,.1,.1}});
    for(auto t:{&at,&away}) {t->seal();t->transform({});}
    auto probe=[&](int slot,const Tree& other,int expected,bool reuse) {
        int found=0;
        RunMotion motion{{},{},3};
        bool used=q[slot].query(at,other,motion,motion,.002,[&](int i,int j) {
            check(!i && !j,"wrong leaf");
            ++found;
        });
        check(found==expected && used==reuse,"retired neighborhood reused");
    };
    q.begin(std::vector<Pair>{{2},{6}});
    probe(0,at,1,false);
    probe(1,away,0,false);
    q.begin(std::vector<Pair>{{2}});
    probe(0,at,1,true);
    q.begin(std::vector<Pair>{{1},{2},{6}});
    probe(1,at,1,true);
    probe(2,at,1,false);
    q.clear();
    q.begin(std::vector<Pair>{{1},{2},{6}});
    probe(1,away,0,false);
    // Refit at the same pose and cardinality. A new stationary shape
    // must invalidate even an empty saved list under the same key.
    q.clear();
    q.begin(std::vector<Pair>{{1},{2},{6}});
    probe(1,at,1,false);
    q.begin(std::vector<Pair>{{2}});
    probe(0,at,1,true);

    // An empty exact result is not an empty swept neighborhood.
    // Enter contact before exhausting the conservative travel bound.
    Tree near;
    near.local=at.local;
    near.seal();
    Neighborhood sweep;
    auto approach=[&](double x,bool reused,int expected) {
        RunMotion fixed{{},{},1},moving{{x,0,0},{},1};
        near.transform({moving.center,{}});
        int found=0;
        bool used=sweep.query(at,near,fixed,moving,.002,[&](int,int){++found;});
        check(used==reused && found==expected,"motion lost a newly touching pair");
    };
    approach(.256,false,0);
    approach(.201,true,1);
    approach(.25,true,0);
    approach(-.201,false,1);
}

void separatingFeatures() {
    // Compare the shared-rotation cache with the original one-run path,
    // including parallel edges, shallow tilt and edge-on-edge cases.
    namespace sat=lab::collapse::collision;
    lab::mill::detail::Features axes;
    lab::mill::detail::ScalarFeatures scalar;
    auto tested=[&](const sat::Shape& a,const sat::Shape& b,double margin,sat::Feature& feature) {
        sat::Feature original{};
        bool hit=axes.closest(a,b,margin,feature);
        check(hit==scalar.closest(a,b,margin,original),"run separation mismatch");
        auto same=[](double a,double b) {
            return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
        };
        if(hit) check(feature.axis==original.axis && same(feature.gap,original.gap) &&
                      same(feature.normal.x,original.normal.x) && same(feature.normal.y,original.normal.y) &&
                      same(feature.normal.z,original.normal.z),"run axis or signed distance mismatch");
        check(lab::mill::detail::runOverlap(a.bounds,b.bounds,margin)==
              a.bounds.expanded(margin).overlaps(b.bounds),"run expansion changed rounding");
        return hit;
    };
    // Reuse these axes through exact contact, the neighboring doubles
    // on both sides and the face preference threshold. Parallel edges
    // also leave unused lanes in the final group of projections.
    for(int k=0;k<3;++k) for(double sign:{-1.,1.}) for(double margin:{0.,.125}) {
        double contact=1+margin;
        auto a=sat::transform({{},{.5,.5,.5}},{},{});
        for(double x:{std::nextafter(contact,0.),contact,std::nextafter(contact,2.)}) {
            Vec3 p{};
            p[k]=x*sign;
            auto b=sat::transform({{},{.5,.5,.5}},p,{});
            sat::Feature result;
            check(tested(a,b,margin,result)==(x<=contact),"run contact boundary");
            if(x==contact) check(result.axis==k && result.gap==margin,"padding selected as witness");
        }
    }
    for(double y:{std::nextafter(1.+1.e-8,0.),1.+1.e-8,std::nextafter(1.+1.e-8,2.)}) {
        auto a=sat::transform({{},{.5,.5,.5}},{},{});
        auto b=sat::transform({{},{.5,.5,.5}},{1,y,0},{});
        sat::Feature result;
        check(tested(a,b,.1,result) && result.axis==int(y-1>1.e-8),"face preference threshold");
    }
    unsigned seed=74;
    auto random=[&] {return 2*variation(seed++)-1;};
    auto v=[&] {return Vec3{random(),random(),random()};};
    int hits=0,edges=0;
    for(int pair=0;pair<64;++pair) {
        Quat q=normalized(Quat{1,random(),random(),random()});
        Quat r=pair==0?q:pair==1?normalized(Quat{1,1.e-7,0,0}*q):
            normalized(Quat{1,random(),random(),random()});
        axes.reset();
        scalar.reset();
        for(int run=0;run<200;++run) {
            auto size=[&]{return abs(v())*.4+Vec3{.05,.05,.05};};
            auto a=sat::transform({{},size()},{},q);
            auto b=sat::transform({{},size()},v()*.95,r);
            constexpr double margin=.055;
            sat::Patch reference{},cached{};
            sat::Hints hints{};
            sat::discover(reference,{&a,1},{&b,1},margin,hints);
            sat::Feature feature{};
            if(tested(a,b,margin,feature) && a.bounds.expanded(margin).overlaps(b.bounds)) {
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

void contactFootprint() {
    namespace sat=lab::collapse::collision;
    lab::mill::detail::Footprint scalar,active;
    constexpr double border=.002;
    sat::Patch a{},b{};
    auto same=[](double x,double y) {
        return std::bit_cast<std::uint64_t>(x)==std::bit_cast<std::uint64_t>(y);
    };
    auto compare=[&](const std::vector<sat::Hit>& points) {
        scalar.clear();
        active.clear();
        for(auto h:points) {scalar.add(h);active.add(h);}
        scalar.scalar(a,border);
        active.reduce(b,border);
        check(a.count==b.count && b.count<=8,"contact footprint count");
        for(int i=0;i<b.count;++i) {
            check(same(a.hits[i].gap,b.hits[i].gap),"contact footprint gap");
            for(int j=0;j<3;++j)
                check(same(a.hits[i].point[j],b.hits[i].point[j]) &&
                      same(a.hits[i].normal[j],b.hits[i].normal[j]),"contact footprint order");
        }
    };
    // Lane three has the earlier witness. Lane zero has the same
    // score in a later group. No duplicate can consume another slot.
    std::vector<sat::Hit> points(13,sat::Hit{{},{0,1,0},-.1});
    points[3].point.x=-1;
    points[4].point.x=1;
    compare(points);
    check(b.count==3 && b.hits[1].point.x==-1 && b.hits[2].point.x==1,"contact tie order");
    points[12].normal={0,-1,0};
    compare(points);
    check(b.count==4 && b.hits[1].normal.y==-1,"unrepresented contact normal");
    points.assign(131,sat::Hit{{},{0,1,0},-0.});
    compare(points);
    check(b.count==1 && std::signbit(b.hits[0].gap),"coincident contacts");

    std::uint32_t state=13371337;
    auto draw=[&](){state=state*1664525u+1013904223u;return state>>8;};
    for(int trial=0;trial<1536;++trial) {
        points.clear();
        const int n=trial<260?trial:int(draw()%97);
        for(int j=0;j<n;++j) {
            if(j && draw()%5==0) {points.push_back(points[draw()%j]);continue;}
            Vec3 p{};
            for(int k=0;k<3;++k) p[k]=double(int(draw()%11)-5)*(trial%3?.125:.00001);
            double q=std::nextafter(.94,draw()%2?0.:1.);
            if(j%3==0) q=.94;
            Vec3 normal{q,0,std::sqrt(1-q*q)};
            if(j%4) {normal={}; normal[draw()%3]=draw()%2?1.:-1.;}
            double gap[]={-.125,-0.,0.,border,std::nextafter(border,1.),.1};
            points.push_back({p,normal,gap[draw()%6]});
        }
        compare(points);
    }
}

void debrisGrid() {
    // Exercise both signs of a rounded rest corner and all four cell
    // offsets in a coarse block. Start fresh for IDs that share a bit.
    for(int id:{0,1,63,64}) for(int i=0;i<12;++i) {
        IVec3 lo{-sx/2+1+i,i,-sz/2+1+i};
        IVec3 hi=lo+IVec3{1+i%5,2+i%6,3+i%3};
        if(i%3==0) hi.x=sx/2-1;
        if(i%3==1) hi.y=sy-2;
        if(i%3==2) hi.z=sz/2-1;
        std::vector<Cell> cells;
        for(int y=lo.y;y<hi.y;++y) for(int z=lo.z;z<hi.z;++z)
            for(int x=lo.x;x<hi.x;++x) cells.push_back(key(x,y,z));
        Vec3 a=corner(lo),b=corner(hi);
        lab::mill::Box box{(a+b)*.5,(b-a)*.5};
        auto source=std::make_unique<lab::mill::detail::GrainGrid>();
        auto shape=std::make_unique<lab::mill::detail::GrainGrid>();
        source->include(id,cells);
        shape->include(id,std::span(&box,1));
        check(*source==*shape,"debris grid boundary");
        for(Cell c:cells) {
            auto p=index(c);
            check(shape->possible(id,p),"occupied cell rejected by debris grid");
            for(int delta:adj)
                check(shape->possible(id,index(c+delta)),"adjacent debris probe rejected");
        }
    }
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
    // Start fresh so bits retained from a previous release cannot hide
    // a missing cell in this revision.
    auto runs=std::make_unique<lab::mill::detail::GrainGrid>();
    auto cells=std::make_unique<lab::mill::detail::GrainGrid>();
    std::vector<unsigned char> faces(capacity);
    auto owner=world.owners();
    int total=0;
    for(auto& part:frame.parts) {
        auto& skin=*part.skin;
        runs->include(part.id,skin.solids);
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
        cells->include(owner[c],std::span(&c,1));
        int expected=64;
        for(int n=0;n<6;++n) if(owner[c]!=owner[c+adj[n]]) expected|=1<<n;
        check(faces[c]==expected,"incomplete skin or collider");
        --total;
    }
    check(!total,"volume totals");
    check(*runs==*cells,"short debris probe coverage differs from material owners");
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
    Step cut;
    {
        Pipeline direct(player);
        auto request=std::chrono::steady_clock::now();
        direct.begin(1,front.brush(1.2));
        std::chrono::steady_clock::time_point posted;
        cut=direct.finish(&posted);
        check(request<=posted && posted<=std::chrono::steady_clock::now(),"late direct publication");
        f=direct.frame();
    }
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
        cold.draw(f,ui.camera,x);
        auto result=b.draw(f,ui.camera,y);
        check(!result.prepared,"stale fragment layer accepted");
        check(x==y,"stale depth, shadow or color after cache reuse");
    };
    compare();
    auto saved=f;
    // Reject a draft after projection or private shadows. No pixel may reach the
    // caller and the next draw must rebuild the affected cached bands.
    auto reject=[&](bool early) {
        bool refused=false,queried=false;
        std::fill(y.begin(),y.end(),0xf037ae47u);
        try {
            b.draw(f,ui.camera,y,[]{throw std::logic_error("index failed");},
                   [&]{queried=true;return early;});
        } catch(const std::logic_error& error) {
            refused=std::string_view(error.what())=="index failed";
        }
        check(queried && refused && std::all_of(y.begin(),y.end(),[](Color c){return c==0xf037ae47u;}),
              "destination changed before the collision index committed");
        compare();
    };
    f.parts.erase(f.parts.begin()+f.parts.size()/2);
    reject(false);
    f.parts.erase(f.parts.begin());
    reject(true);
    f=saved;
    compare();
    // With no surviving tile to mark a dirty band, old shadows must
    // still disappear. Reject after preparing the fragment layer too.
    b.prepare(f.chips,ui.camera);
    f.parts.clear();
    reject(true);
    f=saved;
    compare();
    // Keep the early layer private until the frame is complete. A
    // different key, camera, count or order must force a fresh draw.
    b.prepare(f.chips,ui.camera);
    auto valid=b.draw(f,ui.camera,y);
    check(x==y && valid.prepared && valid.layer,"early fragment layer changed depth order");
    b.prepare(f.chips,ui.camera,[]{return false;});
    auto projected=b.draw(f,ui.camera,y);
    check(x==y && projected.prepared && !projected.layer,"early projection changed depth order");
    b.prepare(f.chips,ui.camera);
    f.chips.front().position.y+=2;
    compare();
    b.prepare(f.chips,ui.camera);
    f.chips.front().seed^=7;
    compare();
    b.prepare(f.chips,ui.camera);
    f.chips.pop_back();
    compare();
    f=saved;
    b.prepare(f.chips,ui.camera);
    std::reverse(f.chips.begin(),f.chips.end());
    compare();
    f=saved;
    b.prepare(f.chips,ui.camera);
    ui.orbit(-59,23);
    compare();
    ui.home();
    compare();
    // Same camera, no new skin allocations. Remove a tile, move
    // another across bands, then restore the previous view verbatim.
    check(f.parts.size()>2,"missing standing render tiles");
    f.parts.erase(f.parts.begin()+f.parts.size()/2);
    compare();
    f.parts.erase(f.parts.begin());
    std::reverse(f.parts.begin(),f.parts.end());
    compare();
    f=saved;
    compare();
    for(int i=int(f.parts.size())-1;i>=0;--i)
        if(i%5==1) f.parts.erase(f.parts.begin()+i);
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

#ifndef __EMSCRIPTEN__
void prepareControls(const Site& site) {
    using namespace lab::mill;
    // Compress the input times to exercise both a standing release and
    // the impact of a moving piece without hard-coding either decision.
    auto tape=demonstration();
    for(size_t i=0;i<tape.size();++i) tape[i].tick=15+8*i;
    enum Trial { Ordinary, CutStanding, CutMoving, Member, Source, Split };
    for(auto test:{Ordinary,CutStanding,CutMoving,Member,Source,Split}) {
        lab::mill::Engine fast(site,{.workers=2});
        lab::mill::World cold(site,{.workers=2,.prepareReleases=false});
        size_t next=0;
        bool standing=false,done=false;
        for(int i=0;i<240 && !done;++i) {
            Edit edit{};
            if(next<tape.size() && tape[next].tick==fast.tick) edit=tape[next++].edit;
            auto& plan=fast.plan;
            bool proposed=!plan.members.empty(),intervene=false,stale=false;
            int prepared=fast.stats.prepared_cells;
            if(proposed) {
                bool moving=plan.parent>0;
                check(!moving || standing,"missing standing proposal");
                standing=true;
                check(!edit.radius && prepared>0,"overlapping test input");
                intervene=(test==CutStanding && !moving) || (test==CutMoving && moving);
                stale=test==Member;
                if(intervene) {
                    // Target a real source voxel in the proposed member
                    // using its current pose, before the predicted split.
                    auto& cells=plan.members.front().cells;
                    auto point=center(cells[cells.size()/2]);
                    if(moving) point=fast.bodies[plan.parent].pose().apply(point);
                    edit={point,{},.41};
                }
                if(stale)
                    for(auto& p:plan.members) std::swap(p.cells[0],p.cells[1]);
                if(test==Source || test==Split) {
                    // Exercise each grouping guard separately. Poison the
                    // proposed partition so consuming it would lose mass.
                    // A matching product can still pass its own check
                    // after an independent regroup of the same cells.
                    plan.groups.clear();
                    if(test==Source) std::swap(plan.source.front(),plan.source.back());
                    else if(moving) plan.axis=-plan.axis;
                    else {
                        check(plan.crushed.size()>1,"no seam to perturb");
                        std::swap(plan.crushed.front(),plan.crushed.back());
                    }
                }
                done=intervene || moving;
            }
            auto actual=fast.step(edit);
            auto ordinary=cold.step(edit);
            check(actual.transfers==ordinary.transfers && fast.hash()==cold.hash() &&
                  fast.stock==cold.inventory(),"prepared release changed physics or inventory");
            check(!ordinary.prepared_cells && !ordinary.reused_cells,"control reused preparation");
            check(actual.reused_cells==(proposed && !intervene && !stale?prepared:0),
                  "incorrect prepared member acceptance");
            if(!proposed) continue;
            check(!intervene || actual.removed>0,"intervention missed actual material");
            Frame frame;
            fast.capture(frame);
            // Use the independent ordinary world's claims as the oracle
            // for every run, exposed face, scar, material and chip.
            auditSkin(site,cold,frame);
        }
        check(done,"did not exercise a release");
    }
    std::cout<<"PASS standing and moving preparation, intervening cuts and stale member rejection\n";
}
#endif

// Brittle glass (Settings::brittleGlass). The oracle pane is an
// independent six-neighbour walk over Site glass, not the engine's.
std::vector<Cell> paneOf(const Site& s,Cell seed) {
    std::vector<Cell> pane{seed};
    std::vector<unsigned char> seen(lab::mill::capacity,0);
    seen[seed]=1;
    for(std::size_t i=0;i<pane.size();++i) for(int d:lab::mill::adj) {
        Cell n=pane[i]+d;
        if(seen[n] || s[n].material!=lab::mill::Material::Glass) continue;
        seen[n]=1;
        pane.push_back(n);
    }
    return pane;
}

void glassControls(const Site& s) {
    using lab::mill::capacity;using lab::mill::center;
    int glass=0,panes=0,checked=0;
    std::vector<unsigned char> visited(capacity,0);
    for(Cell c:s.cells) glass+=s[c].material==lab::mill::Material::Glass;
    check(glass>1000,"asset has glass");
    for(Cell seed:s.cells) {
        if(s[seed].material!=lab::mill::Material::Glass || visited[seed]) continue;
        auto pane=paneOf(s,seed);
        for(Cell c:pane) visited[c]=1;
        ++panes;
        // Cut the cell nearest the middle of every seventh pane.
        if(panes%7!=1) continue;
        Vec3 mid{};
        for(Cell c:pane) mid+=center(c);
        mid=mid/double(pane.size());
        Cell target=pane.front();
        for(Cell c:pane) if(lengthSquared(center(c)-mid)<lengthSquared(center(target)-mid)) target=c;
        Edit brush{center(target),{0,0,1},.08};
        lab::mill::World off(s,{.workers=1}),on(s,{.workers=1,.brittleGlass=true});
        auto mo=off.step(brush),mn=on.step(brush);
        std::vector<unsigned char> inPane(capacity,0);
        int standingOff=0;
        for(Cell c:pane) {
            inPane[c]=1;
            standingOff+=off.owners()[c]==0;
        }
        check(standingOff>0,"control: the default rule leaves part of a cut pane standing");
        for(Cell c:pane) check(on.owners()[c]<0,"brittle pane fails as a whole");
        for(Cell c:s.cells)
            check((on.owners()[c]<0)==(off.owners()[c]<0 || inPane[c]),"brittle glass changes only the struck pane");
        check(mn.shattered==standingOff && mn.removed==mo.removed+standingOff && !mo.shattered,"shattered count");
        // Shards: glass only, at most two cells across.
        std::vector<int> cells(on.contributions().size()),glassy(cells.size());
        std::vector<std::vector<Cell>> members;
        for(auto [cell,chip]:on.contributions()) {
            if(std::size_t(chip)>=members.size()) members.resize(std::size_t(chip)+1);
            members[std::size_t(chip)].push_back(cell);
        }
        int shards=0;
        for(auto& m:members) {
            int g=0;
            for(Cell c:m) g+=s[c].material==lab::mill::Material::Glass;
            if(!g) continue;
            ++shards;
            check(g==int(m.size()) && m.size()<=8,"glass shards are glass only and two cells across");
        }
        check(shards*8>=int(pane.size()),"pane broke into shards");
        Frame f;
        on.capture(f);
        check(f.inventory[std::size_t(lab::mill::Material::Glass)].total()==glass,"glass inventory conserved");
        // Replay and worker invariance over the following second.
        lab::mill::World again(s,{.workers=1,.brittleGlass=true}),wide(s,{.workers=2,.brittleGlass=true});
        again.step(brush);wide.step(brush);
        for(int i=0;i<60;++i) {on.step();again.step();wide.step();}
        check(on.hash()==again.hash() && on.hash()==wide.hash(),"brittle glass replay and workers");
        ++checked;
    }
    check(checked>=4,"too few panes checked");
    // Standing panes struck by debris. The rigid solver records the
    // contact centre; inject one directly and compare with the oracle:
    // every pane with a glass cell within 0.5 m of it, and nothing else.
    int struck=0;
    for(Cell seed:s.cells) {
        if(s[seed].material!=lab::mill::Material::Glass || (++struck)%401!=1) continue;
        Vec3 point=center(seed)+Vec3{.03,-.02,.04};
        std::vector<unsigned char> expected(capacity,0);
        for(Cell c:s.cells)
            if(s[c].material==lab::mill::Material::Glass && !expected[c] && lengthSquared(center(c)-point)<=.25)
                for(Cell p:paneOf(s,c)) expected[p]=1;
        for(bool brittle:{false,true}) {
            lab::mill::Engine e(s,{.workers=1,.brittleGlass=brittle});
            e.glassHits.push_back(point);
            auto m=e.step({});
            int count=0;
            for(Cell c:s.cells) {
                count+=expected[c];
                check((e.owner[c]<0)==(brittle && expected[c]),"debris strike shatters exactly the nearby panes");
            }
            check(m.shattered==(brittle?count:0) && e.glassHits.empty(),"debris strike count");
            if(brittle) for(auto [cell,chip]:e.contributions) {
                auto& g=e.aggregate->grains[std::size_t(chip)];
                check(g.origin==lab::mill::Origin::Impact && g.parent==0 &&
                      g.chip.material==lab::mill::Material::Glass,"debris strike shards");
            }
        }
    }
    std::cout<<"PASS brittle glass: "<<checked<<" of "<<panes<<" panes cut; whole-pane failure, unchanged surroundings, "
               "glass-only shards, inventory, replay and workers; "<<(struck+400)/401<<" debris strikes on standing panes\n";
}

void longTake(const Site& s,bool audit,unsigned workers,std::vector<std::uint64_t>& hashes,bool glass=false) {
    Player p(s,workers,true,glass);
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
    std::optional<Renderer> staged;
    constexpr int renderWidth=813,renderHeight=467;
    std::vector<Color> reference,combined;
    if(workers>1) {
        pipe.emplace(p);
        staged.emplace(renderWidth,renderHeight,workers);
        reference.resize(renderWidth*renderHeight);
        combined.resize(reference.size());
    }
    for(int i=0;i<2700;++i) {
        Step result;
        if(pipe) {
            auto request=std::chrono::steady_clock::now();
            pipe->begin(1,{},true);
            auto early=pipe->fragments();
            const Frame& visible=pipe->surfaces();
            if(!early.empty())
                check(early.data()==visible.chips.data() && early.size()==visible.chips.size(),
                      "fragment buffer changed before the material commit");
            check(visible.tick==std::uint64_t(i+1) && visible.poseTick==std::uint64_t(i),
                  "incorrect published step");
            if(visible.revision!=revision) {
                Camera camera;
                if(i%5==0) camera.yaw+=1.75*std::sin(.1*i);
                staged->prepare(visible.chips,camera,[i]{return i%2==0;});
                bool committed=false;
                auto draw=staged->draw(visible,camera,combined,[&] {
                    committed=&pipe->published()==&visible;
                },[&] {return i%3==0 || pipe->awaitingIndex();});
                check(committed,"draft painted without collision commit");
                Renderer cold(renderWidth,renderHeight,1);
                cold.draw(visible,camera,reference);
                check(draw.prepared==!visible.chips.empty() && draw.layer==(draw.prepared && i%2==0)
                          && combined==reference,
                      "staged release differs from fresh rendering");
            }
            check(&pipe->published()==&visible,"snapshot replaced before commit");
            auto seen=std::chrono::steady_clock::now();
            std::chrono::steady_clock::time_point posted;
            result=pipe->finish(&posted);
            check(request<=posted && posted<=seen,"staged publication outside request");
            auto& m=result.metrics;
            if(visible.revision!=revision)
                check(m.surfaces_ms>0 && m.surfaces_ms+m.tree_ms<=m.ready_ms+1.e-6,
                      "invalid surface handoff order");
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
    if(glass) {
        // The demonstration's collapse thresholds were authored for the
        // default rule. With brittle glass this exact take stops short
        // (docs/research/mill-glass.md); report it rather than assert it.
        bool collapse=f.loose>10 && f.retained>.12 && f.retained<.7 && f.drop>.25;
        const auto& g=f.inventory[std::size_t(lab::mill::Material::Glass)];
        int standing=0;
        for(auto [cell,chip]:world.contributions())
            if(s[cell].material==lab::mill::Material::Glass && world.fragment(std::size_t(chip)).origin==lab::mill::Origin::Impact &&
               world.fragment(std::size_t(chip)).parent==0) ++standing;
        std::cout<<"brittle glass: demonstration collapse check "<<(collapse?"met":"NOT met")
                 <<" (drop "<<f.drop<<"); glass fixed "<<g.fixed<<" riding "<<g.rigid<<" cut "<<g.chips[0]
                 <<" impact "<<g.chips[2]<<" (standing "<<standing<<") island "<<g.chips[3]<<'\n';
        check(g.total()==int(std::count_if(s.cells.begin(),s.cells.end(),
              [&](Cell c){return s[c].material==lab::mill::Material::Glass;})),"glass inventory conserved");
        check(g.chips[2]>0,"no pane shattered on impact");
    } else check(f.loose>10 && f.retained>.12 && f.retained<.7 && f.drop>.25,"missing collapse");
    check(hits>0 && fractures>0,"no secondary fracture / rubble interaction");
    check(!f.awake,"rigid bodies still awake at end");
    check(chips>0 && chips<=2640,"secondary debris did not settle and stay still for a second");
    check(travel<=.2 && penetration<=.025 && r.max()<=.025,"motion or overlap");
}
} // namespace

int main(int argc,char** argv) {
    try {
        fractureOrder();
        patchOrder();
        layers();
        restingOrder();
        candidateOrder();
        movingNeighbors();
        separatingFeatures();
        contactFootprint();
        debrisGrid();
        Site site;
        debrisSupports(site,1,3);
        debrisSupports(site,1,673);
#ifndef __EMSCRIPTEN__
        debrisSupports(site,2,511);
        debrisSupports(site,2,512);
        debrisSupports(site,4,673);
#endif
        controls(site);
        glassControls(site);
        if(argc>1) {
#ifndef __EMSCRIPTEN__
            prepareControls(site);
            if(std::string_view(argv[1])=="--prepare") return 0;
#endif
            std::vector<std::uint64_t> hashes;
            longTake(site,true,1,hashes);
            if(std::string_view(argv[1])=="--full") longTake(site,false,4,hashes);
            std::vector<std::uint64_t> glassHashes;
            longTake(site,true,1,glassHashes,true);
            if(std::string_view(argv[1])=="--full") longTake(site,false,4,glassHashes,true);
        }
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
