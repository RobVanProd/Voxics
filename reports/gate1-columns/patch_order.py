#!/usr/bin/env python3
"""Vary the ordering of just one detached patch. No World solver edits."""
from hashlib import sha256
import sys

source = sys.stdin.buffer.read()
if sha256(source).hexdigest() != "5882b004c1df01c9a5c92daaead7837a8124b30e98725200e2021cd40c585c74":
    raise SystemExit("re-audit generated patch_math.hpp before diagnostic permutations")
source = source.decode("ascii")
needle = "        solveVelocities(constraints,"
if source.count(needle) != 1:
    raise SystemExit("ambiguous velocity insertion")
print(source.replace(needle, """
        // Honor input order within the replaced block, but no feature ID
        // changes: the successor still matches against the real cache.
        auto block=std::find_if(constraints.begin(),constraints.end(),[&](const Constraint& c) {
            return c.key.a==key.a && c.key.b==key.b;
        });
        for(unsigned i=0;i<selection.count;++i) {
            auto found=std::find_if(block,constraints.end(),[&](const Constraint& c) {
                return c.key.a==key.a && c.key.b==key.b && c.key.feature==selection.contacts[i].feature_id;
            });
            if(found==constraints.end())throw std::runtime_error("row permutation");
            std::iter_swap(block++,found);
        }
"""+needle), end="")
