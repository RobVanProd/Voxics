#include "voxics/collision.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;

namespace {
void require(bool value,const std::string& message) {
    if(!value)throw std::runtime_error(message);
}

Contact row(std::uint64_t id,Vec3 point,Vec3 normal,double separation) {
    Contact c;
    c.local_a=point;
    c.local_b=point-normal*separation;
    c.normal=normal;
    c.separation=separation;
    c.feature_id=id;
    return c;
}

ContactManifold reduce(const std::vector<Contact>& candidates,NarrowphaseStats* observed=nullptr,
                       double priority_margin=std::numeric_limits<double>::infinity()) {
    NarrowphaseStats stats;
    const auto result=reduceContacts(candidates,Transform{},stats,priority_margin);
    require(result.count<=8,"pair cap exceeded");
    if(observed)*observed=stats;
    return result;
}

bool contains(const ContactManifold& m,std::uint64_t feature) {
    for(unsigned i=0;i<m.count;++i)if(m.contacts[i].feature_id==feature)return true;
    return false;
}

void penetratingOnly(const ContactManifold& m) {
    for(unsigned i=0;i<m.count;++i)
        require(m.contacts[i].separation<0,"nonpenetrating row displaced a penetrating candidate");
}

std::vector<std::uint64_t> features(const ContactManifold& m) {
    std::vector<std::uint64_t> result;
    for(unsigned i=0;i<m.count;++i)result.push_back(m.contacts[i].feature_id);
    return result;
}

std::array<Vec3,9> distinctDirections() {
    const double c=1/std::sqrt(3.0);
    return {{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
             {c,c,c},{c,c,-c},{c,-c,c}}};
}

void onePenetrationThreeSpeculative() {
    const Vec3 n{0,1,0};
    const std::vector<Contact> rows{
        row(1,{-1,0,-1},n,-.01),row(2,{1,0,-1},n,.002),
        row(3,{1,0,1},n,.003),row(4,{-1,0,1},n,.004)};
    const auto m=reduce(rows);
    require(m.count==4,"one penetration plus three support extrema must retain all four");
    for(std::uint64_t id=1;id<=4;++id)require(contains(m,id),"support extremum lost despite available slots");
}

void requireSameManifold(const ContactManifold& actual,const ContactManifold& expected,
                         const std::string& context) {
    require(actual.count==expected.count,context+": contact count changed");
    for(unsigned i=0;i<actual.count;++i) {
        const Contact& a=actual.contacts[i];const Contact& e=expected.contacts[i];
        require(a.feature_id==e.feature_id && a.kind==e.kind && a.local_a==e.local_a
                && a.local_b==e.local_b && a.normal==e.normal && a.separation==e.separation,
                context+": selected geometry, order or canonical feature changed");
    }
}

void exactAliasesDoNotStarveSpeculativeSupports() {
    const Vec3 n{0,1,0};
    // The frozen pair 55/91 generated one corner plus three patch witnesses
    // with identical contact geometry. Keep that identity pattern and give
    // the one independent penetration a simple square of near support points.
    constexpr std::uint64_t corner=9223372036854775814ULL;
    const std::vector<Contact> unique{
        row(corner,{-1,0,-1},n,-.000017787679661119098),
        row(21,{1,0,-1},n,.002),row(22,{1,0,1},n,.003),row(23,{-1,0,1},n,.004)};
    NarrowphaseStats unique_stats;
    const auto expected=reduce(unique,&unique_stats,.025);
    require(expected.count==4,"single independent penetration needs three available support extrema");
    require(unique_stats.duplicate_contacts==0,"unique support geometry counted as duplicate");
    std::vector<Contact> aliases;
    constexpr std::array<std::uint64_t,4> alias_ids{
        14514862242504220701ULL,14130759154780364757ULL,15589727894503478031ULL,corner};
    for(const auto id:alias_ids) {
        Contact c=unique[0];c.feature_id=id;aliases.push_back(c);
    }
    aliases.insert(aliases.end(),unique.begin()+1,unique.end());
    for(std::size_t permutation=0;permutation<aliases.size();++permutation) {
        NarrowphaseStats stats;
        const auto actual=reduce(aliases,&stats,.025);
        requireSameManifold(actual,expected,"exact duplicate aliases");
        require(stats.duplicate_contacts==3,"four exact aliases must count as one geometry");
        require(contains(actual,corner),"lowest-ID exact alias must own the warm identity");
        std::reverse(aliases.begin(),aliases.end());
        requireSameManifold(reduce(aliases,nullptr,.025),expected,"reversed duplicate aliases");
        std::reverse(aliases.begin(),aliases.end());
        std::rotate(aliases.begin(),aliases.begin()+1,aliases.end());
    }
}

void distinctGeometryNeverMerges() {
    const Contact original=row(1,{1,0,1},{0,1,0},-.01);
    const std::vector<std::pair<const char*,std::function<void(Contact&)>>> differences{
        {"A lever arm",[](Contact& c){c.local_a.x=std::nextafter(c.local_a.x,2.0);}},
        {"B lever arm",[](Contact& c){c.local_b.z=std::nextafter(c.local_b.z,2.0);}},
        {"normal",[](Contact& c){c.normal.y=std::nextafter(c.normal.y,2.0);}},
        {"separation",[](Contact& c){c.separation=std::nextafter(c.separation,0.0);}},
        {"contact kind",[](Contact& c){c.kind=ContactKind::AnalyticTop;}},
    };
    for(const auto& [name,change]:differences) {
        Contact distinct=original;distinct.feature_id=2;change(distinct);
        NarrowphaseStats stats;
        (void)reduce({original,distinct},&stats,.025);
        require(stats.duplicate_contacts==0,std::string(name)+" difference was merged");
    }
}

void equalIdentityZeroSignsAreDeterministic() {
    const Contact original=row(1,{1,0,1},{0,1,0},-.01);
    Contact signed_zero=original;signed_zero.normal.x=-0.0;
    NarrowphaseStats stats;
    const auto forward=reduce({signed_zero,original},&stats);
    const auto reverse=reduce({original,signed_zero});
    require(stats.duplicate_contacts==1,"signed zeros must obey numeric exact equality");
    requireSameManifold(forward,reverse,"equal identity signed-zero aliases");
    require(std::bit_cast<std::uint64_t>(forward.contacts[0].normal.x)==0
            &&std::bit_cast<std::uint64_t>(reverse.contacts[0].normal.x)==0,
            "equal identity signed-zero alias selection changed its bits with input order");
}

void farSeparatedExtremumCannotEvict() {
    const Vec3 n{0,1,0};
    std::vector<Contact> rows;
    for(int z=0;z<3;++z)for(int x=0;x<3;++x) {
        const auto id=static_cast<std::uint64_t>(1+x+3*z);
        rows.push_back(row(id,{double(x-1),0,double(z-1)},n,-.001*double(id)));
    }
    rows.push_back(row(100,{100,0,100},n,.001));
    const auto m=reduce(rows);
    penetratingOnly(m);
    require(contains(m,9),"global deepest penetration lost");
}

void spareSlotsDoNotAdmitSeparatedOverUnselectedPenetrations() {
    const Vec3 n{0,1,0};
    std::vector<Contact> rows{
        row(1,{-1,0,-1},n,-.02),row(2,{1,0,-1},n,-.01),
        row(3,{1,0,1},n,-.01),row(4,{-1,0,1},n,-.01),
        row(5,{0,0,0},n,-.015),row(6,{20,0,20},n,.005)};
    const auto m=reduce(rows);
    bool every_penetration=true;
    for(std::uint64_t id=1;id<=5;++id)every_penetration=every_penetration&&contains(m,id);
    require(every_penetration||!contains(m,6),"spare slot used for separation while a penetration remained unselected");
    require(contains(m,1),"deepest support lost");
}

void allPenetratingBucketMinimaSurvive() {
    const auto normals=distinctDirections();
    std::vector<Contact> rows;
    for(std::size_t bucket=0;bucket<6;++bucket) {
        const auto base=std::uint64_t(100+10*bucket);
        rows.push_back(row(base,{double(bucket),0,0},normals[bucket],-.02-.001*double(bucket)));
        rows.push_back(row(base+1,{double(bucket)+1,0,1},normals[bucket],-.001));
        rows.push_back(row(base+2,{double(bucket)+2,1,0},normals[bucket],.001));
    }
    const auto m=reduce(rows);
    for(std::size_t bucket=0;bucket<6;++bucket)
        require(contains(m,std::uint64_t(100+10*bucket)),"a penetrating normal-bucket minimum was evicted");
    penetratingOnly(m);
}

void zeroGapDoesNotCountAsPenetratingBucket() {
    const auto normals=distinctDirections();
    std::vector<Contact> rows;
    for(std::size_t i=0;i<8;++i)rows.push_back(row(i+1,{double(i),0,0},normals[i],-.01));
    rows.push_back(row(9,{9,0,0},normals[8],0));
    const auto m=reduce(rows);
    require(m.count==8,"eight penetrations must fit");
    penetratingOnly(m);
    for(std::uint64_t id=1;id<=8;++id)require(contains(m,id),"zero-gap row displaced a penetration");
}

void ninePenetratingBucketsFailExplicitly() {
    const auto normals=distinctDirections();
    std::vector<Contact> rows;
    for(std::size_t i=0;i<9;++i)rows.push_back(row(i+1,{double(i),0,0},normals[i],-.01-.001*double(i)));
    try {
        (void)reduce(rows);
    } catch(const std::runtime_error& error) {
        require(std::string(error.what()).find("MANIFOLD_PENETRATING_BUCKET_OVERFLOW")!=std::string::npos,
                "overflow must identify the unrepresentable penetrating-bucket contract");
        return;
    }
    throw std::runtime_error("nine penetrating buckets silently reduced below required minima");
}

void deterministicDepthTieAndInputPermutation() {
    const Vec3 n{0,1,0};
    std::vector<Contact> rows{
        row(10,{-1,0,-1},n,-.01),row(20,{1,0,-1},n,-.01),
        row(30,{1,0,1},n,-.005),row(40,{-1,0,1},n,-.005),
        row(50,{0,0,0},n,-.001),row(60,{20,0,20},n,.005)};
    const auto expected=reduce(rows);
    require(contains(expected,10),"canonical lowest-ID deepest tie not preserved");
    const auto expected_ids=features(expected);
    std::reverse(rows.begin(),rows.end());
    require(features(reduce(rows))==expected_ids,"input reversal changes selected feature sequence");
    std::rotate(rows.begin(),rows.begin()+2,rows.end());
    require(features(reduce(rows))==expected_ids,"input rotation changes selected feature sequence");
}

void nearbyInterfaceBeatsFarShoulderArea() {
    const Vec3 n{0,1,0};
    // All contacts are separated. The small interface lies inside the existing
    // 25 mm base margin; the far shoulders were admitted only by swept motion.
    // Far projected area must not discard any of these four nearby supports.
    const std::vector<Contact> rows{
        row(1,{-1,0,-1},n,.003),row(2,{1,0,-1},n,.005),
        row(3,{1,0,1},n,.007),row(4,{-1,0,1},n,.009),
        row(101,{-100,0,-100},n,.101),row(102,{100,0,-100},n,.106),
        row(103,{100,0,100},n,.109),row(104,{-100,0,100},n,.108)};
    const auto m=reduce(rows,nullptr,.025);
    require(m.count==4,"four nearby support extrema must be retained");
    for(std::uint64_t id=1;id<=4;++id)
        require(contains(m,id),"far speculative shoulder displaced a nearby interface support");
    for(unsigned i=0;i<m.count;++i)
        require(m.contacts[i].separation<=.025,"far shoulder consumed a nearby support slot");
}
}

