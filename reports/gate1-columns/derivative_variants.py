#!/usr/bin/env python3
"""Isolated AVX2 experiment; preserve each original scalar summation order."""
import argparse
from pathlib import Path

from pair_capture import require
from pair_report import sha
from pair_exact import link


def variant(code,witness,slope):
    if witness:
        start=code.index("    double value=0;\n    Vec3 grad{},central{};",code.index("SdfQuery CollisionShape::evaluateField"))
        end=code.index("    value*=0.25*h_;",start)
        code=code[:start]+"""    const auto* nodes=values.data()+local.x+12*local.y+144*local.z;
    const auto field=fixed_work::derivative4(nodes,f);
    double value=field.scalar;
    Vec3 grad=field.gradient,central{};
"""+code[end:]
    if slope:
        start=code.index("        Vec3 g{};",code.index(" inline Slope slope("))
        end=code.index("        g*=gradient_scale;",start)
        code=code[:start]+"""        Vec3 g=derivative4(t.base,f).gradient;
"""+code[end:]
    return ('#include "derivative4.hpp"\n' if witness or slope else '')+code


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("mode",choices=["flag","witness","slope","both"])
    a=p.parse_args()
    require(sha(a.base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L")
    source=(a.base/"collision.cpp").read_text()
    code=variant(source,a.mode in ("witness","both"),a.mode in ("slope","both"))
    link(a.out.resolve(),code,a.base.resolve(),isa=["-mavx2"])
