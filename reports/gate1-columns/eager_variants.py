#!/usr/bin/env python3
"""Consume derivatives carried by the value packet only after accepting an Armijo probe."""
import argparse
from pathlib import Path

from derivative_variants import variant
from pair_capture import require,replace
from pair_report import sha
from pair_exact import link


def eager(base,witness,reuse):
    text=variant(base,witness,False)
    if not witness:text='#include "derivative4.hpp"\n'+text
    # Same cell lookup and saturated fallback, plus a derivative packet
    # for the adaptive trial only. Keep initial scalar seed order untouched.
    start=text.index("    template<class F>\n    __attribute__((always_inline)) inline Trial scalar")
    end=text.index("    template<class F>\n    __attribute__((always_inline)) inline Slope slope",start)
    trial=replace(text[start:end],"Trial scalar(Vec3 p,","Trial line(Vec3 p,Vec3& carried,")
    j=trial.index("        double value=0;")
    k=trial.index("        value*=0.25*h;")
    trial=trial[:j]+"""        const auto packet=derivative4(base,f);
        double value=packet.scalar;
        carried=packet.gradient;
"""+trial[k:]
    trial=replace(trial,"++stats.scalar_field_probes;","++stats.full_field_probes;")
    text=text[:end]+trial+text[end:]
    start=text.index("    template<class F>\n    __attribute__((always_inline)) inline Slope slope")
    end=text.index("\n};",start)
    slope=replace(text[start:end],"Slope slope(Vec3 p,","Slope accepted(Vec3 p,Vec3 carried,")
    left=slope.index("        ++stats.sdf_queries;")
    right=slope.index("        g*=gradient_scale;")
    slope=slope[:left]+"""        const auto& f=t.f;
        Vec3 g=carried;
"""+slope[right:]
    if reuse:text=text[:end]+"\n"+slope+text[end:]
    anchor="\n                    const auto q=field.scalar(point,stats,scalar_query);"
    text=replace(text,anchor,"""
                    Vec3 carried{};
                    const auto q=field.line(point,carried,stats,scalar_query);""")
    if reuse:
        text=replace(text,"best=field.slope(point,q,stats,query);",
                     "best=field.accepted(point,carried,q,stats,query);")
    return text


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("mode",choices=["discard","line","combined"])
    a=p.parse_args()
    require(sha(a.base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L")
    source=(a.base/"collision.cpp").read_text()
    code=eager(source,a.mode=="combined",a.mode!="discard")
    link(a.out.resolve(),code,a.base.resolve(),isa=["-mavx2"])