int main() {
    const std::vector<std::pair<const char*,std::function<void()>>> checks{
        {"one_penetration_three_speculative",onePenetrationThreeSpeculative},
        {"exact_aliases_preserve_speculative_support",exactAliasesDoNotStarveSpeculativeSupports},
        {"distinct_geometry_never_merges",distinctGeometryNeverMerges},
        {"equal_identity_signed_zero_determinism",equalIdentityZeroSignsAreDeterministic},
        {"far_separated_extremum",farSeparatedExtremumCannotEvict},
        {"spare_slots",spareSlotsDoNotAdmitSeparatedOverUnselectedPenetrations},
        {"bucket_minima",allPenetratingBucketMinimaSurvive},
        {"zero_gap_classification",zeroGapDoesNotCountAsPenetratingBucket},
        {"nine_penetrating_buckets",ninePenetratingBucketsFailExplicitly},
        {"deterministic_ties",deterministicDepthTieAndInputPermutation},
        {"nearby_interface_before_far_shoulders",nearbyInterfaceBeatsFarShoulderArea},
    };
    unsigned failed=0;
    for(const auto& [name,check]:checks) {
        try {check();std::cout<<"PASS manifold_priority "<<name<<'\n';}
        catch(const std::exception& e){++failed;std::cout<<"FAIL manifold_priority "<<name<<": "<<e.what()<<'\n';}
    }
    std::cout<<"manifold_priority_summary passed="<<(checks.size()-failed)<<" failed="<<failed<<'\n';
    return failed?1:0;
}
