#!/usr/bin/env python3
"""Read-only extra-seed wake, support and quiet-test receipts, with untouched solver paths."""
import argparse
import os
from pathlib import Path
import subprocess

from pair_capture import ROOT,HERE,FLAGS,OBJECTS,HORIZON_PIN,require,replace
from pair_report import sha
from transfer_seeds import SEEDS,MODES
from transfer_audit import PIN

DISPATCH="cd54bf55263785414f9cab449599057b35426d4aefc521fdcd3f892c3fd60552"
CASES=(4,7,1)

JOB=r"""
        {
            const auto& first=rows[job.indices[0]].key;
            std::clog<<"J "<<first.a<<' '<<first.b<<' '<<job.indices.size()<<' '
                     <<job.turnover<<' '<<job.attempted<<' '<<unsigned(job.result)<<'\n';
        }
"""

PATCH=r"""
        for(const auto& b:bodies_)if(!b.is_static && !b.sleeping) {
            const auto r=rotationMatrix(b.orientation);
            const auto energy=b.mass*lengthSquared(b.linear_velocity-config_.gravity*h)
                              +dot(b.angular_velocity,(r*b.inertia_local*transpose(r))*b.angular_velocity);
            std::clog<<"A "<<b.id<<' '<<energy/(2*length(config_.gravity)*config_.penetration_slop_m*b.mass)<<'\n';
        }
        const auto logPatch=[&](bool solved) {
            for(std::size_t i=0,j;i<constraints.size();i=j) {
                const auto& r=constraints[i];const auto a=r.key.a,b=r.key.b;
                auto lo=r.contact.separation,hi=lo;
                unsigned n=0,positive=0;double sum=0;
                for(j=i;j<constraints.size();++j) {
                    const auto& c=constraints[j];
                    if(c.key.a!=a || c.key.b!=b)break;
                    lo=std::min(lo,c.contact.separation);hi=std::max(hi,c.contact.separation);
                    positive+=c.restitution_target!=0;
                    n+=c.normal_impulse>0;sum+=c.normal_impulse;
                }
                if(solved)std::clog<<"S "<<a<<' '<<b<<' '<<sum<<'\n';
                else std::clog<<"P "<<a<<' '<<b<<' '<<j-i<<' '<<lo<<' '<<hi<<' '<<positive
                              <<' '<<n<<' '<<sum<<'\n';
            }
        };
        logPatch(false);
"""

QUIET=r"""
        if(!b.sleeping) {
            std::clog<<"Q "<<b.id<<' '<<sleep_uf.root(b.id)<<' '<<speed<<' '<<angular
                     <<' '<<correction_speed<<' '<<correction_angular<<' '<<body_penetration[b.id]
                     <<' '<<discovery_penetration[b.id]<<' '<<envelope_valid_tick[b.id]
                     <<' '<<supported[sleep_uf.root(b.id)]<<' '<<quiet<<' '<<b.sleep_timer<<'\n';
        }
"""

def sources(d):
    path=ROOT/"src/world.cpp"
    dispatch=ROOT/"src/research/contact_dispatch.hpp"
    driver=HERE/"observe.cpp"
    require([sha(p)for p in (path,dispatch,driver)]==[HORIZON_PIN,DISPATCH,PIN],"unreviewed source")
    local=replace(dispatch.read_text(),'#include "support_block.hpp"','#include "research/support_block.hpp"')
    before="        if(!job.attempted)continue;"
    (d/"rest_dispatch.hpp").write_text(replace(local,before,JOB+before))
    world=replace(path.read_text(),'#include "research/contact_dispatch.hpp"','#include "rest_dispatch.hpp"')
    for before,value in (
        ("        auto constraints=discover(substep);",
         "        std::clog.precision(17);std::clog<<\"D \"<<tick_+1<<' '<<substep<<'\\n';\n"),
        ("                b.sleeping=false;b.sleep_timer=0;++metrics.contact_wake_events;",
         "                std::clog<<\"W \"<<b.id<<'\\n';\n"),
        ("        if(config_.research_contact_blocks)\n            contact_dispatch::initialize",PATCH),
        ("        std::map<ContactKey,CachedImpulse> next_impulses;","        logPatch(true);\n"),
        ("        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;",QUIET)):
        world=replace(world,before,value+before)
    (d/"world.cpp").write_text("#include <iostream>\n"+world)
    text=replace(driver.read_text(),"Rng rng{0x564f5849U};",
                 'Rng rng{std::uint32_t(std::stoul(std::getenv("VPRP_SEED")))};')
    (d/"observe.cpp").write_text("#include <cstdlib>\n"+text)


def run(d):
    d.mkdir(parents=True)
    sources(d)
    subprocess.run([*FLAGS,d/"world.cpp",d/"observe.cpp",*OBJECTS,"-o",d/"trace"],cwd=ROOT,check=True)
    for i in CASES:
        for mode in reversed(MODES):
            env=dict(os.environ,VPRP_SEED=str(SEEDS[i]))
            prefix=d/f"{i}-{mode}"
            with prefix.with_suffix(".trace").open("xb") as t,prefix.with_suffix(".events").open("xb") as e:
                subprocess.run([d/"trace","full","4",*(["--research-load-horizon"] if mode=="horizon" else [])],
                               stdout=t,stderr=e,env=env,check=True)
            print(prefix,sha(prefix.with_suffix(".events")),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder.resolve())
