#!/usr/bin/env python3
"""Build a detached census or section timers; neither is linked into a working World."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess

from pair_capture import FLAGS, OBJECTS, HERE, ROOT, replace, require


def census(text):
    p = "pair_profile::"
    text = replace(text, "        const auto query=[&](Vec3 target_point) {",
                   "        pair_profile::Direction seen;\n"
                   "        auto label=pair_profile::Vertex;\n"
                   "        const auto query=[&](Vec3 target_point) {")
    for kind in ["Field", "Scalar"]:
        anchor = "const SdfQuery q=target.shape->evaluate"+kind+"(target_point);"
        text = replace(text, anchor, anchor+"\n            pair_profile::log(seen,label,target_point,q);")
    for tag, anchor in [("Center", "SdfQuery seed=scalar_query(best_point);"),
                        ("Corner", "const SdfQuery q=scalar_query(point);"),
                        ("Seed", "SdfQuery best=query(best_point);"),
                        ("Line", "const SdfQuery q=scalar_query(point);"),
                        ("Descent", "best=query(point);best_u=u;"),
                        ("Final", "emit({position,id,mask},target_point,query(target_point));")]:
        if tag in ("Corner", "Line"):
            i = text.index("for(const SurfacePatch& patch:source.shape->surfacePatches())")
            left, right = text[:i], text[i:]
            require(right.count(anchor) == 2, "corner and line probes")
            anchor = ("                " if tag == "Corner" else "                    ")+anchor
            right = replace(right, "\n"+anchor, "\n                    label="+p+tag+";\n"+anchor)
            text = left+right
        else:
            text = replace(text, anchor, "label="+p+tag+";"+anchor)
    anchor = "SdfQuery q=target.shape->projectInside(target_point,raw);"
    return replace(text, anchor, anchor+"\n            pair_profile::log(seen,label==pair_profile::Vertex?"
                   "pair_profile::ProjectVertex:pair_profile::ProjectFinal,target_point,q);")


def timed(text, exits):
    anchor = "for(const SurfaceSampleGroup& group:source.shape->surfaceGroups())"
    text = replace(text, anchor, "const auto prp_t0=pair_profile::Clock::now();\n        "+anchor)
    anchor = "        // Local projected descent over an exposed rectangle"
    text = replace(text, anchor, "        pair_profile::sample_ns+=pair_profile::ns(prp_t0);\n"
                   "        const auto prp_t1=pair_profile::Clock::now();\n"+anchor)
    anchor = "    };\n    directional(a,b,false);"
    text = replace(text, anchor, "        pair_profile::patch_ns+=pair_profile::ns(prp_t1);\n"+anchor)
    anchor = "return reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);"
    text = replace(text, anchor, "const auto prp_t2=pair_profile::Clock::now();\n"
                   "    auto result="+anchor[7:]+"\n    pair_profile::reduce_ns+=pair_profile::ns(prp_t2);\n"
                   "    return result;")
    if exits:
        anchor = "SdfQuery q=target.shape->projectInside(target_point,raw);"
        text = replace(text, anchor, """const bool inside=raw.field_value<0;
            const auto exit_start=inside?pair_profile::Clock::now():pair_profile::Stamp{};
            """+anchor+"""
            if(inside) {
                pair_profile::exit_ns+=pair_profile::ns(exit_start);
                ++pair_profile::exit_calls;
            }""")
    return text


def build(folder, mode):
    source = ROOT/"src/collision.cpp"
    require(sha256(source.read_bytes()).hexdigest() == "12cff5188b8823f2af446adde9b7f6715ba9843c9015842acaefd52a0eeae28c",
            "collision source changed")
    folder.mkdir(parents=True)
    kernel = source.read_text()
    if mode != "reference":
        kernel = census(kernel) if mode == "census" else timed(kernel, mode == "exits")
    implementation = folder/"collision.cpp"
    implementation.write_text('#include "pair_profile.hpp"\n'+kernel)
    runner = folder/"replay.cpp"
    runner.write_text('#include "pair_profile.hpp"\n'+replace((HERE/"pair_replay.cpp").read_text(),
                      "    run(batch,raw);", "    run(batch,raw);\n    pair_profile::finish();"))
    others = [name for name in OBJECTS if name != "build/collision.o"]
    subprocess.run([*FLAGS, runner, implementation, *others, "build/world.o", "-o", folder/"run"],
                   cwd=ROOT, check=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=["reference", "census", "timed", "exits"])
    p.add_argument("folder", type=Path)
    args = p.parse_args()
    build(args.folder.resolve(), args.mode)
