#include "voxics/collision.hpp"
#include "research/fixed/selection.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <span>
#include <sstream>
#include <type_traits>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace voxics {
namespace {

constexpr std::array<Vec3,14> bucketDirections() {
    constexpr double c=0.57735026918962576451;
    return {{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
        {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
        {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
}
int normalBucket(Vec3 n) {
    constexpr auto directions=bucketDirections();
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

bool historyRowBefore(const Contact& a,const Contact& b) {
    if(a.kind!=b.kind)return a.kind<b.kind;
    return canonicalAliasBefore(a,b);
}

struct HistoryHullPoint {Point2 point{};std::size_t index{};};
struct HistoryMatchEdge {
    std::size_t current{},previous{};
    bool different_feature{};
    double distance_squared{},normal_error{};
    std::uint64_t previous_feature{},current_feature{};
};
bool historyEdgeBefore(const HistoryMatchEdge& a,const HistoryMatchEdge& b) {
    return std::tie(a.different_feature,a.distance_squared,a.normal_error,
                    a.previous_feature,a.current_feature,a.previous,a.current)
         < std::tie(b.different_feature,b.distance_squared,b.normal_error,
                    b.previous_feature,b.current_feature,b.previous,b.current);
}
bool historyEdge(const Contact& current,const Contact& previous,double radius_squared,
                 double base_margin,HistoryMatchEdge& edge) {
    if(current.separation>base_margin || current.kind!=previous.kind)return false;
    const double cosine=dot(current.normal,previous.normal);
    if(cosine<=.98)return false;
    const double da=lengthSquared(current.local_a-previous.local_a);
    const double db=lengthSquared(current.local_b-previous.local_b);
    if(da>radius_squared || db>radius_squared)return false;
    edge.different_feature=current.feature_id!=previous.feature_id;
    edge.distance_squared=da+db;edge.normal_error=1-cosine;
    edge.previous_feature=previous.feature_id;edge.current_feature=current.feature_id;
    return true;
}
struct HistoryPolygon {double area{},perimeter{};std::size_t vertices{};};
struct HistoryGroup {
    std::array<std::size_t,4> reference{},slots{};
    std::array<unsigned,3> classes{};
    std::size_t count{};
    double rounding{},area{},budget{};
    bool eligible{};
};
struct HistoryWorkspace {
    std::vector<Point2> projected;
    std::vector<std::uint8_t> hull_eligible,mapped_current;
    std::vector<HistoryHullPoint> points,hull;
    std::vector<HistoryMatchEdge> edges;
    std::array<HistoryGroup,14> groups{};
    std::array<std::size_t,8> mapped{};
    std::size_t mapped_count{};
    std::array<std::size_t,12> pool{};
    std::array<std::size_t,4> selected{},best{};
    std::array<Point2,4> polygon_points{};
    std::array<Point2,8> polygon_hull{};
    std::array<HistoryMatchEdge,64> score_edges{};
    std::array<bool,8> used_current{},used_previous{};
    std::size_t bytes() const {
        return sizeof(*this)+projected.capacity()*sizeof(Point2)
            +(hull_eligible.capacity()+mapped_current.capacity())*sizeof(std::uint8_t)
            +(points.capacity()+hull.capacity())*sizeof(HistoryHullPoint)
            +edges.capacity()*sizeof(HistoryMatchEdge);
    }
};

HistoryPolygon historyPolygon(HistoryWorkspace& work,const std::array<std::size_t,4>& indices,
                              std::size_t count,double rounding) {
    for(std::size_t i=0;i<count;++i)work.polygon_points[i]=work.projected[indices[i]];
    auto& points=work.polygon_points;auto& hull=work.polygon_hull;
    std::sort(points.begin(),points.begin()+static_cast<std::ptrdiff_t>(count),[](Point2 a,Point2 b) {
        return a.x!=b.x?a.x<b.x:a.y<b.y;
    });
    count=static_cast<std::size_t>(std::unique(points.begin(),points.begin()+static_cast<std::ptrdiff_t>(count),
        [](Point2 a,Point2 b){return a.x==b.x&&a.y==b.y;})-points.begin());
    if(count<2)return {0,0,count};
    std::size_t size=0;
    for(std::size_t i=0;i<count;++i) {
        while(size>=2&&cross2(hull[size-2],hull[size-1],points[i])<=rounding)--size;
        hull[size++]=points[i];
    }
    const auto lower=size+1;
    for(std::size_t i=count-1;i-->0;) {
        while(size>=lower&&cross2(hull[size-2],hull[size-1],points[i])<=rounding)--size;
        hull[size++]=points[i];
    }
    --size;
    double area=0,perimeter=0;
    for(std::size_t i=0;i<size;++i) {
        const Point2 a=hull[i],b=hull[(i+1)%size];
        area+=a.x*b.y-a.y*b.x;perimeter+=std::hypot(b.x-a.x,b.y-a.y);
    }
    return {std::abs(area)*.5,perimeter,size};
}

void historyHull(HistoryWorkspace& work,const std::vector<Contact>& candidates,double rounding) {
    auto& points=work.points;auto& hull=work.hull;
    std::sort(points.begin(),points.end(),[&](const HistoryHullPoint& a,const HistoryHullPoint& b) {
        if(a.point.x!=b.point.x)return a.point.x<b.point.x;
        if(a.point.y!=b.point.y)return a.point.y<b.point.y;
        return historyRowBefore(candidates[a.index],candidates[b.index]);
    });
    hull.clear();hull.reserve(2*points.size());
    for(const auto& p:points) {
        while(hull.size()>=2&&cross2(hull[hull.size()-2].point,hull.back().point,p.point)<=rounding)hull.pop_back();
        hull.push_back(p);
    }
    const auto lower=hull.size()+1;
    if(points.size()>1)for(std::size_t i=points.size()-1;i-->0;) {
        const auto p=points[i];
        while(hull.size()>=lower&&cross2(hull[hull.size()-2].point,hull.back().point,p.point)<=rounding)hull.pop_back();
        hull.push_back(p);
    }
    if(hull.size()>1)hull.pop_back();
    for(const auto& vertex:hull) {
        // Distinct response rows can share exactly the same projected vertex.
        // Search all such rows; do not discard an otherwise valid old witness
        // merely because another identity owns the sorted coordinate alias.
        const auto first=std::lower_bound(points.begin(),points.end(),vertex.point,
            [](const HistoryHullPoint& a,Point2 b){return a.point.x!=b.x?a.point.x<b.x:a.point.y<b.y;});
        for(auto it=first;it!=points.end()&&it->point.x==vertex.point.x&&it->point.y==vertex.point.y;++it)
            work.hull_eligible[it->index]=1;
    }
}

unsigned historyMatchCount(const ContactManifold& manifold,const ManifoldHistory& history,
                           double base_margin,HistoryWorkspace& work) {
    std::size_t size=0;const double radius2=history.match_distance_m*history.match_distance_m;
    for(unsigned i=0;i<manifold.count;++i)for(unsigned j=0;j<history.previous.count;++j) {
        HistoryMatchEdge edge;edge.current=i;edge.previous=j;
        if(historyEdge(manifold.contacts[i],history.previous.contacts[j],radius2,base_margin,edge))
            work.score_edges[size++]=edge;
    }
    std::sort(work.score_edges.begin(),work.score_edges.begin()+static_cast<std::ptrdiff_t>(size),historyEdgeBefore);
    work.used_current.fill(false);work.used_previous.fill(false);unsigned count=0;
    for(std::size_t i=0;i<size;++i) {
        const auto& edge=work.score_edges[i];
        if(work.used_current[edge.current]||work.used_previous[edge.previous])continue;
        work.used_current[edge.current]=true;work.used_previous[edge.previous]=true;++count;
    }
    return count;
}

void applyManifoldHistory(ContactManifold& out,const std::vector<Contact>& candidates,
                          const Transform& ta,NarrowphaseStats& stats,double base_margin,
                          const ManifoldHistory& history,const std::uint8_t* labels) {
    const auto bucketOf=[&](std::size_t i) {
        return labels ? int(labels[i]>>2) : normalBucket(candidates[i].normal);
    };
    const auto categoryOf=[&](std::size_t i) {
        return labels ? unsigned(labels[i]&3) : priorityClass(candidates[i].separation,base_margin);
    };
    for(const auto& c:candidates)
        if(!finite(c.local_a)||!finite(c.local_b)||!finite(c.normal)||!std::isfinite(c.separation)
            ||std::abs(lengthSquared(c.normal)-1)>1e-6)
            throw std::runtime_error("MANIFOLD_HISTORY_INVALID_FRESH_GEOMETRY");
    HistoryWorkspace work;
    work.projected.resize(candidates.size());work.hull_eligible.resize(candidates.size());
    work.mapped_current.resize(candidates.size());
    constexpr auto directions=bucketDirections();
    const auto canonical_index=[&](std::size_t a,std::size_t b){return historyRowBefore(candidates[a],candidates[b]);};
    for(std::size_t slot=0;slot<out.count;++slot) {
        const auto& contact=out.contacts[slot];auto& group=work.groups[static_cast<std::size_t>(normalBucket(contact.normal))];
        if(group.count==4)throw std::runtime_error("MANIFOLD_HISTORY_CLUSTER_OVERFLOW");
        const auto found=std::find_if(candidates.begin(),candidates.end(),[&](const Contact& c) {
            return c.feature_id==contact.feature_id&&sameGeometry(c,contact);
        });
        if(found==candidates.end())throw std::runtime_error("MANIFOLD_HISTORY_REFERENCE_NOT_FRESH");
        group.reference[group.count]=static_cast<std::size_t>(found-candidates.begin());
        group.slots[group.count++]=slot;++group.classes[priorityClass(contact.separation,base_margin)];
    }
    for(std::size_t bucket=0;bucket<work.groups.size();++bucket) {
        auto& group=work.groups[bucket];if(!group.count)continue;
        ++stats.manifold_history_buckets;
        // The original pair-wide cap can truncate a valid four-row group.
        // Preserve every incomplete allocation, including genuine triangles,
        // without inferring which earlier allocation rule produced its count.
        if(group.count<4) {++stats.manifold_history_degenerate_fallbacks;continue;}
        const Vec3 normal=directions[bucket],axis=std::abs(normal.x)<.7?Vec3{1,0,0}:Vec3{0,1,0};
        const Vec3 u=normalized(cross(normal,axis)),v=cross(normal,u);
        const Vec3 origin=candidates[group.reference[0]].local_a;
        double scale=0;
        for(std::size_t i=0;i<candidates.size();++i)if(bucketOf(i)==static_cast<int>(bucket)) {
            const Vec3 p=rotate(ta.rotation,candidates[i].local_a-origin);
            const Point2 projected{dot(p,u),dot(p,v)};
            if(!std::isfinite(projected.x)||!std::isfinite(projected.y))
                throw std::runtime_error("MANIFOLD_HISTORY_NONFINITE_PROJECTION");
            work.projected[i]=projected;
            scale=std::max({scale,std::abs(projected.x),std::abs(projected.y)});
        }
        // Rotation/dot/cross roundoff allowance, scaled to the local geometry.
        // It is not a distance, contact margin, or physical collinearity slop.
        group.rounding=64*std::numeric_limits<double>::epsilon()*scale*scale;
        if(!std::isfinite(group.rounding))throw std::runtime_error("MANIFOLD_HISTORY_NONFINITE_ROUNDOFF_BOUND");
        const auto polygon=historyPolygon(work,group.reference,group.count,group.rounding);
        group.area=polygon.area;
        constexpr double pi=3.14159265358979323846;
        const double rho=history.match_distance_m;
        group.budget=polygon.perimeter*rho+pi*rho*rho;
        if(!std::isfinite(polygon.area)||!std::isfinite(polygon.perimeter)||!std::isfinite(group.budget))
            throw std::runtime_error("MANIFOLD_HISTORY_NONFINITE_AREA_BUDGET");
        if(polygon.vertices<3||polygon.area<=group.rounding||group.budget>=polygon.area) {
            ++stats.manifold_history_degenerate_fallbacks;continue;
        }
        group.eligible=true;
        for(unsigned category=0;category<3;++category)if(group.classes[category]) {
            work.points.clear();
            for(std::size_t i=0;i<candidates.size();++i)
                if(bucketOf(i)==static_cast<int>(bucket)
                    &&categoryOf(i)==category)
                    work.points.push_back({work.projected[i],i});
            historyHull(work,candidates,group.rounding);
        }
    }
    const double radius2=history.match_distance_m*history.match_distance_m;
    for(std::size_t i=0;i<candidates.size();++i)if(work.hull_eligible[i])
        for(unsigned j=0;j<history.previous.count;++j) {
            HistoryMatchEdge edge;edge.current=i;edge.previous=j;
            if(historyEdge(candidates[i],history.previous.contacts[j],radius2,base_margin,edge))work.edges.push_back(edge);
        }
    std::sort(work.edges.begin(),work.edges.end(),[&](const HistoryMatchEdge& a,const HistoryMatchEdge& b) {
        // The raw order is not a canonical tie-break. Replace that final field
        // with the complete fresh row ordering before accepting hint mappings.
        const auto ak=std::tie(a.different_feature,a.distance_squared,a.normal_error,a.previous_feature,a.current_feature,a.previous);
        const auto bk=std::tie(b.different_feature,b.distance_squared,b.normal_error,b.previous_feature,b.current_feature,b.previous);
        return ak!=bk?ak<bk:canonical_index(a.current,b.current);
    });
    work.used_previous.fill(false);
    for(const auto& edge:work.edges) {
        if(work.used_previous[edge.previous]||work.mapped_current[edge.current])continue;
        work.used_previous[edge.previous]=true;work.mapped_current[edge.current]=1;
        work.mapped[work.mapped_count++]=edge.current;
    }
    stats.manifold_history_matched_hints+=work.mapped_count;
    for(std::size_t bucket=0;bucket<work.groups.size();++bucket) {
        auto& group=work.groups[bucket];if(!group.eligible)continue;
        std::size_t pool_count=group.count;
        std::copy_n(group.reference.begin(),group.count,work.pool.begin());
        for(std::size_t i=0;i<work.mapped_count;++i) {
            const auto index=work.mapped[i];
            if(bucketOf(index)!=static_cast<int>(bucket))continue;
            if(std::find(work.pool.begin(),work.pool.begin()+static_cast<std::ptrdiff_t>(pool_count),index)
                    ==work.pool.begin()+static_cast<std::ptrdiff_t>(pool_count))work.pool[pool_count++]=index;
        }
        if(pool_count==group.count)continue;
        std::sort(work.pool.begin(),work.pool.begin()+static_cast<std::ptrdiff_t>(pool_count),canonical_index);
        work.best=group.reference;
        std::sort(work.best.begin(),work.best.begin()+static_cast<std::ptrdiff_t>(group.count),canonical_index);
        unsigned best_matches=historyMatchCount(out,history,base_margin,work);
        double best_area=group.area;
        const auto materialize=[&](const std::array<std::size_t,4>& indices) {
            ContactManifold trial=out;
            auto ordered=indices;
            std::sort(ordered.begin(),ordered.begin()+static_cast<std::ptrdiff_t>(group.count),[&](std::size_t a,std::size_t b) {
                if(a==group.reference[0]||b==group.reference[0])return a==group.reference[0]&&b!=group.reference[0];
                const auto ca=priorityClass(candidates[a].separation,base_margin),cb=priorityClass(candidates[b].separation,base_margin);
                return ca!=cb?ca<cb:canonical_index(a,b);
            });
            for(std::size_t i=0;i<group.count;++i)trial.contacts[group.slots[i]]=candidates[ordered[i]];
            return trial;
        };
        const auto enumerate=[&](auto&& self,std::size_t begin,std::size_t count)->void {
            if(count<group.count) {
                for(std::size_t i=begin;i+(group.count-count)<=pool_count;++i) {
                    work.selected[count]=work.pool[i];self(self,i+1,count+1);
                }
                return;
            }
            std::array<unsigned,3> classes{};bool mandatory=false;
            for(std::size_t i=0;i<count;++i) {
                mandatory|=work.selected[i]==group.reference[0];
                ++classes[priorityClass(candidates[work.selected[i]].separation,base_margin)];
            }
            if(!mandatory||classes!=group.classes)return;
            ++stats.manifold_history_subsets;
            const auto polygon=historyPolygon(work,work.selected,count,group.rounding);
            const double loss=std::max(0.,group.area-polygon.area);
            if(polygon.vertices<3||polygon.area<=group.rounding||loss>group.budget) {
                ++stats.manifold_history_area_rejections;return;
            }
            const auto trial=materialize(work.selected);
            const unsigned matches=historyMatchCount(trial,history,base_margin,work);
            const bool id_before=std::lexicographical_compare(work.selected.begin(),work.selected.begin()+static_cast<std::ptrdiff_t>(count),
                work.best.begin(),work.best.begin()+static_cast<std::ptrdiff_t>(count),canonical_index);
            if(matches>best_matches || (matches==best_matches&&(polygon.area>best_area
                    ||(polygon.area==best_area&&id_before)))) {
                best_matches=matches;best_area=polygon.area;work.best=work.selected;
            }
        };
        enumerate(enumerate,0,0);
        auto reference=group.reference;
        std::sort(reference.begin(),reference.begin()+static_cast<std::ptrdiff_t>(group.count),canonical_index);
        if(std::equal(reference.begin(),reference.begin()+static_cast<std::ptrdiff_t>(group.count),work.best.begin()))continue;
        out=materialize(work.best);++stats.manifold_history_replacements;
        const double loss=std::max(0.,group.area-best_area);
        stats.max_manifold_history_area_loss_m2=std::max(stats.max_manifold_history_area_loss_m2,loss);
        stats.max_manifold_history_area_budget_m2=std::max(stats.max_manifold_history_area_budget_m2,group.budget);
        stats.max_manifold_history_area_loss_ratio=std::max(stats.max_manifold_history_area_loss_ratio,loss/group.budget);
    }
    stats.manifold_history_retained_rows+=historyMatchCount(out,history,base_margin,work);
    stats.manifold_history_workspace_peak_bytes=std::max(stats.manifold_history_workspace_peak_bytes,work.bytes());
}

template<bool compact>
ContactManifold reduceWithPolicy(const std::vector<Contact>& raw_candidates,const Transform& ta,
                               NarrowphaseStats& stats,double priority_margin,const ManifoldHistory* history) {
    if(std::isnan(priority_margin)||priority_margin<0)
        throw std::invalid_argument("invalid contact priority margin");
    if(history) {
        if(history->previous.count>8)throw std::invalid_argument("invalid manifold history count");
        if(history->previous.count) {
            if(!(history->match_distance_m>0)||!std::isfinite(history->match_distance_m)
                ||history->match_distance_m>priority_margin
                ||!std::isfinite(history->match_distance_m*history->match_distance_m))
                throw std::invalid_argument("invalid manifold history correspondence radius");
            for(unsigned i=0;i<history->previous.count;++i) {
                const Contact& old=history->previous.contacts[i];
                if(!finite(old.local_a)||!finite(old.local_b)||!finite(old.normal)
                    ||std::abs(lengthSquared(old.normal)-1)>1e-6)
                    throw std::invalid_argument("invalid manifold history geometry");
            }
        }
    }
    // A corner and several patch searches can return exactly the same row.
    // Count that geometry once, with the lowest feature ID as its stable alias.
    // Table iteration never determines output order; distinct inputs retain
    // their first-occurrence order before the existing depth/feature ordering.
    std::vector<Contact> candidates;
    candidates.reserve(raw_candidates.size());
    // At most 1/2 load; exact comparisons resolve collisions. The general
    // path still handles arbitrary bucket sizes in the same insertion order.
    if(compact && raw_candidates.size()<=256) {
        std::array<std::uint16_t,512> slots{};
        for(const Contact& contact:raw_candidates) {
            // A hash chooses a starting slot only; compare all fields
            // on hits. Normalize both signs of zero. The coarse key is
            // confined to the bounded run, not the large unordered table.
            const auto word=[](double x) {
                const auto b=std::bit_cast<std::uint64_t>(x);
                return (b<<1)==0?std::uint64_t{}:b;
            };
            const auto& q=contact.local_a;
            const auto h=(word(q.x)^std::rotl(word(q.y),21)^std::rotl(word(q.z),41))*0x9e3779b97f4a7c15ULL;
            auto i=static_cast<std::size_t>(h>>55);
            while(slots[i] && !sameGeometry(candidates[slots[i]-1],contact))i=(i+1)&511;
            if(!slots[i]) {
                candidates.push_back(contact);
                slots[i]=static_cast<std::uint16_t>(candidates.size());
            } else if(canonicalAliasBefore(contact,candidates[slots[i]-1])) {
                candidates[slots[i]-1]=contact;
            }
        }
    } else {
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
    }
    stats.duplicate_contacts+=raw_candidates.size()-candidates.size();
    // Optional label storage outlives class spans and history selection.
    std::array<std::uint8_t,compact ? 256 : 0> small_labels;
    std::vector<std::uint8_t> spill_labels;
    std::uint8_t* labels=nullptr;
    struct Group {
        using Class=std::conditional_t<compact,std::span<std::size_t>,std::vector<std::size_t>>;
        std::array<Class,3> classes;
        std::array<std::size_t,4> selected{};
        std::size_t count{};
        unsigned bucket{};
    };
    std::array<Group,14> groups;
    std::array<std::size_t,3> class_counts{};
    for(unsigned i=0;i<groups.size();++i)groups[i].bucket=i;
    std::array<std::size_t,compact ? 256 : 0> local_order;
    std::vector<std::size_t> spill_order;
    if constexpr(compact) {
        // Stable counting pass over (normal bucket,priority class). All
        // memberships are exact. Inputs larger than 256 spill to the heap.
        if(candidates.size()>small_labels.size())spill_labels.resize(candidates.size());
        labels=spill_labels.empty()?small_labels.data():spill_labels.data();
        std::array<std::array<std::size_t,3>,14> sizes{};
        for(std::size_t i=0;i<candidates.size();++i) {
            const auto& contact=candidates[i];
            const unsigned category=priorityClass(contact.separation,priority_margin);
            const auto bucket=static_cast<std::size_t>(normalBucket(contact.normal));
            labels[i]=static_cast<std::uint8_t>((bucket<<2)|category);
            ++sizes[bucket][category];++class_counts[category];
        }
        if(candidates.size()>local_order.size())spill_order.resize(candidates.size());
        auto* next=spill_order.empty()?local_order.data():spill_order.data();
        for(auto& g:groups)for(unsigned c=0;c<3;++c) {
            auto& n=sizes[g.bucket][c];
            g.classes[c]=std::span<std::size_t>{next,n};
            next+=n;n=0;
        }
        for(std::size_t i=0;i<candidates.size();++i) {
            const auto bucket=labels[i]>>2,category=labels[i]&3;
            groups[bucket].classes[category][sizes[bucket][category]++]=i;
        }
    } else {
        for(std::size_t i=0;i<candidates.size();++i) {
            const auto& contact=candidates[i];
            const unsigned category=priorityClass(contact.separation,priority_margin);
            groups[static_cast<std::size_t>(normalBucket(contact.normal))].classes[category].push_back(i);
            ++class_counts[category];
        }
    }
    const auto depth_order=[&](std::size_t a,std::size_t b) {
        if(candidates[a].separation!=candidates[b].separation)
            return candidates[a].separation<candidates[b].separation;
        return candidates[a].feature_id<candidates[b].feature_id;
    };
    unsigned penetrating_buckets=0;
    for(auto& group:groups) {
        for(auto& indices:group.classes) {
            if constexpr(!compact)std::stable_sort(indices.begin(),indices.end(),depth_order);
            else if(indices.size()>1) {
                const auto minimum=std::min_element(indices.begin(),indices.end(),depth_order);
                std::rotate(indices.begin(),minimum,minimum+1);
            }
        }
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
        struct Active {
            std::array<Group*,14> data;
            unsigned n{};
            void push_back(Group* g){data[n++]=g;}
            Group** begin(){return data.data();}
            Group** end(){return data.data()+n;}
        };
        std::conditional_t<compact,Active,std::vector<Group*>> active;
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
                const Point2 p0=plane_point(group.selected[0]);
                const Point2 p1=group.count>1?plane_point(group.selected[1]):Point2{};
                const Point2 p2=group.count>2?plane_point(group.selected[2]):Point2{};
                const double area=group.count>2?std::abs(cross2(p0,p1,p2))*.5:0;
                // Only this priority class competes for the next extremum.
                // Previous higher-class anchors stay fixed in the support set.
                for(const std::size_t index:indices) {
                    bool duplicate=false;
                    for(std::size_t i=0;i<group.count;++i)if(group.selected[i]==index)duplicate=true;
                    if(duplicate)continue;
                    const Point2 point=plane_point(index);
                    double score=0;
                    if(group.count==1)score=(point.x-p0.x)*(point.x-p0.x)+(point.y-p0.y)*(point.y-p0.y);
                    else if(group.count==2)score=std::abs(cross2(p0,p1,point));
                    else score=hullArea({p0,p1,p2,point})-area;
                    // Rotate just the first stable depth minimum. All remaining
                    // ties use depth then feature then original insertion order.
                    if(score>best || (compact && score==best && selected!=std::numeric_limits<std::size_t>::max()
                                      && depth_order(index,selected))){best=score;selected=index;}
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
    if(history&&history->previous.count&&out.count)
        applyManifoldHistory(out,candidates,ta,stats,priority_margin,*history,labels);
    stats.reduced_contacts+=out.count;
    return out;
}

} // namespace

ContactManifold reduceContacts(const std::vector<Contact>& raw_candidates,const Transform& ta,
                               NarrowphaseStats& stats,double priority_margin,const ManifoldHistory* history) {
    return reduceWithPolicy<fixed_work::enabled>(raw_candidates,ta,stats,priority_margin,history);
}

} // namespace voxics
