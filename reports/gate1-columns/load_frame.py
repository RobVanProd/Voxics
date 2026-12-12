#!/usr/bin/env python3
"""Read-only poses, inertia and current contact frames for R6J and detached checks."""
import argparse
from pathlib import Path
import os
import subprocess
from pair_capture import ROOT,HERE,FLAGS,OBJECTS,HORIZON_PIN,require,replace
from pair_report import sha
from transfer_rest import CASES,SEEDS,PIN

TICKS=(120,140,160,180,195,210,240,248,260,280,300,320,343,360)
TARGET={1:212,4:208,7:187}  # latest sleeper, high-reset tip, greatest late translation

BEGIN=r"""
        const bool audit=[&]{
            for(unsigned t:{TICK_LIST})if(t==tick_+1)return true;
            return false;
        }();
        const auto av=[](Vec3 v){std::clog<<' '<<v.x<<' '<<v.y<<' '<<v.z;};
        if(audit) {
            std::clog.precision(17);
            std::clog<<"D "<<tick_+1<<' '<<substep<<'\n';
            for(const auto& b:bodies_)if(!b.is_static && !b.sleeping) {
                const auto r=rotationMatrix(b.orientation);
                auto i=r*b.inertia_local*transpose(r);
                const auto q=b.orientation;
                std::clog<<"B "<<b.id<<' '<<b.mass;
                av(b.position);av(b.linear_velocity);av(b.angular_velocity);av(b.local_com);
                std::clog<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z;
                for(auto x:i.a)std::clog<<' '<<x;
                for(auto x:inverse_inertia[b.id].a)std::clog<<' '<<x;
                std::clog<<'\n';
            }
            for(const auto& c:constraints) {
                const auto& k=c.key;const auto& p=c.contact;
                std::clog<<"R "<<k.a<<' '<<k.b<<' '<<k.feature<<' '<<p.separation<<' '<<c.restitution_target;
                av(p.normal);
                av(rotate(bodies_[k.a].orientation,p.local_a-bodies_[k.a].local_com));
                av(rotate(bodies_[k.b].orientation,p.local_b-bodies_[k.b].local_com));
                std::clog<<' '<<c.normal_impulse;
                av(c.tangent);std::clog<<'\n';
            }
        }
"""
END=r"""
        if(audit) {
            for(const auto& b:bodies_)if(!b.is_static && !b.sleeping) {
                std::clog<<"V "<<b.id;av(b.linear_velocity);av(b.angular_velocity);std::clog<<'\n';
            }
            for(const auto& r:constraints) {
                std::clog<<"J "<<r.key.a<<' '<<r.key.b<<' '<<r.key.feature<<' '<<r.normal_impulse;
                av(r.tangent);std::clog<<'\n';
            }
        }
"""


def build(folder):
    folder.mkdir(parents=True)
    path=ROOT/"src/world.cpp"
    require(sha(path)==HORIZON_PIN,"unexpected World")
    text=path.read_text()
    before="        if(config_.research_contact_blocks)\n            contact_dispatch::initialize"
    text=replace(text,before,BEGIN.replace("TICK_LIST",",".join(map(str,TICKS)))+before)
    before="        std::map<ContactKey,CachedImpulse> next_impulses;"
    text=replace(text,before,END+before)
    (folder/"world.cpp").write_text("#include <iostream>\n"+text)
    driver=HERE/"observe.cpp"
    require(sha(driver)==PIN,"observer")
    text=replace(driver.read_text(),"Rng rng{0x564f5849U};",
                 'Rng rng{std::uint32_t(std::stoul(std::getenv("VPRP_SEED")))};')
    (folder/"observe.cpp").write_text("#include <cstdlib>\n"+text)
    subprocess.run([*FLAGS,folder/"world.cpp",folder/"observe.cpp",*OBJECTS,"-o",folder/"trace"],cwd=ROOT,check=True)


def run(folder):
    for i in CASES:
        env=dict(os.environ,VPRP_SEED=str(SEEDS[i]))
        stem=str(i)+"-horizon"
        trace=folder/(stem+".trace")
        events=folder/(stem+".events")
        with trace.open("xb") as t,events.open("xb") as e:
            subprocess.run([folder/"trace","full","4","--research-load-horizon"],
                           stdout=t,stderr=e,env=env,check=True)
        require(sha(trace)==sha(folder.parent/"r6h"/trace.name),"R6H mismatch")
        print(stem,sha(trace),sha(events),flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    d=p.parse_args().folder.resolve()
    build(d)
    run(d)
