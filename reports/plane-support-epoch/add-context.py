"""Augment shadow receipts; no changes to trigger, recommendations or stepping."""
from pathlib import Path
import sys
src,out=map(Path,sys.argv[1:])
s=src.read_text()
def patch(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
patch('    std::set<BodyId> multiple_planes;', '''    std::set<BodyId> multiple_planes;
    std::map<BodyId,unsigned> raw_voxel_neighbors;
    std::map<BodyId,unsigned> raw_dynamic_neighbors;''')
patch('        std::sort(pairs.begin(),pairs.end());','''        raw_voxel_neighbors.clear();
        raw_dynamic_neighbors.clear();
        for(const auto& l:pairs)if(bodies_[l.a].kind==BodyKind::Voxel && bodies_[l.b].kind==BodyKind::Voxel) {
            ++raw_voxel_neighbors[l.a];++raw_voxel_neighbors[l.b];
            if(!bodies_[l.b].is_static)++raw_dynamic_neighbors[l.a];
            if(!bodies_[l.a].is_static)++raw_dynamic_neighbors[l.b];
        }
        std::sort(pairs.begin(),pairs.end());''')
patch('            const double stock=minimum(d.linear_velocity,d.angular_velocity,false);','''            const double stock=minimum(d.linear_velocity,d.angular_velocity,false);
            const ContactKey lower_key{a.id,b.id,0,0,0,ContactKind::QuantizedSdf};
            unsigned previous_rows=0, previous_positive=0;
            for(auto it=solved_impulses.lower_bound(lower_key);it!=solved_impulses.end() &&
                it->first.a==a.id && it->first.b==b.id;++it)if(it->first.revision_a==a.map.revision() &&
                it->first.revision_b==b.map.revision()) {
                ++previous_rows;previous_positive+=it->second.normal_impulse>0;
            }
            double fastest_omitted=0, minimum_overlap=0;
            unsigned penetrating=0;
            for(const auto& c:witness.raw) {
                if(c.separation<0) {
                    ++penetrating;minimum_overlap=std::min(minimum_overlap,c.separation);
                } else if(std::find(selected.begin(),selected.end(),c.feature_id)==selected.end()) {
                    const Vec3 off=rotate(d.orientation,(witness.plane_a?c.local_b:c.local_a)-d.local_com);
                    fastest_omitted=std::min(fastest_omitted,dot(d.linear_velocity+cross(d.angular_velocity,off),n));
                }
            }''')
patch("                <<','<<tries<<','<<admissible<<'\\n';",'''                <<','<<tries<<','<<admissible<<','<<raw_voxel_neighbors[id]<<','
                <<raw_dynamic_neighbors[id]<<','<<previous_rows<<','<<previous_positive<<','
                <<penetrating<<','<<minimum_overlap<<','<<fastest_omitted<<'\\n';''')
out.write_text(s)
