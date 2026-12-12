#!/usr/bin/env python3
"""R6G. Trace the missed SAT pair in stock/R4B, preserving unselected fixture draws."""
import argparse
from pathlib import Path
import os
import subprocess
from pair_capture import ROOT,HERE,FLAGS,OBJECTS,HORIZON_PIN,require,replace
from pair_report import sha
from transfer_seeds import SEEDS,MODES

# Pairs chosen in the recorded results, not used by the solve or to admit a patch.
CASES={"miss":(SEEDS[1],113,149),"near":(SEEDS[5],137,173),"source":(0x564f5849,137,173)}
PIN="4436a8e62065cf399445c75093d6f27fad7c04a3e52bca60e30118374b580992"


def copy():
    src=ROOT/"src/world.cpp"
    require(sha(src)==HORIZON_PIN,"unexpected World")
    text=src.read_text()
    intro="    transfer_audit::Observer audit(tick_+1);\n"
    before="    const auto discover=[&](unsigned substep) {"
    text=replace(text,before,intro+before)
    text=replace(text,"collide(view_a,view_b,discovery_margin,stats,margin,nullptr,history_view)",
                 "collide(view_a,view_b,discovery_margin,stats,margin,audit.buffer(a.id,b.id),history_view)")
    for old,hook in (
        ("        auto constraints=discover(substep);","        audit.raw.clear();"),
        ("        if(config_.research_contact_blocks)\n            contact_dispatch::initialize",
         "        audit.bodies('G',substep,bodies_);"),
        ("        solveVelocities(constraints,","        audit.values('S',substep,constraints);"),
        ("        std::map<ContactKey,CachedImpulse> next_impulses;",
         "        audit.values('J',substep,constraints);\n        audit.bodies('V',substep,bodies_);")):
        text=replace(text,old,hook+"\n"+old)
    for old,hook in (
        ("        auto constraints=discover(substep);",
         "        audit.bodies('B',substep,bodies_);\n        audit.discover(substep,constraints,solved_impulses);"),
        ("        metrics.solver_ms+=elapsed(velocity_start);","        audit.bodies('I',substep,bodies_);"),
        ("            metrics.solver_ms+=elapsed(position_start);",
         "            audit.bodies(iteration==0?'P':'Q',substep,bodies_);")):
        text=replace(text,old,old+"\n"+hook)
    return '#include "transfer_audit.hpp"\n'+text


def observer():
    path=HERE/"observe.cpp"
    require(sha(path)==PIN,"observer")
    text=replace(path.read_text(),"Rng rng{0x564f5849U};",'Rng rng{transfer_audit::parameter("VPRP_SEED")};')
    text=replace(text,"constexpr Selection cases[]={","const Selection cases[]={")
    text=replace(text,'{"full",0,0,6,360}',
                 '{"full",0,0,6,34},{"one",int(transfer_audit::parameter("VPRP_ROOT")),0,6,34}')
    return '#include "transfer_audit.hpp"\n'+text


def run(d):
    d.mkdir(parents=True)
    (d/"world.cpp").write_text(copy())
    (d/"observe.cpp").write_text(observer())
    subprocess.run([*FLAGS,d/"world.cpp",d/"observe.cpp",*OBJECTS,"-o",d/"trace"],cwd=ROOT,check=True)
    for case,(seed,a,b) in CASES.items():
        require(b-a==36,"cases no longer same-column")
        for mode in MODES:
            for name in ("full","one"):
                env=dict(os.environ,VPRP_TICK="34",VPRP_A=str(a if name=="full" else 1+(a-1)//36),
                         VPRP_B=str(b if name=="full" else 1+(b-1)//36),VPRP_SEED=str(seed),
                         VPRP_ROOT=str(1+(a-1)%36))
                stem=f"{case}-{mode}-{name}"
                with (d/(stem+".trace")).open("xb") as t,(d/(stem+".events")).open("xb") as e:
                    subprocess.run([d/"trace",name,"4",*(["--research-load-horizon"] if mode=="horizon" else [])],
                                   stdout=t,stderr=e,env=env,check=True)
                print(stem,sha(d/(stem+".events")),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder.resolve())
