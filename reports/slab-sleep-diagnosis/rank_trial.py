"""One-variable scratch probe: only the infinite-plane support rank projection."""
from pathlib import Path
import sys
root,out=map(Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def replace(path,before,after):
    s=(root/path).read_text()
    assert s.count(before)==1,path
    (out/Path(path).name).write_text('#include "rank_basis.hpp"\n'+s.replace(before,after))
replace("src/plane.cpp",
    """    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,""",
    """    const rank_trial::InPlane rank(voxel.transform.rotation,plane_is_a);
    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,""")
replace("src/manifold.cpp",
    """                const Vec3 point=ta.apply(candidates[index].local_a);
                return Point2{dot(point,u),dot(point,v)};""",
    """                if(const auto* basis=rank_trial::current) {
                    const auto& corner=candidates[index];
                    const auto& origin=candidates[group.selected[0]];
                    const Vec3 relative=basis->voxel_is_b?corner.local_b-origin.local_b:corner.local_a-origin.local_a;
                    const auto point=rotate(basis->rotation,relative);
                    return Point2{dot(point,u),dot(point,v)};
                }
                const Vec3 point=ta.apply(candidates[index].local_a);
                return Point2{dot(point,u),dot(point,v)};""")
