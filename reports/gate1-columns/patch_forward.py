#!/usr/bin/env python3
"""Emit two analysis-only translation units to propagate a subset hypothesis.

'world' adds two read-only observation sites to stock. 'driver' extends
patch_sets.cpp with cache seeding and one unmodified four-substep step.
"""
import argparse
from hashlib import sha256
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("unit", choices=("world", "driver"))
what = p.parse_args().unit
root = Path(__file__).resolve().parents[2]
if what == "world":
    src = (root/"src/world.cpp").read_bytes()
    expected = "95b4d9cee43eb5d7e5caf96a4921f1f5bf56da3b2d13842115012a44e01d97a7"
else:
    src = Path(__file__).with_name("patch_sets.cpp").read_bytes()
    expected = "36db26f8cc08d75aaca7c5deec1285ad1ce335310b6d86b26ed52f0b6c67119b"
if sha256(src).hexdigest() != expected:
    raise SystemExit("re-audit observation sites: "+what)
source = src.decode("ascii")


def insert(before, text):
    global source
    if source.count(before) != 1:
        raise SystemExit("ambiguous forward observer: "+before)
    source = source.replace(before, text+before)


if what == "world":
    insert("StepMetrics World::step()", """
namespace forward_observer {
void solved(unsigned,BodyId,BodyId,const Contact&,double,Vec3);
void pose(unsigned,const World&);
}
""")
    insert("        std::map<ContactKey,CachedImpulse> next_impulses;", """
        for(const auto& row:constraints)
            forward_observer::solved(substep,row.key.a,row.key.b,row.contact,row.normal_impulse,row.tangent);
""")
    insert("        if(substep+1==config_.substeps)final_rows", """
        forward_observer::pose(substep,*this);
""")
else:
    insert("namespace {\nusing Access=", '#include "patch_forward.hpp"\n')
    insert("        for(unsigned i=1;i<n;++i)states[i][0].set(bodies[i]);", """
        if(stock)world.captureBaseline();
        world.resetBaseline();
""")
    insert("        std::vector<double> travel(n);", """
        Cycle5CacheTestAccess::seed(world,rows);
""")
    marker = "        std::cout<<'\\n';\n    }\n};"
    if source.count(marker) != 1:
        raise SystemExit("ambiguous trial end")
    source = source.replace(marker, """        std::cout<<'\\n';
        forward_observer::follow(world,3-substep);
    }
};""")
print(source, end="")
