#!/usr/bin/env python3
"""Detached suppression of proven noncanonical duplicates, plus storage controls."""
import argparse
from pathlib import Path
import subprocess
from pair_capture import replace, require, FLAGS, HERE, ROOT
from pair_exact import link
from pair_report import sha

def suppressed(collision,manifold):
    collision='#include "compact_alias.hpp"\n'+collision
    collision=replace(collision,"    std::vector<Contact> candidates;","""    std::vector<Contact> candidates;
    std::size_t skipped=0;""")
    collision=replace(collision,"fixed_work::SampleAliases aliases(","fixed_work::CompactAliases aliases(")
    for key in ("key","patch.feature_id"):
        original="aliases.copy(candidates,reverse,position,"+key+",id,mask)"
        collision=replace(collision,original,
                  "aliases.add(candidates,reverse,position,"+key+",id,mask,candidates_out!=nullptr,skipped)")
    collision=replace(collision,"stats.candidate_contacts+=candidates.size();",
                      "stats.candidate_contacts+=candidates.size()+skipped;")
    collision=replace(collision,"return reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);",
                   "return fixed_work::reducePrepared(candidates,a.transform,stats,std::min(priority_margin,margin),history,skipped);")
    start=manifold.index("ContactManifold reduceContacts(")
    stop=manifold.index(" {",start)
    signature=manifold[start:stop]
    implementation=signature.replace("reduceContacts(","fixed_work::reducePrepared(")
    require(implementation.endswith("history)"),"unexpected signature")
    manifold='#include "compact_alias.hpp"\n'+manifold[:start]+implementation[:-1]+",std::size_t known)"+manifold[stop:]
    manifold=replace(manifold,"stats.duplicate_contacts+=raw_candidates.size()-candidates.size();",
                      "stats.duplicate_contacts+=raw_candidates.size()-candidates.size()+known;")
    manifold=replace(manifold,"} // namespace voxics",signature+""" {
    return fixed_work::reducePrepared(raw_candidates,ta,stats,priority_margin,history,0);
}
} // namespace voxics""")
    return collision,manifold

def build(base,d,modes):
    require(sha(base/"manifold.cpp")=="1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f",
            "not the R5I reducer")
    collision=(base/"collision.cpp").read_text()
    require('#include "patch_packet.hpp"' not in collision,"use generic build")
    reduction=None
    if "suppress" in modes:collision,reduction=suppressed(collision,(base/"manifold.cpp").read_text())
    if "reserve" in modes:
        collision=replace(collision,"    candidates.reserve(64);","    candidates.reserve(128);")
    link(d,collision,base,reduction)

def test(root,order):
    fixture=replace((HERE/"pair_falsify.cpp").read_text(),".05*h,&w,hints);",".05*h,nullptr,hints);")
    fixture=replace(fixture,"                if(!reverse)hist.previous=m;",
                    '                demand(w.empty(),"no raw output");\n                if(!reverse)hist.previous=m;')
    path=root/"suppression_challenge.cpp"
    path.write_text(fixture)
    obj=root/"no_raw.o"
    subprocess.run([*FLAGS,"-c",path,"-o",obj],check=True,cwd=ROOT)
    names=[]
    for name in order:
        d=root/name
        binary=d/"no_raw"
        subprocess.run([*FLAGS,obj,d/"collision.o",d/"manifold.o","build/brickmap.o",
                        "build/narrowphase_executor.o","-o",binary],check=True,cwd=ROOT)
        target=d/"no_raw.bin"
        subprocess.run([binary,target],check=True,cwd=ROOT)
        if names:
            subprocess.run(["cmp",names[0],target],check=True)
        names.append(target)
        print(name,sha(target),target.stat().st_size,flush=True)

def census(d):
    text=(d/"suppress/collision.cpp").read_text()
    site="    stats.candidate_contacts+=candidates.size()+skipped;"
    code=replace(text,site,site+r"""
    struct Sum {
        std::size_t physical{},logical{},elided{},affected{},max_elided{},passed64{},passed128{};
        ~Sum(){std::cerr<<"physical="<<physical<<" logical="<<logical<<" elided="<<elided
                <<" affected="<<affected<<" max="<<max_elided<<" changed64="<<passed64
                <<" changed128="<<passed128<<'\n';}
    };
    static Sum sum;
    const auto n=candidates.size();
    sum.physical+=n;sum.logical+=n+skipped;sum.elided+=skipped;
    sum.affected+=skipped>0;sum.max_elided=std::max(sum.max_elided,skipped);
    sum.passed64+=n<=64 && n+skipped>64;
    sum.passed128+=n<=128 && n+skipped>128;""")
    dest=d/"census"
    link(dest,'#include <iostream>\n'+code,d/"suppress")
    with (dest/"fixed.out").open("w") as f:
        subprocess.run([dest/"run","build/r5/export","timed"],stdout=f,check=True,cwd=ROOT)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    s=p.add_subparsers(required=True,dest="cmd")
    b=s.add_parser("build");b.add_argument("base",type=Path);b.add_argument("d",type=Path)
    b.add_argument("modes",nargs="+",choices=("reserve","suppress"))
    t=s.add_parser("transfer");t.add_argument("root",type=Path);t.add_argument("order",nargs="+")
    s.add_parser("census").add_argument("d",type=Path)
    a=p.parse_args()
    if a.cmd=="build":build(a.base.resolve(),a.d.resolve(),a.modes)
    elif a.cmd=="transfer":test(a.root.resolve(),a.order)
    else:census(a.d.resolve())
