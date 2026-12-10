#include "voxics/collision.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
constexpr double margin=.005;
constexpr double pi=3.14159265358979323846;
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
bool same(const Contact& a,const Contact& b) {
    return a.feature_id==b.feature_id && a.kind==b.kind && a.local_a==b.local_a
        && a.local_b==b.local_b && a.normal==b.normal && a.separation==b.separation;
}
bool contains(const ContactManifold& m,const Contact& c) {
    for(unsigned i=0;i<m.count;++i)if(same(m.contacts[i],c))return true;
    return false;
}
bool same(const ContactManifold& a,const ContactManifold& b) {
    if(a.count!=b.count)return false;
    for(unsigned i=0;i<a.count;++i)if(!same(a.contacts[i],b.contacts[i]))return false;
    return true;
}
Contact row(std::uint64_t id,Vec3 point,Vec3 normal,double separation) {
    Contact c;c.feature_id=id;c.local_a=point;c.local_b=point-normal*separation;
    c.normal=normal;c.separation=separation;return c;
}
struct Reduction {ContactManifold manifold;NarrowphaseStats stats;};
Reduction reduce(const std::vector<Contact>& raw,const ManifoldHistory* history=nullptr) {
    Reduction r;r.manifold=reduceContacts(raw,{},r.stats,margin,history);return r;
}
ManifoldHistory history(const ContactManifold& previous) {return {previous,margin};}
ManifoldHistory history(std::initializer_list<Contact> previous) {
    ManifoldHistory h;h.match_distance_m=margin;
    for(const auto& c:previous)h.previous.contacts[h.previous.count++]=c;
    return h;
}
std::vector<Contact> beveledSquare(unsigned deepest,double scale=1) {
    constexpr std::array<Vec3,8> points{{{0,0,.02},{.02,0,0},{.48,0,0},{.5,0,.02},
        {.5,0,.48},{.48,0,.5},{.02,0,.5},{0,0,.48}}};
    std::vector<Contact> raw;
    for(unsigned i=0;i<points.size();++i)
        raw.push_back(row(10+i,points[i]*scale,{0,1,0},-.002-(i==deepest?1e-8:0)));
    return raw;
}
bool correspondence(const Contact& current,const Contact& old,double radius) {
    return current.kind==old.kind && current.separation<=margin && dot(current.normal,old.normal)>.98
        && length(current.local_a-old.local_a)<=radius && length(current.local_b-old.local_b)<=radius;
}
unsigned maximumCorrespondence(const ContactManifold& current,const ManifoldHistory& h) {
    // Independent small bipartite search, not the production greedy edge order.
    const auto match=[&](auto&& self,unsigned i,unsigned used)->unsigned {
        if(i==current.count)return 0;
        unsigned best=self(self,i+1,used);
        for(unsigned j=0;j<h.previous.count;++j)
            if(!(used&(1U<<j)) && correspondence(current.contacts[i],h.previous.contacts[j],h.match_distance_m))
                best=std::max(best,1+self(self,i+1,used|(1U<<j)));
        return best;
    };
    return match(match,0,0);
}
struct Point {double x{},z{};bool operator==(const Point&)const=default;};
double turn(Point a,Point b,Point c) {return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);}
double squared(Point a,Point b) {return (a.x-b.x)*(a.x-b.x)+(a.z-b.z)*(a.z-b.z);}
struct Footprint {double area{},perimeter{};std::size_t vertices{};};
Footprint footprint(const ContactManifold& m) {
    // Independent gift-wrapping in the fixture's x/z plane. The production
    // reducer uses a different hull algorithm and a bucket projection.
    std::vector<Point> points;
    for(unsigned i=0;i<m.count;++i) {
        const auto p=m.contacts[i].local_a;
        if(std::find(points.begin(),points.end(),Point{p.x,p.z})==points.end())points.push_back({p.x,p.z});
    }
    if(points.size()<2)return {0,0,points.size()};
    const auto start=static_cast<std::size_t>(std::min_element(points.begin(),points.end(),[](Point a,Point b) {
        return a.x!=b.x?a.x<b.x:a.z<b.z;
    })-points.begin());
    std::vector<Point> hull;std::size_t at=start;
    do {
        hull.push_back(points[at]);std::size_t next=(at+1)%points.size();
        for(std::size_t j=0;j<points.size();++j)if(j!=at) {
            const double orientation=turn(points[at],points[next],points[j]);
            if(orientation<0 || (orientation==0 && squared(points[at],points[j])>squared(points[at],points[next])))next=j;
        }
        at=next;require(hull.size()<=points.size(),"independent footprint did not close");
    }while(at!=start);
    Footprint out;out.vertices=hull.size();
    for(std::size_t i=0;i<hull.size();++i) {
        const auto a=hull[i],b=hull[(i+1)%hull.size()];
        out.area+=a.x*b.z-a.z*b.x;out.perimeter+=std::sqrt(squared(a,b));
    }
    out.area=std::abs(out.area)*.5;return out;
}
std::array<unsigned,3> categories(const ContactManifold& m) {
    std::array<unsigned,3> counts{};
    for(unsigned i=0;i<m.count;++i)++counts[m.contacts[i].separation<0?0:m.contacts[i].separation<=margin?1:2];
    return counts;
}
void freshOnly(const ContactManifold& m,const std::vector<Contact>& raw) {
    require(m.count<=8,"persistent manifold exceeds pair cap");
    for(unsigned i=0;i<m.count;++i)
        require(std::any_of(raw.begin(),raw.end(),[&](const Contact& c){return same(c,m.contacts[i]);}),
            "cached or invented geometry became a response row");
}
void boundedArea(const Reduction& result,const ContactManifold& reference,const ManifoldHistory& h) {
    const auto ref=footprint(reference),actual=footprint(result.manifold);
    const double budget=ref.perimeter*h.match_distance_m+pi*h.match_distance_m*h.match_distance_m;
    const double loss=std::max(0.,ref.area-actual.area);
    require(loss<=budget+1e-13,"independent projected-area loss exceeds the declared bound");
    require(std::isfinite(result.stats.max_manifold_history_area_loss_ratio)
        && result.stats.max_manifold_history_area_loss_ratio<=1+64*std::numeric_limits<double>::epsilon(),
        "reported accepted area-loss ratio exceeds one");
    if(result.stats.manifold_history_replacements) {
        require(std::abs(loss-result.stats.max_manifold_history_area_loss_m2)<1e-13,
            "reported area loss differs from independent geometry");
        require(std::abs(budget-result.stats.max_manifold_history_area_budget_m2)<1e-13,
            "reported area budget differs from independent perimeter");
        require(std::abs(loss/budget-result.stats.max_manifold_history_area_loss_ratio)<1e-12,
            "reported loss/budget ratio differs from independent geometry");
    }
}
void depthFlipRetainsSupport() {
    const auto previous_raw=beveledSquare(0),raw=beveledSquare(1);
    const auto previous=reduce(previous_raw),reference=reduce(raw);
    const auto h=history(previous.manifold);
    const auto coherent=reduce(raw,&h);
    require(previous.manifold.count==4 && reference.manifold.count==4 && coherent.manifold.count==4,
        "beveled support fixture did not exercise the four-row cluster");
    require(contains(coherent.manifold,raw[1]),"persistence discarded the new true deepest point");
    require(categories(coherent.manifold)==categories(reference.manifold),"persistence changed priority-class allocation");
    const unsigned old_reuse=maximumCorrespondence(reference.manifold,h);
    const unsigned retained=maximumCorrespondence(coherent.manifold,h);
    require(retained>=3 && retained>old_reuse && coherent.stats.manifold_history_replacements>0,
        "tiny deepest crossover still needlessly replaces the support geometry");
    require(coherent.stats.manifold_history_retained_rows==retained
        && coherent.stats.manifold_history_matched_hints<=h.previous.count,
        "history diagnostics inflate one-to-one correspondence");
    require(coherent.stats.manifold_history_subsets>0 && coherent.stats.manifold_history_workspace_peak_bytes>0,
        "history selection work/storage is unreported");
    freshOnly(coherent.manifold,raw);boundedArea(coherent,reference.manifold,h);

    // Deliberately perturb ONLY old data inside its matching domain. A hint is
    // neither a response point nor its old normal/identity/depth.
    auto shifted=h;
    for(unsigned i=0;i<shifted.previous.count;++i) {
        auto& old=shifted.previous.contacts[i];old.local_a.x+=.004;old.local_b.x+=.004;
        old.normal=normalized(Vec3{0,1,.01});old.feature_id+=10000;old.separation=-123;
    }
    const auto fresh=reduce(raw,&shifted);
    require(maximumCorrespondence(fresh.manifold,shifted)>=3,"guarded alias hints were not usable");
    freshOnly(fresh.manifold,raw);boundedArea(fresh,reference.manifold,shifted);

    for(unsigned raw_shift=0;raw_shift<8;++raw_shift)for(unsigned old_shift=0;old_shift<4;++old_shift) {
        auto shuffled=raw;auto permuted=h;
        std::rotate(shuffled.begin(),shuffled.begin()+raw_shift,shuffled.end());
        std::rotate(permuted.previous.contacts.begin(),permuted.previous.contacts.begin()+old_shift,
            permuted.previous.contacts.begin()+permuted.previous.count);
        require(same(reduce(shuffled,&permuted).manifold,coherent.manifold),
            "raw/history cyclic permutation changed persistent output");
        std::reverse(shuffled.begin(),shuffled.end());
        std::reverse(permuted.previous.contacts.begin(),permuted.previous.contacts.begin()+permuted.previous.count);
        require(same(reduce(shuffled,&permuted).manifold,coherent.manifold),
            "raw/history reversal changed persistent output");
    }
    std::cout<<"cycle5_persistence depth_flip=true old_reuse="<<old_reuse<<" retained="<<retained
        <<" fresh_only=true independent_area=true permutations=true\n";
}
void correspondenceGuardsAndFailures() {
    const auto raw=beveledSquare(1);const auto reference=reduce(raw);
    const auto original=history(reduce(beveledSquare(0)).manifold);
    for(unsigned guard=0;guard<4;++guard) {
        auto h=original;
        for(unsigned i=0;i<h.previous.count;++i) {
            auto& old=h.previous.contacts[i];
            if(guard==0)old.local_a.x+=.005001;
            if(guard==1)old.local_b.z+=.005001;
            if(guard==2)old.normal={std::sqrt(1-.98*.98),.98,0};
            if(guard==3)old.kind=ContactKind::AnalyticTop;
        }
        const auto rejected=reduce(raw,&h);
        require(rejected.stats.manifold_history_matched_hints==0 && same(rejected.manifold,reference.manifold),
            "source/target anchor, normal, or kind guard admitted an incompatible hint");
    }
    auto separated=raw;
    for(auto& c:separated)c=row(c.feature_id,c.local_a,c.normal,.006);
    const auto separated_reference=reduce(separated);
    auto far_history=history(separated_reference.manifold);
    const auto far=reduce(separated,&far_history);
    require(far.stats.manifold_history_matched_hints==0 && same(far.manifold,separated_reference.manifold),
        "far speculative row reused history outside the base margin");
    const ManifoldHistory empty;
    const auto no_history=reduce(raw,&empty);
    require(same(no_history.manifold,reference.manifold) && !no_history.stats.manifold_history_buckets,
        "empty history changed legacy reduction");
    for(unsigned fault=0;fault<6;++fault) {
        auto bad=original;
        if(fault==0)bad.match_distance_m=.005001;
        if(fault==1)bad.match_distance_m=0;
        if(fault==2)bad.match_distance_m=std::numeric_limits<double>::quiet_NaN();
        if(fault==3)bad.previous.count=9;
        if(fault==4)bad.previous.contacts[0].local_b.x=std::numeric_limits<double>::quiet_NaN();
        if(fault==5)bad.previous.contacts[0].normal={0,2,0};
        bool rejected=false;
        try {(void)reduce(raw,&bad);}catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"invalid history radius/count/geometry was silently admitted");
    }
    std::cout<<"cycle5_persistence both_anchor_normal_kind_margin_guards=true explicit_failures=true\n";
}
void currentHullAndAreaRejection() {
    auto raw=beveledSquare(1);
    const Contact interior=row(999,{.25,0,.25},{0,1,0},-.001);
    raw.push_back(interior);const auto reference=reduce(raw);
    auto h=history({interior});const auto result=reduce(raw,&h);
    require(result.stats.manifold_history_matched_hints==0 && same(result.manifold,reference.manifold),
        "nonmandatory interior raw point became an eligible support hint");

    // Distinct normals give two response rows at the same projected hull
    // vertex. Only the later identity passes the old-normal guard; coordinate
    // alias handling must not hide that valid fresh row.
    auto aliases=beveledSquare(1);
    const Vec3 tilted=normalized(Vec3{0,1,.45});
    aliases[0]=row(aliases[0].feature_id,aliases[0].local_a,tilted,aliases[0].separation);
    const Contact alias=row(1000,aliases[0].local_a,{0,1,0},-.002);
    aliases.push_back(alias);auto alias_history=history({alias});
    const auto alias_result=reduce(aliases,&alias_history);
    require(alias_result.stats.manifold_history_matched_hints==1,
        "a projected hull-coordinate alias hid a compatible fresh support row");
    freshOnly(alias_result.manifold,aliases);

    // Four legitimate old correspondences lie along the lower edge. Reuse
    // cannot collapse a large reference support into that narrow quadrilateral.
    raw=beveledSquare(1);const auto broad=reduce(raw);
    h=history({raw[0],raw[1],raw[2],raw[3]});
    const auto protected_result=reduce(raw,&h);
    require(protected_result.stats.manifold_history_area_rejections>0
        && maximumCorrespondence(protected_result.manifold,h)<4,
        "history won over an independently large support-area loss");
    freshOnly(protected_result.manifold,raw);boundedArea(protected_result,broad.manifold,h);
    std::cout<<"cycle5_persistence current_hull_only=true hull_aliases=true area_rejection=true\n";
}
void minimaClassesCapsAndFallbacks() {
    // Two full buckets, with a new deepest point in the interior of the first.
    // Retaining all old outer corners would illegally discard that true minimum.
    std::vector<Contact> raw;
    constexpr std::array<Point,4> square{{{0,0},{.5,0},{.5,.5},{0,.5}}};
    for(unsigned i=0;i<square.size();++i) {
        raw.push_back(row(100+i,{square[i].x,0,square[i].z},{0,1,0},-.002));
        raw.push_back(row(200+i,{0,square[i].x,square[i].z},{1,0,0},-.003-(i==0?.0001:0)));
    }
    auto h=history(reduce(raw).manifold);
    const Contact deepest=row(1000,{.25,0,.25},{0,1,0},-.02);raw.push_back(deepest);
    raw.push_back(row(2000,{10,0,10},{0,1,0},.001));
    const auto reference=reduce(raw),result=reduce(raw,&h);
    require(result.manifold.count==8 && contains(result.manifold,deepest) && contains(result.manifold,raw[1]),
        "global or per-bucket deepest contact was lost under the pair cap");
    std::array<unsigned,2> buckets{};
    for(unsigned i=0;i<result.manifold.count;++i) {
        const auto& c=result.manifold.contacts[i];
        require(c.separation<0,"speculation displaced a unique penetration");
        ++buckets[c.normal==Vec3{0,1,0}?0:1];
    }
    require(buckets[0]<=4 && buckets[1]<=4 && categories(result.manifold)==categories(reference.manifold),
        "per-bucket cap or priority histogram changed");
    freshOnly(result.manifold,raw);

    // Empty, rank-one, rank-two three-row and very small supports all preserve
    // the unchanged fresh result instead of spending an unconstrained budget.
    const std::vector<Contact> line{row(1,{0,0,0},{0,1,0},-.003),row(2,{.2,0,0},{0,1,0},-.002),
        row(3,{.4,0,0},{0,1,0},-.002)};
    const std::vector<Contact> triangle{row(1,{0,0,0},{0,1,0},-.003),row(2,{.5,0,0},{0,1,0},-.002),
        row(3,{0,0,.5},{0,1,0},-.002)};
    const auto tiny=beveledSquare(1,.01);
    for(const auto& fixture:{line,triangle,tiny}) {
        const auto fresh=reduce(fixture);auto old=history(fresh.manifold);const auto kept=reduce(fixture,&old);
        require(same(kept.manifold,fresh.manifold) && kept.stats.manifold_history_degenerate_fallbacks>0
            && kept.stats.manifold_history_replacements==0,"structural/rank/budget fallback changed fresh geometry");
    }
    const auto tiny_area=footprint(reduce(tiny).manifold);
    require(tiny_area.area>0 && tiny_area.perimeter*margin+pi*margin*margin>=tiny_area.area,
        "tiny fixture does not exercise the excessive-budget fallback");

    std::vector<Contact> truncated;
    for(unsigned group=0;group<3;++group)for(unsigned i=0;i<square.size();++i) {
        const auto p=square[i];
        const Vec3 point=group==0?Vec3{p.x,0,p.z}:group==1?Vec3{0,p.x,p.z}:Vec3{p.x,p.z,0};
        const Vec3 normal=group==0?Vec3{0,1,0}:group==1?Vec3{1,0,0}:Vec3{0,0,1};
        truncated.push_back(row(300+10*group+i,point,normal,-.003-.001*group-(i==0?.0001:0)));
    }
    const auto truncated_ref=reduce(truncated);auto limited_history=history(truncated_ref.manifold);
    const auto limited=reduce(truncated,&limited_history);
    require(truncated_ref.manifold.count==8 && same(limited.manifold,truncated_ref.manifold)
        && limited.stats.manifold_history_degenerate_fallbacks==3,
        "pair-cap-truncated buckets changed their reference allocation");
    std::cout<<"cycle5_persistence deepest_priority_caps=true degenerate_and_truncated_fallbacks=true\n";
}
void oneToOneAcrossBuckets() {
    // The +Y / +++ bisector has x=z=(sqrt(3)-1)*y/2. These two nearby normals
    // lie on opposite sides, yet both satisfy the existing .98 normal guard.
    const double slope=(std::sqrt(3.0)-1)/2;
    const Vec3 normal_a=normalized(Vec3{slope-.001,1,slope-.001});
    const Vec3 normal_b=normalized(Vec3{slope+.001,1,slope+.001});
    const Vec3 previous_normal=normalized(normal_a+normal_b);
    require(dot(normal_a,previous_normal)>.98 && dot(normal_b,previous_normal)>.98,
        "cross-bucket fixture normals are not mutually matchable");
    constexpr std::array<Vec3,4> points{{{0,0,0},{.5,0,0},{.5,0,.5},{0,0,.5}}};
    std::vector<Contact> raw;
    for(unsigned i=0;i<points.size();++i) {
        raw.push_back(row(100+i,points[i],normal_a,-.002-(i==0?1e-5:0)));
        raw.push_back(row(200+i,points[i],normal_b,-.002-(i==0?1e-5:0)));
    }
    auto h=history({row(999,{},previous_normal,-.00201)});
    const auto result=reduce(raw,&h);
    require(result.manifold.count==8 && result.stats.manifold_history_buckets==2,
        "cross-bucket fixture did not create two complete distinct clusters");
    require(result.stats.manifold_history_matched_hints==1 && result.stats.manifold_history_retained_rows==1
        && maximumCorrespondence(result.manifold,h)==1,
        "one prior support hint was reused by two current normal buckets");
    freshOnly(result.manifold,raw);
    std::cout<<"cycle5_persistence global_one_to_one=true\n";
}
} // namespace

int main() {
    try {
        depthFlipRetainsSupport();correspondenceGuardsAndFailures();currentHullAndAreaRejection();
        minimaClassesCapsAndFallbacks();oneToOneAcrossBuckets();
        std::cout<<"PASS cycle5_persistence\n";
    }catch(const std::exception& error) {
        std::cerr<<"FAIL cycle5_persistence: "<<error.what()<<'\n';return 1;
    }
}
