#include "voxics/collision.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace voxics {
namespace {

int normalBucket(Vec3 n) {
    constexpr double c=0.57735026918962576451;
    constexpr std::array<Vec3,14> directions{{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
        {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
        {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
    int best=0;
    double score=dot(n,directions[0]);
    for(int i=1;i<14;++i) {
        const double candidate=dot(n,directions[static_cast<std::size_t>(i)]);
        if(candidate>score){score=candidate;best=i;}
    }
    return best;
}

struct Point2 {double x{},y{};};
double cross2(Point2 a,Point2 b,Point2 c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
double hullArea(std::array<Point2,4> p) {
    std::sort(p.begin(),p.end(),[](Point2 a,Point2 b){return a.x!=b.x?a.x<b.x:a.y<b.y;});
    std::array<Point2,8> hull{};
    std::size_t count=0;
    for(const auto& point:p) {
        while(count>=2&&cross2(hull[count-2],hull[count-1],point)<=0)--count;
        hull[count++]=point;
    }
    const std::size_t lower=count+1;
    for(int i=2;i>=0;--i) {
        const Point2 point=p[static_cast<std::size_t>(i)];
        while(count>=lower&&cross2(hull[count-2],hull[count-1],point)<=0)--count;
        hull[count++]=point;
    }
    double area=0;
    for(std::size_t i=1;i<count;++i)area+=hull[i-1].x*hull[i].y-hull[i-1].y*hull[i].x;
    return std::abs(area)*.5;
}

unsigned priorityClass(double separation,double priority_margin) {
    if(separation<0)return 0;
    return separation<=priority_margin?1U:2U;
}

bool sameGeometry(const Contact& a,const Contact& b) {
    return a.kind==b.kind && a.local_a==b.local_a && a.local_b==b.local_b
        && a.normal==b.normal && a.separation==b.separation;
}

std::array<double,10> geometryScalars(const Contact& contact) {
    return {contact.local_a.x,contact.local_a.y,contact.local_a.z,
            contact.local_b.x,contact.local_b.y,contact.local_b.z,
            contact.normal.x,contact.normal.y,contact.normal.z,contact.separation};
}

bool canonicalAliasBefore(const Contact& a,const Contact& b) {
    if(a.feature_id!=b.feature_id)return a.feature_id<b.feature_id;
    // Equal feature IDs and numeric geometry can still differ in zero sign.
    // Break that representation tie deterministically without changing a value.
    const auto av=geometryScalars(a),bv=geometryScalars(b);
    for(std::size_t i=0;i<av.size();++i) {
        const auto aw=std::bit_cast<std::uint64_t>(av[i]),bw=std::bit_cast<std::uint64_t>(bv[i]);
        if(aw!=bw)return aw<bw;
    }
    return false;
}

std::uint64_t geometryHash(const Contact& contact) {
    std::uint64_t hash=1469598103934665603ULL;
    const auto word=[&](std::uint64_t value){hash^=value;hash*=1099511628211ULL;};
    word(static_cast<std::uint64_t>(contact.kind));
    for(const double value:geometryScalars(contact)) {
        // Numeric exact equality identifies both signs of zero. Hash collisions
        // still require sameGeometry; no distance or angular tolerance is used.
        word(std::bit_cast<std::uint64_t>(value==0?0.0:value));
    }
    return hash;
}

} // namespace

ContactManifold reduceContacts(const std::vector<Contact>& raw_candidates,const Transform& ta,
                               NarrowphaseStats& stats,double priority_margin) {
    if(std::isnan(priority_margin)||priority_margin<0)
        throw std::invalid_argument("invalid contact priority margin");
    // A corner and several patch searches can return exactly the same row.
    // Count that geometry once, with the lowest feature ID as its stable alias.
    // Table iteration never determines output order; distinct inputs retain
    // their first-occurrence order before the existing depth/feature ordering.
    std::vector<Contact> candidates;
    candidates.reserve(raw_candidates.size());
    std::unordered_multimap<std::uint64_t,std::size_t> geometry_indices;
    geometry_indices.reserve(raw_candidates.size());
    for(const Contact& contact:raw_candidates) {
        const auto hash=geometryHash(contact);
        const auto [first,last]=geometry_indices.equal_range(hash);
        auto match=last;
        for(auto it=first;it!=last;++it)
            if(sameGeometry(candidates[it->second],contact)){match=it;break;}
        if(match==last) {
            geometry_indices.emplace(hash,candidates.size());
            candidates.push_back(contact);
        } else if(canonicalAliasBefore(contact,candidates[match->second])) {
            candidates[match->second]=contact;
        }
    }
    stats.duplicate_contacts+=raw_candidates.size()-candidates.size();
    struct Group {
        std::array<std::vector<std::size_t>,3> classes;
        std::array<std::size_t,4> selected{};
        std::size_t count{};
        unsigned bucket{};
    };
    std::array<Group,14> groups;
    std::array<std::size_t,3> class_counts{};
    for(unsigned i=0;i<groups.size();++i)groups[i].bucket=i;
    for(std::size_t i=0;i<candidates.size();++i) {
        const auto& contact=candidates[i];
        const unsigned category=priorityClass(contact.separation,priority_margin);
        groups[static_cast<std::size_t>(normalBucket(contact.normal))].classes[category].push_back(i);
        ++class_counts[category];
    }
    const auto depth_order=[&](std::size_t a,std::size_t b) {
        if(candidates[a].separation!=candidates[b].separation)
            return candidates[a].separation<candidates[b].separation;
        return candidates[a].feature_id<candidates[b].feature_id;
    };
    unsigned penetrating_buckets=0;
    for(auto& group:groups) {
        for(auto& indices:group.classes)std::stable_sort(indices.begin(),indices.end(),depth_order);
        if(!group.classes[0].empty())++penetrating_buckets;
    }
    if(penetrating_buckets>8) {
        std::ostringstream error;
        error<<"MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required="<<penetrating_buckets
             <<" capacity=8 deepest_features=";
        bool first=true;
        for(const auto& group:groups)if(!group.classes[0].empty()) {
            if(!first)error<<',';
            first=false;
            error<<group.bucket<<':'<<candidates[group.classes[0].front()].feature_id;
        }
        throw std::runtime_error(error.str());
    }

    ContactManifold out;
    std::array<bool,14> represented{};
    // A lower class cannot spend capacity while ANY unique higher-class geometry
    // remains unselected. Exact aliases were counted once above; distinct rows
    // omitted by the four-support sublimit or zero area gain still block it.
    for(unsigned category=0;category<3&&out.count<8;++category) {
        std::array<std::size_t,14> first_new{};
        std::vector<Group*> active;
        for(auto& group:groups) {
            first_new[group.bucket]=group.count;
            const auto& indices=group.classes[category];
            if(indices.empty()||group.count==4)continue;

            // The first selected point of a bucket is its deepest candidate in
            // the highest available class. Penetrating minima are therefore
            // fixed before an area extremum or a lower-priority row is chosen.
            if(group.count==0)group.selected[group.count++]=indices.front();
            const Vec3 n=candidates[group.selected[0]].normal;
            const Vec3 axis=std::abs(n.x)<.7?Vec3{1,0,0}:Vec3{0,1,0};
            const Vec3 u=normalized(cross(n,axis)),v=cross(n,u);
            const auto plane_point=[&](std::size_t index) {
                const Vec3 point=ta.apply(candidates[index].local_a);
                return Point2{dot(point,u),dot(point,v)};
            };
            while(group.count<4) {
                double best=1e-18;
                std::size_t selected=std::numeric_limits<std::size_t>::max();
                // Only this priority class competes for the next extremum.
                // Previous higher-class anchors stay fixed in the support set.
                for(const std::size_t index:indices) {
                    bool duplicate=false;
                    for(std::size_t i=0;i<group.count;++i)if(group.selected[i]==index)duplicate=true;
                    if(duplicate)continue;
                    const Point2 point=plane_point(index),p0=plane_point(group.selected[0]);
                    double score=0;
                    if(group.count==1)score=(point.x-p0.x)*(point.x-p0.x)+(point.y-p0.y)*(point.y-p0.y);
                    else if(group.count==2)score=std::abs(cross2(p0,plane_point(group.selected[1]),point));
                    else score=hullArea({p0,plane_point(group.selected[1]),plane_point(group.selected[2]),point})
                        -std::abs(cross2(p0,plane_point(group.selected[1]),plane_point(group.selected[2])))*.5;
                    if(score>best){best=score;selected=index;}
                }
                if(selected==std::numeric_limits<std::size_t>::max())break;
                group.selected[group.count++]=selected;
            }
            if(group.count>first_new[group.bucket])active.push_back(&group);
        }
        std::stable_sort(active.begin(),active.end(),[&](const Group* a,const Group* b) {
            const auto ia=a->classes[category].front(),ib=b->classes[category].front();
            if(candidates[ia].separation!=candidates[ib].separation)
                return candidates[ia].separation<candidates[ib].separation;
            if(candidates[ia].feature_id!=candidates[ib].feature_id)
                return candidates[ia].feature_id<candidates[ib].feature_id;
            return a->bucket<b->bucket;
        });
        std::size_t retained_in_class=0;
        // In category zero this first round preserves every penetrating bucket
        // minimum; the explicit overflow check guarantees sufficient capacity.
        for(std::size_t rank=0;rank<4&&out.count<8;++rank)
            for(const Group* group:active) {
                const std::size_t selected_rank=first_new[group->bucket]+rank;
                if(selected_rank>=group->count)continue;
                out.contacts[out.count++]=candidates[group->selected[selected_rank]];
                represented[group->bucket]=true;
                ++retained_in_class;
                if(out.count==8)break;
            }
        if(retained_in_class!=class_counts[category])break;
    }
    for(const auto& group:groups)
        if(!represented[group.bucket]&&(!group.classes[0].empty()||!group.classes[1].empty()||!group.classes[2].empty()))
            ++stats.omitted_normal_groups;
    stats.reduced_contacts+=out.count;
    return out;
}

} // namespace voxics
