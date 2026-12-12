#!/usr/bin/env python3
"""Plan or emit a read-only stock observer. The mask never feeds the solver."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

import numpy as np

import balance_tree as trees
import frozen_sweeps as fs
from verify import require


def eligible(b, r):
    if not 2 <= len(b) <= 6 or len(r) != 4*len(b):
        return False
    ids = list(map(int, b[:, 0]))
    edges = list(trees.order(ids, r))
    if len({parent for parent, *_ in edges}) != len(b):
        return False  # branch, not a chain
    if not all(len(idx) == 4 and r[idx, 15].sum() > 0 for _, _, idx, _ in edges):
        return False
    speed = b[:, 2:5]+[0., fs.G*fs.H, 0.]
    twice_k = (speed*speed).sum(axis=1)+(b[:, 5:8]*b[:, 8:11]).sum(axis=1)/b[:, 1]
    return bool(np.all(twice_k <= 2*fs.G*trees.SLOP))


def schedule(directory):
    counts = Counter()
    for (t, s, ids), b, r in trees.stream(directory, counts):
        if eligible(b, r):
            # Only the detached fixture driver needs the particular shape
            # selection below. Fail if the stock result is not a column.
            require(ids == tuple(range(ids[0], ids[0]+36*len(ids), 36)), "unhandled shape set")
            yield (t, s, ids)
    require(counts["groups"] == 19550 and counts["rooted"] == 16687, "coverage")


def observer():
    raw = subprocess.check_output([sys.executable, Path(__file__).with_name("peak_copy.py")])
    require(sha256(raw).hexdigest() == "8796559d53ad321c92ce6de4a3010654a4d3e074682ccf5677bbf474c9c8c0ba",
            "re-audit taps")
    source = raw.decode("ascii")

    def change(old, new):
        nonlocal source
        require(source.count(old) == 1, "observer marker: "+old)
        source = source.replace(old, new)

    change("const bool tracing=tick_+1==31 || tick_+1==33 || tick_+1==34;", r"""
        static const auto trace_plan=[]{
            std::array<std::array<bool,217>,1440> p{};
            unsigned tick,s,n,id;
            while(std::cin>>tick>>s>>n) {
                if(!tick || tick>360 || s>=4 || n>6 || n<2)throw std::runtime_error("bad probe interval");
                auto& which=p[(tick-1)*4+s];
                for(unsigned i=0;i<n;++i) {
                    if(!(std::cin>>id) || !id || id>216 || which[id])throw std::runtime_error("bad probe id");
                    which[id]=true;
                }
                which[0]=true;
            }
            return p;
        }();
        if(bodies_.size()!=217)throw std::runtime_error("wrong fixture");
        const auto& keep=trace_plan.at(tick_*4+substep);
        const bool tracing=keep[0];
    """)
    change("for(const Body& b:bodies_)if(!b.is_static) {\n                const auto q=b.orientation;",
           "for(const Body& b:bodies_)if(!b.is_static && keep.at(b.id)) {\n                const auto q=b.orientation;")
    change("                const auto R=rotationMatrix(b.orientation);\n                const auto I=R*b.inertia_local",
           "                if(!keep.at(b.id))continue;\n                const auto R=rotationMatrix(b.orientation);\n"
           "                const auto I=R*b.inertia_local")
    change("for(const auto& b:bodies_)if(!b.is_static)\n                record('Y')",
           "for(const auto& b:bodies_)if(!b.is_static && keep.at(b.id))\n                record('Y')")
    for tag in "FLJ":
        prefix = "            " if tag == "J" else "                "
        marker = prefix+f"record('{tag}')"
        change(marker, prefix+"if(!keep.at(c.key.b))continue;\n"+marker)
    start = source.index("                if(tracing)\n                    record('U')")
    end = source.index("                ++metrics.position_correction_count;", start)
    # Skip U/D observer output, not the solver's active check.
    require(source[start:end].count("if(!delta.active)continue;") == 1 and
            source[start:end].count("record('D')") == 1 and source[start:end].count(";") == 8, "position hook")
    source = source[:start]+"                if(!delta.active)continue;\n"+source[end:]
    print(source, end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mask", type=Path, help="balance capture directory")
    args = parser.parse_args()
    if args.mask:
        for t, s, ids in schedule(args.mask):
            print(t, s, len(ids), *ids)
    else:
        observer()
