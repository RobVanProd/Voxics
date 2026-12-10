// Frozen static geometry audit; no World construction or stepping, no response.
// Exact bodies and hexadecimal binary64 transforms come from the minimal repro.
#define main archived_minimal_reproduction_entry
#include "cycle5-final-overlap-repro.cpp"
#undef main

#include <limits>
#include <vector>

namespace {
int diagnosticBucket(Vec3 n) {
    constexpr double c=.57735026918962576451;
    constexpr std::array<Vec3,14> dirs{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
        {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},{-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
    int result=0;double score=dot(n,dirs[0]);
    for(int i=1;i<14;++i)if(dot(n,dirs[static_cast<std::size_t>(i)])>score) {
        score=dot(n,dirs[static_cast<std::size_t>(i)]);result=i;
    }
    return result;
}
void jsonVec(Vec3 v){std::cout<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
void jsonCell(IVec3 v){std::cout<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
unsigned independentIncidentMask(const Body& body,Vec3 point) {
    unsigned result=0;const double eps=1e-10*body.map.voxelSize();
    for(const auto& patch:body.shape->surfacePatches()) {
        const Vec3 d=point-patch.origin;
        const double u=dot(d,patch.edge_u)/lengthSquared(patch.edge_u);
        const double v=dot(d,patch.edge_v)/lengthSquared(patch.edge_v);
        const Vec3 residual=d-patch.edge_u*u-patch.edge_v*v;
        if(lengthSquared(residual)<=eps*eps&&u>=-eps&&u<=1+eps&&v>=-eps&&v<=1+eps)
            result|=patch.incident_normal_mask;
    }
    return result;
}
double independentConeScore(unsigned mask,Vec3 outward) {
    double score=0;
    for(unsigned axis=0;axis<3;++axis) {
        const unsigned bit=2*axis+(outward[axis]>=0?0:1);
        if(mask&(1U<<bit))score+=outward[axis]*outward[axis];
    }
    return score;
}
double exactPointBoundaryDistance(const Body& target,Vec3 p) {
    double squared=std::numeric_limits<double>::infinity();
    for(const auto& patch:target.shape->surfacePatches()) {
        const Vec3 d=p-patch.origin;
        const double u=std::clamp(dot(d,patch.edge_u)/lengthSquared(patch.edge_u),0.,1.);
        const double v=std::clamp(dot(d,patch.edge_v)/lengthSquared(patch.edge_v),0.,1.);
        squared=std::min(squared,lengthSquared(d-patch.edge_u*u-patch.edge_v*v));
    }
    const double h=target.map.voxelSize();
    const IVec3 cell{static_cast<int>(std::floor(p.x/h)),static_cast<int>(std::floor(p.y/h)),static_cast<int>(std::floor(p.z/h))};
    return std::sqrt(squared)*(target.map.occupied(cell)?-1.:1.);
}
Transform relative(const Body& source,const Body& target) {
    const auto s=source.gridTransform(),t=target.gridTransform();
    return {t.inverse(s.position),conjugate(t.rotation)*s.rotation};
}
void jsonContact(const Contact& c,const Body& a,const Body& b) {
    const bool reverse=(c.feature_id>>63)!=0;
    const Body& source=reverse?b:a;const Body& target=reverse?a:b;
    const Vec3 ps=reverse?c.local_b:c.local_a,pt=reverse?c.local_a:c.local_b;
    const Vec3 outward=inverseRotate(source.orientation,reverse?c.normal:-c.normal);
    const unsigned mask=independentIncidentMask(source,ps);
    const Vec3 query=relative(source,target).apply(ps);
    const auto sdf=target.shape->querySdf(query),anchor=target.shape->querySdf(pt);
    std::cout<<"{\"feature\":"<<c.feature_id<<",\"source_body\":"<<source.id<<",\"bucket\":"<<diagnosticBucket(c.normal)
        <<",\"separation_m\":"<<c.separation<<",\"normal\":";jsonVec(c.normal);
    std::cout<<",\"local_a\":";jsonVec(c.local_a);std::cout<<",\"local_b\":";jsonVec(c.local_b);
    std::cout<<",\"source_mask\":"<<mask<<",\"source_cone_score\":"<<independentConeScore(mask,outward)
        <<",\"nearest_sdf_at_source_m\":"<<sdf.distance<<",\"field_at_source_m\":"<<sdf.field_value
        <<",\"exact_point_boundary_distance_m\":"<<exactPointBoundaryDistance(target,query)
        <<",\"target_anchor_field_m\":"<<anchor.field_value<<",\"target_anchor_status\":"<<unsigned(anchor.status)<<'}';
}
void surfaceAudit(const Body& source,const Body& target) {
    const auto t=relative(source,target);double min_sdf=0,min_exact=0,min_compatible=0;
    std::uint64_t penetrating=0,compatible=0,invalid_relevant=0;
    const double cosine=std::cos(5.*3.14159265358979323846/180.);
    std::cout<<"{\"source\":"<<source.id<<",\"target\":"<<target.id<<",\"penetrating_samples\":[";
    bool first=true;
    for(const auto& sample:source.shape->surfaceSamples()) {
        const Vec3 p=t.apply(sample.local_position);const auto q=target.shape->querySdf(p);
        if(q.status!=SdfStatus::Valid) {invalid_relevant+=q.distance<=.005;continue;}
        const double exact=exactPointBoundaryDistance(target,p);
        min_sdf=std::min(min_sdf,q.distance);min_exact=std::min(min_exact,exact);
        if(q.distance>=0&&exact>=0)continue;
        ++penetrating;
        const Vec3 outward=-inverseRotate(source.orientation,rotate(target.orientation,q.normal_local));
        const double score=independentConeScore(independentIncidentMask(source,sample.local_position),outward);
        if(score>=cosine*cosine){++compatible;min_compatible=std::min(min_compatible,q.distance);}
        if(!first)std::cout<<',';
        first=false;
        std::cout<<"{\"feature\":"<<sample.feature_id<<",\"corner\":"<<sample.is_corner<<",\"source_point\":";
        jsonVec(sample.local_position);std::cout<<",\"target_query\":";jsonVec(p);
        std::cout<<",\"sdf_distance_m\":"<<q.distance<<",\"field_value_m\":"<<q.field_value
            <<",\"exact_point_distance_m\":"<<exact<<",\"source_cone_score\":"<<score<<'}';
    }
    std::cout<<"],\"penetrating_count\":"<<penetrating<<",\"compatible_count\":"<<compatible
        <<",\"min_sdf_m\":"<<min_sdf<<",\"min_exact_point_m\":"<<min_exact
        <<",\"min_compatible_sdf_m\":"<<min_compatible<<",\"invalid_relevant\":"<<invalid_relevant<<'}';
}
void cornerAudit(const Body& source,const Body& target,IVec3 voxel) {
    const double h=source.map.voxelSize();const auto t=relative(source,target);
    std::cout<<"{\"source\":"<<source.id<<",\"voxel\":";jsonCell(voxel);std::cout<<",\"corners\":[";
    for(unsigned k=0;k<8;++k) {
        if(k)std::cout<<',';
        const Vec3 p{(voxel.x+((k&1)?1:0))*h,(voxel.y+((k&2)?1:0))*h,(voxel.z+((k&4)?1:0))*h};
        const Vec3 tp=t.apply(p);const auto q=target.shape->querySdf(tp);const auto mask=independentIncidentMask(source,p);
        const Vec3 outward=-inverseRotate(source.orientation,rotate(target.orientation,q.normal_local));
        std::cout<<"{\"point\":";jsonVec(p);std::cout<<",\"target_point\":";jsonVec(tp);
        std::cout<<",\"incident_mask\":"<<mask<<",\"sdf_status\":"<<unsigned(q.status)
            <<",\"sdf_distance_m\":"<<q.distance<<",\"exact_point_distance_m\":"<<exactPointBoundaryDistance(target,tp)
            <<",\"source_cone_score\":"<<independentConeScore(mask,outward)<<'}';
    }
    std::cout<<"]}";
}
}
int main() {
    try {
        std::cout<<std::setprecision(17)<<std::boolalpha;
        const Body a=sat_body_0(),b=sat_body_1();
        const double ha=a.map.voxelSize(),hb=b.map.voxelSize();
        const overlap_oracle_detail::PairAxes axes(overlap_oracle_detail::boxAxes(a.orientation),ha,
                                                  overlap_oracle_detail::boxAxes(b.orientation),hb);
        double max_sat=0;IVec3 worst_a{},worst_b{};Vec3 worst_delta{};unsigned overlapping=0,axis_index=0;
        for(IVec3 va:a.map.solidVoxels())for(IVec3 vb:b.map.solidVoxels()) {
            const Vec3 ca=a.gridTransform().apply({(va.x+.5)*ha,(va.y+.5)*ha,(va.z+.5)*ha});
            const Vec3 cb=b.gridTransform().apply({(vb.x+.5)*hb,(vb.y+.5)*hb,(vb.z+.5)*hb});
            const auto overlap=axes.overlap(cb-ca);
            if(overlap&&*overlap>0)++overlapping;
            if(overlap&&*overlap>max_sat){max_sat=*overlap;worst_a=va;worst_b=vb;worst_delta=cb-ca;}
        }
        double minimum=std::numeric_limits<double>::infinity();
        for(unsigned i=0;i<axes.count;++i) {
            const double d=axes.radius_sums[i]-std::abs(dot(worst_delta,axes.directions[i]));
            if(d<minimum){minimum=d;axis_index=i;}
        }
        std::vector<Contact> raw;NarrowphaseStats stats;
        const auto m=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.005,stats,.005,&raw);
        require(std::abs(max_sat-0.026870541008420568)<1e-12,"independent peak does not match recorded SAT");
        double deepest=0;for(const auto& c:raw)deepest=std::max(deepest,-c.separation);
        std::cout<<"{\"scope\":\"frozen static geometry only; no World steps, history cache, or surrounding bodies\",\"tick\":34,\"pair\":[137,173],\"sat_m\":"<<max_sat
            <<",\"worst_voxel_a\":";jsonCell(worst_a);std::cout<<",\"worst_voxel_b\":";jsonCell(worst_b);
        std::cout<<",\"overlapping_voxel_pairs\":"<<overlapping<<",\"limiting_sat_axis_index\":"<<axis_index
            <<",\"limiting_sat_axis\":";jsonVec(axes.directions[axis_index]);
        std::cout<<",\"raw_count\":"<<raw.size()<<",\"reduced_count\":"<<unsigned(m.count)<<",\"raw_deepest_m\":"<<deepest
            <<",\"normal_admission\":{\"rejected_penetrating\":"<<stats.rejected_penetrating_normals
            <<",\"rejected_speculative\":"<<stats.rejected_speculative_normals<<",\"compatible_recoveries\":"<<stats.compatible_exit_recoveries
            <<",\"compatible_failures\":"<<stats.compatible_exit_failures<<",\"invalid_gradients\":"<<stats.invalid_gradients
            <<",\"outside_band\":"<<stats.outside_band_queries<<",\"saturated\":"<<stats.saturated_queries
            <<",\"projection_failures\":"<<stats.projection_failures<<"},\"bucket_minima\":[";
        bool first=true;
        for(int k=0;k<14;++k) {
            double raw_min=0,kept_min=0;unsigned count=0,kept=0;
            for(const auto& c:raw)if(diagnosticBucket(c.normal)==k){raw_min=std::min(raw_min,c.separation);++count;}
            for(unsigned i=0;i<m.count;++i)if(diagnosticBucket(m.contacts[i].normal)==k) {
                kept_min=std::min(kept_min,m.contacts[i].separation);++kept;
            }
            if(!count)continue;
            if(!first)std::cout<<',';
            first=false;
            std::cout<<"{\"bucket\":"<<k<<",\"raw_count\":"<<count<<",\"kept_count\":"<<kept
                <<",\"raw_min_m\":"<<raw_min<<",\"kept_min_m\":"<<kept_min<<'}';
            require(raw_min==kept_min,"fresh reduction discarded a penetrating bucket minimum");
        }
        std::cout<<"],\"retained\":[";
        for(unsigned i=0;i<m.count;++i){if(i)std::cout<<',';jsonContact(m.contacts[i],a,b);}
        std::cout<<"],\"raw\":[";
        for(std::size_t i=0;i<raw.size();++i){if(i)std::cout<<',';jsonContact(raw[i],a,b);}
        std::cout<<"],\"surface_samples\":[";surfaceAudit(a,b);std::cout<<',';surfaceAudit(b,a);
        std::cout<<"],\"worst_voxel_corners\":[";cornerAudit(a,b,worst_a);std::cout<<',';cornerAudit(b,a,worst_b);
        std::cout<<"]}\n";
    }catch(const std::exception& e){std::cerr<<"STATIC_AUDIT_ERROR: "<<e.what()<<'\n';return 1;}
}
