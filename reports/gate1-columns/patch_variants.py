#!/usr/bin/env python3
"""Fixed call screen for reciprocal placement, compiler inlining and explicit four-lane corners."""
from pathlib import Path
import argparse
from pair_capture import HERE,replace,require
from pair_exact import link
from pair_report import sha

PIN="bfee5bbc8c4075246a4beea57aa2f07e401cd73a68818e691d493f0227a82aee"
HEADER="bef187dafe6e92425d17dcb50b0b7d33f45fd9ad99006ceab673455f5929d470"


def source(text,modes):
    require(sha(HERE/"patch_field.hpp")==HEADER,"patch arithmetic changed")
    field=(HERE/"patch_field.hpp").read_text().removeprefix("#pragma once\n")
    if "hoist" in modes:
        field=replace(field,"    bool eligible;","""    bool eligible;
    // These expressions match the original Vec3 reciprocal and gradient
    // order. No switch from reciprocal multiplication to direct division.
    double reciprocal=1./spacing;
    double gradient_scale=.25*h/spacing;
    double central_scale=.25*h/(2*spacing);
    double cap=16*h-1e-12*h;""")
        field=replace(field,"const Vec3 u=p/spacing;","const Vec3 u=p*reciprocal;")
        field=replace(field,"g*=0.25*h/spacing;","g*=gradient_scale;")
        field=replace(field,"return sum*(0.25*h/(2*spacing));","return sum*central_scale;")
        field=replace(field,"value<=-16*h+1e-12*h || value>=16*h-1e-12*h","value<=-cap || value>=cap")
        text=replace(text,"        const double source_h=source.shape->voxelSize();",
                     "        const double source_h=source.shape->voxelSize(),inverse_h=1./source_h;")
        text=replace(text,"double alpha=1.0/source.shape->voxelSize();","double alpha=inverse_h;")
    for mode,signature in (("scalar","Trial scalar"),("slope","Slope slope")):
        if mode in modes:
            field=replace(field,"    "+signature,"    __attribute__((always_inline)) inline "+signature)
    if "packet" in modes:
        field+='#include "patch_packet.hpp"\n'
        head="            for(unsigned corner=0;corner<4;++corner) {"
        tail="            auto best=field.slope(best_point,seed,stats,query);"
        i=text.index(head,text.index("auto seed=field.scalar"))
        j=text.index(tail,i)
        before=text[i:j]
        text=text[:i]+"""            if(!fixed_work::packet(field,origin,edge_u,edge_v,best_point,best_u,best_v,seed,stats)) {
"""+'\n'.join("    "+q for q in before.splitlines())+"\n            }\n"+text[j:]
    return replace(text,'#include "patch_field.hpp"',field)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("folder",type=Path)
    p.add_argument("modes",nargs="*")
    a=p.parse_args()
    require(set(a.modes)<={"hoist","scalar","slope","packet","avx"},"unsupported option")
    require(sha(a.base/"collision.cpp")==PIN,"wrong projection baseline")
    text=source((a.base/"collision.cpp").read_text(),a.modes)
    flags=["-mavx2"] if set(a.modes)&{"packet","avx"} else []
    link(a.folder.resolve(),text,a.base.resolve(),isa=flags)
