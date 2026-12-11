from pathlib import Path
import sys
src,dst=map(Path,sys.argv[1:])
s=src.read_text()
old="""    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,
                                 stats,std::min(priority_margin,margin),history);
"""
new="""    // Scratch: select on body-centred tangent coordinates, then restore the
    // original anchor numbers before handing unchanged geometry to the solver.
    Transform scoring_pose{Vec3{},plane_is_a?plane_pose.rotation:voxel.transform.rotation};
    auto centred=candidates;
    ManifoldHistory adjusted_history;
    const ManifoldHistory* scoring_history=history;
    if(plane_is_a) {
        for(auto& c:centred) {
            const Vec3 q=rotate(relative.rotation,c.local_b);
            c.local_a={q.x,0,q.z};
        }
        if(history) {
            adjusted_history=*history;
            for(unsigned i=0;i<adjusted_history.previous.count;++i){
                auto& a=adjusted_history.previous.contacts[i].local_a;
                a.x-=relative.position.x;
                a.z-=relative.position.z;
            }
            scoring_history=&adjusted_history;
        }
    }
    auto manifold=reduceContacts(centred,scoring_pose,stats,std::min(priority_margin,margin),scoring_history);
    for(unsigned i=0;i<manifold.count;++i){
        const auto id=manifold.contacts[i].feature_id;
        bool found=false;
        for(const auto& c:candidates) if(c.feature_id==id){
            manifold.contacts[i]=c;found=true;break;
        }
        if(!found)throw std::logic_error("CENTRED_CONTACT_FEATURE_LOST");
    }
"""
assert s.count(old)==1
dst.write_text(s.replace(old,new))
