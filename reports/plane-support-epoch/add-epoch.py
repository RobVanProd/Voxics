"""Research-only support epoch owned by World and restored with baseline."""
from pathlib import Path
import sys
src,stage,trial,relative=map(Path,sys.argv[1:])
header=src/'include/voxics/world.hpp'
s=header.read_text()
def patch(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
patch('    struct Baseline {','''    struct FloorEpoch {
        BodyId plane;
        std::uint64_t voxel_revision,plane_revision;
    };
    using FloorEpochs=std::map<BodyId,FloorEpoch>;
    struct Baseline {
        FloorEpochs floor_epochs;''')
patch('    Baseline baseline_;','    FloorEpochs floor_epochs_;\n    Baseline baseline_;')
header.write_text(s)
header=stage/'shadow.hpp'
s=(trial/'shadow.hpp').read_text()
patch('inline thread_local std::optional<Capture>* sink=nullptr;',
      'inline thread_local std::optional<Capture>* sink=nullptr;\ninline thread_local bool canonical=false;')
header.write_text(s)
s=(trial/'plane.cpp').read_text()
a=s.index('    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,')
b=s.index('    if(shadow::sink)',a)
stock=s[a:b].replace('auto manifold=','manifold=')
canonical=relative.read_text()
c=canonical.index('    // Scratch: select on body-centred tangent coordinates')
e=canonical.index('    stats.analytic_contacts+=manifold.count;',c)
s=s[:a]+'''    ContactManifold manifold;
    if(shadow::canonical) {
'''+canonical[c:e].replace('auto manifold=','manifold=')+'''    } else {
'''+stock+'''    }
'''+s[b:]
(stage/'plane.cpp').write_text(s)
s=(trial/'world.cpp').read_text()
patch('    auto solved_impulses=cache_;','''    auto solved_impulses=cache_;
    auto floor_epochs=floor_epochs_;''')
patch('        std::sort(pairs.begin(),pairs.end());','''        for(auto it=floor_epochs.begin();it!=floor_epochs.end();) {
            const auto id=it->first;
            const auto e=it->second;
            if(id>=count || e.plane>=count || raw_voxel_neighbors[id] ||
                bodies_[id].map.revision()!=e.voxel_revision ||
                bodies_[e.plane].kind!=BodyKind::InfinitePlane ||
                bodies_[e.plane].map.revision()!=e.plane_revision) it=floor_epochs.erase(it);
            else ++it;
        }
        std::sort(pairs.begin(),pairs.end());''')
patch('                    struct Reset { ~Reset(){shadow::sink=nullptr;} } reset;','''                    struct Reset { ~Reset(){shadow::sink=nullptr;shadow::canonical=false;} } reset;
                    const auto& epoch_read=std::as_const(floor_epochs);
                    const auto epoch=epoch_read.find(plane_a?b.id:a.id);
                    shadow::canonical=epoch!=epoch_read.end() && epoch->second.plane==(plane_a?a.id:b.id);''')
patch('        auto constraints=discover(substep);','''        auto constraints=discover(substep);
        std::set<BodyId> valid_floor_rows;
        for(const auto& row:constraints)if(row.contact.kind==ContactKind::InfinitePlane) {
            const auto a_plane=bodies_[row.key.a].kind==BodyKind::InfinitePlane;
            const auto id=a_plane?row.key.b:row.key.a,plane=a_plane?row.key.a:row.key.b;
            const auto epoch=floor_epochs.find(id);
            if(epoch!=floor_epochs.end() && epoch->second.plane==plane)valid_floor_rows.insert(id);
        }
        for(auto it=floor_epochs.begin();it!=floor_epochs.end();)
            if(!bodies_[it->first].sleeping && !valid_floor_rows.contains(it->first))it=floor_epochs.erase(it);
            else ++it;''')
patch('            if(raw_voxel_neighbors[id]!=0)continue;','            if(raw_voxel_neighbors[id]!=0 || floor_epochs.contains(id))continue;')
patch('            if(!chosen_rows.empty()) {','''            if(!chosen_rows.empty()) {
                floor_epochs.emplace(id,FloorEpoch{p.id,d.map.revision(),p.map.revision()});''')
patch('    metrics.tick_ms=elapsed(tick_start);','''    floor_epochs_=std::move(floor_epochs);
    metrics.tick_ms=elapsed(tick_start);''')
patch('    baseline_.cache = cache_;','    baseline_.cache = cache_;\n    baseline_.floor_epochs = floor_epochs_;')
patch('    cache_ = baseline_.cache;','    cache_ = baseline_.cache;\n    floor_epochs_ = baseline_.floor_epochs;')
patch('    hashWord(hash,links_.size());','''    if(!floor_epochs_.empty()){
        hashWord(hash,0x464c4f4f5245504fULL);
        hashWord(hash,floor_epochs_.size());
        for(const auto& [id,e]:floor_epochs_) {
            hashWord(hash,id);hashWord(hash,e.plane);
            hashWord(hash,e.voxel_revision);hashWord(hash,e.plane_revision);
        }
    }
    hashWord(hash,links_.size());''')
patch('    b.angular_velocity += b.worldInverseInertia() * cross(point - b.position, j);','''    b.angular_velocity += b.worldInverseInertia() * cross(point - b.position, j);
    floor_epochs_.erase(id);''')
patch('    for (auto it = cache_.begin(); it != cache_.end();) {','''    floor_epochs_.erase(id);
    for (auto it = cache_.begin(); it != cache_.end();) {''')
patch('    if(narrowphase_executor_)bytes+=narrowphase_executor_->memoryBytes();','''    bytes+=(floor_epochs_.size()+baseline_.floor_epochs.size())*(sizeof(BodyId)+sizeof(FloorEpoch));
    if(narrowphase_executor_)bytes+=narrowphase_executor_->memoryBytes();''')
(stage/'world.cpp').write_text(s)
