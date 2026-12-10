"""Generate local phase-probe source copies; never rewrite engine files."""
import sys
from pathlib import Path
root,out=map(Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)

def transform(path,edits):
    s=(root/path).read_text()
    for a,b in edits:
        assert s.count(a)==1,(path,a)
        s=s.replace(a,b)
    (out/Path(path).name).write_text('#include "phase.hpp"\n'+s)

transform("src/lab/live_split.cpp",[
    ("    if (analyzeConnectivity(parent.map).islands.size() != 1)",
     """    const bool connected=[&] {
        phase::Timer pre(&phase::Counts::preconnect);
        const auto initial=analyzeConnectivity(parent.map);
        if(phase::active){phase::active->initial_bricks=initial.active_bricks;phase::active->initial_bonds=initial.face_bonds;}
        return initial.islands.size()==1;
    }();
    if (!connected)"""),
    ("    BrickMap retained = parent.map;", "    phase::Timer map_copy(&phase::Counts::map_copy);\n    BrickMap retained = parent.map;"),
    ("    retained.setVoxel(voxel, 0);", """    map_copy.stop();
    phase::Timer connector(&phase::Counts::connector_write);
    retained.setVoxel(voxel, 0);
    connector.stop();"""),
    ("    for (const auto& f : fragments) if (!f.anchored_cells)",
     "    phase::Timer remove(&phase::Counts::remove);\n    for (const auto& f : fragments) if (!f.anchored_cells)"),
    ("    const auto mass = retained.massProperties();",
     "    remove.stop();\n    phase::Timer mass_check(&phase::Counts::retained_mass);\n    const auto mass = retained.massProperties();\n    mass_check.stop();"),
    ("    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;",
     "    phase::Timer field(&phase::Counts::retained_field);\n    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;"),
    ("    // Copy for failure atomicity, as in the original one-source path.",
     "    field.stop();\n    // Copy for failure atomicity, as in the original one-source path."),
    ("    World staged = world;",
     "    phase::Timer stage_copy(&phase::Counts::stage_copy);\n    World staged = world;\n    stage_copy.stop();\n    phase::Timer handoff(&phase::Counts::handoff);"),
])
transform("src/lab/fragments.cpp",[
    ("    const auto topology=analyzeConnectivity(source,anchors);",
     """    phase::Timer topology_timer(&phase::Counts::postconnect);
    const auto topology=analyzeConnectivity(source,anchors);
    topology_timer.stop();
    if(phase::active){phase::active->post_bricks=topology.active_bricks;phase::active->post_bonds=topology.face_bonds;}"""),
    ("        auto lo=island.cells.front(),hi=lo;",
     """        const bool probe_anchor=island.anchored_cells!=0;
        if(phase::active)(probe_anchor?phase::active->anchor_cells:phase::active->loose_cells)+=island.cells.size();
        phase::Timer bounds(probe_anchor?&phase::Counts::anchor_bounds:&phase::Counts::loose_bounds);
        auto lo=island.cells.front(),hi=lo;"""),
    ("        const bool anchor=island.anchored_cells!=0;","        bounds.stop();\n        const bool anchor=island.anchored_cells!=0;"),
    ("        if(anchor&&omit_anchor_map) {", """        if(anchor&&omit_anchor_map) {
            phase::Timer guard(&phase::Counts::anchor_guard);
            if(phase::active)phase::active->guard_cells+=island.cells.size();"""),
    ("        BrickMap map(hi-lo+IVec3{1,1,1},h,palette);",
     """        phase::Timer crop(anchor?&phase::Counts::anchor_crop:&phase::Counts::loose_crop);
        BrickMap map(hi-lo+IVec3{1,1,1},h,palette);"""),
    ("        const Transform child{pose.apply(Vec3{lo.x*h,lo.y*h,lo.z*h}),pose.rotation};\n        const Vec3 velocity=checkedVelocity(child,map.massProperties().center,motion);",
     """        crop.stop();
        if(phase::active){
            const auto& diag=map.diagnostics();
            if(anchor){
                phase::active->anchor_writes+=diag.voxel_mutations;
                phase::active->anchor_surface+=diag.surface_voxel_tests;
                phase::active->anchor_moments+=diag.moment_updates;
                phase::active->anchor_bytes+=map.memoryBytes();
            }else phase::active->loose_writes+=diag.voxel_mutations;
        }
        phase::Timer mass(anchor?&phase::Counts::anchor_mass:&phase::Counts::loose_mass);
        const auto mass_properties=map.massProperties();
        mass.stop();
        phase::Timer validate(anchor?&phase::Counts::anchor_validate:&phase::Counts::loose_validate);
        const Transform child{pose.apply(Vec3{lo.x*h,lo.y*h,lo.z*h}),pose.rotation};
        const Vec3 velocity=checkedVelocity(child,mass_properties.center,motion);"""),
    ("        result.push_back({lo,std::move(map),child,velocity,motion.angular_velocity,island.anchored_cells});",
     "        validate.stop();\n        result.push_back({lo,std::move(map),child,velocity,motion.angular_velocity,island.anchored_cells});"),
])
transform("src/world.cpp",[
    ("    const MassProperties m = map.massProperties();",
     "    phase::Timer mass_check(&phase::Counts::child_live_mass);\n    const MassProperties m = map.massProperties();\n    mass_check.stop();"),
    ("    b.shape = prepared?std::move(prepared):std::make_shared<CollisionShape>(b.map,field_build);",
     "    phase::Timer field(&phase::Counts::child_field);\n    b.shape = prepared?std::move(prepared):std::make_shared<CollisionShape>(b.map,field_build);\n    field.stop();"),
])
