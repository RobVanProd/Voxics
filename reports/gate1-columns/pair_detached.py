#!/usr/bin/env python3
"""Detached query variants for exact comparison on the R4B call tape. No alternative runs in World."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
import pair_field
from pair_capture import FLAGS, ROOT, HERE, replace, require

PINS = {"src/collision.cpp": "12cff5188b8823f2af446adde9b7f6715ba9843c9015842acaefd52a0eeae28c",
        "src/manifold.cpp": "0139f5ab92baf7a75e4ec85e800e82267a4b9c73b7ea7ae09d98a64101f0ea2e",
        "include/voxics/collision.hpp": "8ae994b04ec06c93c3c4a7dbd8f882394c93b30ec4b41c5528938cfc3ed1ac07",
        "include/voxics/math.hpp": "5946da16d96f5dd74c405e0951eadfc9f139e2b340b5db28209b710ffdb5dcd6"}


def alias(text):
    anchor = "        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups())"
    text = replace(text, anchor, "        fixed_work::SampleAliases aliases(source.shape->dimensions_);\n"+anchor)
    anchor = "                emit(sample,target_point,query(target_point));"
    text = replace(text, anchor, """                const auto count=candidates.size(),recoveries=stats.compatible_exit_recoveries;
                emit(sample,target_point,query(target_point));
                if(candidates.size()!=count && stats.compatible_exit_recoveries==recoveries)
                    aliases.remember(sample,candidates.size());""")
    anchor = "            const Vec3 target_point=relative.apply(position);"
    text = replace(text, anchor, """            if(u_edge && v_edge) {
                const auto du=aliases.stride[edge_axis(patch.edge_u)],dv=aliases.stride[edge_axis(patch.edge_v)];
                const auto key=patch.feature_id+(best_u==1?du:-du)+(best_v==1?dv:-dv);
                if(aliases.copy(candidates,reverse,position,key,id,mask))continue;
            } else if(best_u==0.5 && best_v==0.5 &&
                      aliases.copy(candidates,reverse,position,patch.feature_id,id,mask))continue;
"""+anchor)
    return '#include "sample_alias.hpp"\n'+text


def table(text):
    first = "    std::unordered_multimap<std::uint64_t,std::size_t> geometry_indices;"
    last = "    stats.duplicate_contacts+=raw_candidates.size()-candidates.size();"
    before, mid = text.split(first)
    mid, after = mid.split(last)
    fallback = "\n".join("    "+line for line in (first+mid).splitlines())
    return before+"""    // At most 1/2 load; exact comparisons resolve collisions. The general
    // path still handles arbitrary bucket sizes in the same insertion order.
    if(raw_candidates.size()<=256) {
        std::array<std::uint16_t,512> slots{};
        for(const Contact& contact:raw_candidates) {
            const auto h=geometryHash(contact)*0x9e3779b97f4a7c15ULL;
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
"""+fallback+"\n    }\n"+last+after


def select(text):
    text = replace(text, "        for(auto& indices:group.classes)std::stable_sort(indices.begin(),indices.end(),depth_order);",
                   """        for(auto& indices:group.classes)if(indices.size()>1) {
            const auto minimum=std::min_element(indices.begin(),indices.end(),depth_order);
            std::rotate(indices.begin(),minimum,minimum+1);
        }""")
    text = replace(text, "                // Only this priority class competes for the next extremum.",
                   """                const Point2 p0=plane_point(group.selected[0]);
                const Point2 p1=group.count>1?plane_point(group.selected[1]):Point2{};
                const Point2 p2=group.count>2?plane_point(group.selected[2]):Point2{};
                const double area=group.count>2?std::abs(cross2(p0,p1,p2))*.5:0;
                // Only this priority class competes for the next extremum.""")
    text = replace(text, "const Point2 point=plane_point(index),p0=plane_point(group.selected[0]);",
                   "const Point2 point=plane_point(index);")
    text = replace(text, "std::abs(cross2(p0,plane_point(group.selected[1]),point));",
                   "std::abs(cross2(p0,p1,point));")
    text = replace(text, """                    else score=hullArea({p0,plane_point(group.selected[1]),plane_point(group.selected[2]),point})
                        -std::abs(cross2(p0,plane_point(group.selected[1]),plane_point(group.selected[2])))*.5;
                    if(score>best){best=score;selected=index;}""",
                   """                    else score=hullArea({p0,p1,p2,point})-area;
                    // Rotate just the first stable depth minimum. All remaining
                    // ties use depth then feature then original insertion order.
                    if(score>best || (score==best && selected!=std::numeric_limits<std::size_t>::max()
                                      && depth_order(index,selected))){best=score;selected=index;}""")
    return text


def kernel(folder, modes):
    for name, pin in PINS.items():
        require(sha256((ROOT/name).read_bytes()).hexdigest() == pin, "source pin "+name)
    folder.mkdir(parents=True)
    collision = (ROOT/"src/collision.cpp").read_text()
    manifold = (ROOT/"src/manifold.cpp").read_text()
    if "alias" in modes:
        collision = alias(collision)
    if "table" in modes:
        manifold = table(manifold)
    if "select" in modes:
        manifold = select(manifold)
    if "address" in modes:
        collision = pair_field.address(collision)
    if "patch" in modes:
        collision = pair_field.patch(collision)
    if "central" in modes:
        collision = pair_field.central(collision)
    kernel_objects = []
    for name, text in [("collision",collision), ("manifold",manifold)]:
        source = folder/(name+".cpp")
        source.write_text(text)
        obj = folder/(name+".o")
        isa = ["-mavx2"] if "avx2" in modes and name=="collision" else []
        subprocess.run([*FLAGS, *isa, "-c", source, "-o", obj], cwd=ROOT, check=True)
        kernel_objects.append(obj)
    objects = ["build/"+k+".o" for k in ("brickmap", "plane", "world", "narrowphase_executor")]
    alt = ["-DPRP_ALTERNATIVE_WORK"] if set(modes).intersection({"alias","patch"}) else []
    subprocess.run([*FLAGS,*alt,HERE/"pair_replay.cpp",*kernel_objects,*objects,"-o",folder/"run"],
                   cwd=ROOT, check=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("modes", nargs="*", choices=["alias","table","select","address","central","avx2","patch"])
    args=p.parse_args()
    kernel(args.folder.resolve(), args.modes)
