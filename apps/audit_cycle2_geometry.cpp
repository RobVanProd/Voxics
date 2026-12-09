// Frozen-source diagnosis only: no World stepping or physics modification.
#include "voxics/collision.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle2_pair.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace voxics;
namespace {
constexpr std::array<IVec3,6> offsets{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
struct Face { Vec3 lo{},hi{}; unsigned direction{}; };
struct ExactBoundary {
    const BrickMap& map;
    std::vector<Face> faces;
    explicit ExactBoundary(const BrickMap& m):map(m) {
        const double h=map.voxelSize();
        for(IVec3 p:map.solidVoxels())for(unsigned d=0;d<6;++d) {
            if(map.occupied(p+offsets[d]))continue;
            Vec3 lo{p.x*h,p.y*h,p.z*h},hi=lo+Vec3{h,h,h};
            const unsigned axis=d/2;
            const double plane=(p[axis]+(d%2==0?1:0))*h;
            lo[axis]=hi[axis]=plane;
            faces.push_back({lo,hi,d});
        }
    }
    double signedDistance(Vec3 p)const {
        double squared=std::numeric_limits<double>::infinity();
        for(const Face& face:faces) {
            const Vec3 delta=max(max(face.lo-p,p-face.hi),Vec3{});
            squared=std::min(squared,lengthSquared(delta));
        }
        const double h=map.voxelSize();
        const IVec3 cell{static_cast<int>(std::floor(p.x/h)),static_cast<int>(std::floor(p.y/h)),static_cast<int>(std::floor(p.z/h))};
        return (map.occupied(cell)?-1.0:1.0)*std::sqrt(squared);
    }
};
void vec(Vec3 p){std::cout<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
struct ProbeSummary {
    bool cone_tested{};
    std::size_t count{},valid{},exact_inside{},field_inside{},false_outside{},false_outside_in_margin{},false_outside_rejected_by_cone{};
    double min_sdf=std::numeric_limits<double>::infinity(),exact_at_min_sdf{};
    double min_exact=std::numeric_limits<double>::infinity(),sdf_at_min_exact{};
    double max_abs_error{};
    Vec3 min_sdf_source{},min_sdf_target{},min_exact_source{},min_exact_target{};
};
bool coneCompatible(std::uint8_t mask,Vec3 outward) {
    Vec3 projected{};
    for(unsigned axis=0;axis<3;++axis) {
        const unsigned bit=2*axis+(outward[axis]>=0?0U:1U);
        if(mask&(1U<<bit))projected[axis]=outward[axis];
    }
    const double c=std::cos(CollisionShape::speculative_normal_cone_tolerance_degrees*std::acos(-1.0)/180);
    return lengthSquared(projected)>=c*c;
}
void probe(ProbeSummary& out,Vec3 local,std::uint8_t mask,bool check_cone,
           const Transform& source_pose,const CollisionShape& target,
           const Transform& target_pose,const ExactBoundary& exact) {
    const Vec3 p=target_pose.inverse(source_pose.apply(local));
    const auto q=target.querySdf(p);
    const double distance=exact.signedDistance(p);
    out.cone_tested=out.cone_tested || check_cone;
    ++out.count;
    out.valid+=q.status==SdfStatus::Valid;
    out.exact_inside+=distance<-1e-10;
    out.field_inside+=q.field_value<-1e-10;
    if(distance<-1e-10 && q.field_value>0) {
        ++out.false_outside;
        if(q.distance<=cycle2_fixture::acceptance_overlap_limit && q.status==SdfStatus::Valid) {
            ++out.false_outside_in_margin;
            const Vec3 n=rotate(target_pose.rotation,q.normal_local);
            if(check_cone && !coneCompatible(mask,-inverseRotate(source_pose.rotation,n)))
                ++out.false_outside_rejected_by_cone;
        }
    }
    out.max_abs_error=std::max(out.max_abs_error,std::abs(distance-q.field_value));
    if(q.field_value<out.min_sdf){out.min_sdf=q.field_value;out.exact_at_min_sdf=distance;out.min_sdf_source=local;out.min_sdf_target=p;}
    if(distance<out.min_exact){out.min_exact=distance;out.sdf_at_min_exact=q.field_value;out.min_exact_source=local;out.min_exact_target=p;}
}
void printSummary(std::string_view name,const ProbeSummary& s) {
    std::cout<<'"'<<name<<"\": {\n"
      <<"  \"queries\":"<<s.count<<",\"valid_gradients\":"<<s.valid
      <<",\"exact_inside\":"<<s.exact_inside<<",\"field_inside\":"<<s.field_inside<<",\n"
      <<"  \"exact_inside_field_positive\":"<<s.false_outside
      <<",\"inside_positive_within_margin\":"<<s.false_outside_in_margin
      <<",\"inside_positive_rejected_by_cone\":"<<(s.cone_tested?std::to_string(s.false_outside_rejected_by_cone):"null")<<",\n"
      <<"  \"minimum_field_distance\":"<<s.min_sdf<<",\"exact_at_minimum_field\":"<<s.exact_at_min_sdf<<",\n"
      <<"  \"minimum_exact_distance\":"<<s.min_exact<<",\"field_at_minimum_exact\":"<<s.sdf_at_min_exact<<",\n"
      <<"  \"maximum_absolute_field_error\":"<<s.max_abs_error<<",\n"
      <<"  \"min_field_source_local\":";vec(s.min_sdf_source);
    std::cout<<",\"min_field_target_local\":";vec(s.min_sdf_target);
    std::cout<<",\n  \"min_exact_source_local\":";vec(s.min_exact_source);
    std::cout<<",\"min_exact_target_local\":";vec(s.min_exact_target);
    std::cout<<"\n}";
}
void direction(std::string_view name,const CollisionShape& source,const ExactBoundary& source_exact,
               const Transform& source_pose,const CollisionShape& target,const ExactBoundary& target_exact,
               const Transform& target_pose) {
    ProbeSummary sparse,dense;
    std::size_t vertices=0,centers=0,voxel_centers=0;
    const double h=source.voxelSize();
    for(const auto& s:source.surfaceSamples()) {
        unsigned odd=0;
        for(unsigned axis=0;axis<3;++axis)odd+=static_cast<unsigned>(std::llround(2*s.local_position[axis]/h)&1);
        vertices+=odd==0;centers+=odd==2;voxel_centers+=odd==3;
        probe(sparse,s.local_position,s.incident_normal_mask,true,source_pose,target,target_pose,target_exact);
    }
    constexpr int subdivisions=16;
    for(const auto& f:source_exact.faces) {
        const unsigned axis=f.direction/2,u=(axis+1)%3,v=(axis+2)%3;
        for(int j=0;j<=subdivisions;++j)for(int i=0;i<=subdivisions;++i) {
            Vec3 p=f.lo;
            p[u]+=(f.hi[u]-f.lo[u])*i/subdivisions;
            p[v]+=(f.hi[v]-f.lo[v])*j/subdivisions;
            probe(dense,p,0,false,source_pose,target,target_pose,target_exact);
        }
    }
    std::cout<<'"'<<name<<"\": {\n\"source_vertices\":"<<vertices<<",\"source_face_centers\":"<<centers
       <<",\"source_voxel_centers\":"<<voxel_centers<<",\"exposed_faces\":"<<source_exact.faces.size()
       <<",\"dense_face_subdivisions\":16,\"dense_points_deduplicated\":false,\n";
    printSummary("original_samples",sparse);std::cout<<",\n";
    printSummary("dense_samples",dense);std::cout<<"\n}";
}
} // namespace
int main() {
    try {
        using namespace cycle2_fixture;
        const auto a=mapA(),b=mapB();
        const CollisionShape ca(a),cb(b);
        const ExactBoundary ea(a),eb(b);
        double sat=0;
        for(IVec3 va:a.solidVoxels())for(IVec3 vb:b.solidVoxels()) {
            const auto depth=orientedVoxelOverlap(pose_a.apply({(va.x+.5)*edge,(va.y+.5)*edge,(va.z+.5)*edge}),pose_a.rotation,edge,
                pose_b.apply({(vb.x+.5)*edge,(vb.y+.5)*edge,(vb.z+.5)*edge}),pose_b.rotation,edge);
            if(depth)sat=std::max(sat,*depth);
        }
        NarrowphaseStats stats;
        const auto manifold=collide({&ca,pose_a},{&cb,pose_b},acceptance_overlap_limit,stats);
        BrickMap cube({1,1,1},edge);cube.setVoxel(0,0,0,1);const CollisionShape cube_sdf(cube);
        const ExactBoundary cube_exact(cube);
        std::cout<<std::setprecision(17)<<"{\n\"diagnostic_only\":true,\"simulation_steps\":0,\"fixture_source_commit\":\"84b4ab644d91dd43ebca0508f03793f4e71fcbb2\",\n"
          <<"\"archived_tick\":329,\"sat_overlap_m\":"<<sat<<",\"contact_count\":"<<unsigned(manifold.count)<<",\"candidate_count\":"<<stats.candidate_contacts<<",\n"
          <<"\"isolated_cube_boundary\":[\n";
        const std::array<Vec3,3> points{{{edge,.5*edge,.5*edge},{edge,edge,.5*edge},{edge,edge,edge}}};
        for(std::size_t i=0;i<points.size();++i) {
            if(i)std::cout<<",\n";
            const auto q=cube_sdf.querySdf(points[i]);
            std::cout<<"{\"point\":";vec(points[i]);std::cout<<",\"field\":"<<q.field_value<<",\"exact\":"<<cube_exact.signedDistance(points[i])<<'}';
        }
        std::cout<<"\n],\n";
        direction("a_into_b",ca,ea,pose_a,cb,eb,pose_b);std::cout<<",\n";
        direction("b_into_a",cb,eb,pose_b,ca,ea,pose_a);std::cout<<"\n}\n";
    }catch(const std::exception& e){std::cerr<<"audit failed: "<<e.what()<<'\n';return 1;}
}
