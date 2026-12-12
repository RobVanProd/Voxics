#!/usr/bin/env python3
"""Isolate R5W's buffering without the AVX2 compiler flag or witness changes."""
import argparse
from pathlib import Path

from pair_capture import require,replace
from pair_report import sha
from pair_exact import link
from sample_variants import pack
from derivative_variants import variant

def plain(source):
    w=variant(source,True,False)
    start="SdfQuery CollisionShape::evaluateField("
    end="SdfQuery CollisionShape::evaluateScalar("
    code=replace(pack(source,False),'#include "derivative4.hpp"\n','')
    return replace(code,w[w.index(start):w.index(end)],source[source.index(start):source.index(end)])

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    require(sha(a.base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L")
    link(a.out.resolve(),plain((a.base/"collision.cpp").read_text()),a.base.resolve())
