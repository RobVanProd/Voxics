#!/usr/bin/env python3
"""Apply the post-solve survivor predicate unchanged, changing only the history layout and merge."""
import argparse
from pathlib import Path
import subprocess

from post_variants import generate
from row_capture import FLAGS,ROOT,HERE,OBJECTS,replace


def merged(code):
    i=code.index("        std::map<ContactKey,CachedImpulse> next_impulses;")
    j=code.index("        stopwatch.mark(2);",i)
    a=code.index("            const Body& a=bodies_[key.a]",i)
    b=code.index("                next_impulses.emplace(key,value);",a)
    test=code[a:b].strip()
    assert test.endswith(")")
    test=test.replace("if((","return (",1)[:-1]+";"
    c=code.index("            if(!bodies_[c.key.a].is_static",b)
    d=code.index("        }\n        solved_impulses=std::move(next_impulses);",c)
    return code[:i]+"""        fixed_sweeps::advance(solved_impulses,constraints,[&](const auto& key) {
            """+test+"""
        },[&](const auto& c) {
"""+code[c:d]+"""        });
"""+code[j:]


def build(target,mode,code):
    original=(HERE/"post_replay.cpp").read_text()
    if mode=="flat":
        original=replace(original,"using RowMap=std::map<ContactKey,CachedImpulse>;",
                         "using RowMap=fixed_sweeps::OrderedHistory<ContactKey,CachedImpulse>;")
    target.mkdir(parents=True)
    (target/"post_generated.hpp").write_text(code)
    (target/"main.cpp").write_text('#include "ordered_history.hpp"\n'+original)
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic",target/"main.cpp","build/world.o",*OBJECTS,
                    "-o",target/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode",choices=["hinted","flat"])
    p.add_argument("out",type=Path)
    a=p.parse_args()
    build(a.out.resolve(),a.mode,merged(generate("hybrid")))
