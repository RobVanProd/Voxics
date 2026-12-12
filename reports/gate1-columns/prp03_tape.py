#!/usr/bin/env python3
"""Read-only P1 observer. Compile separately from the untouched R9 executable."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess as sp

from pair_capture import ROOT, HERE, FLAGS, OBJECTS, require, replace
from fixed_runs import DEFAULT, SEEDS, sha

LINKED = '7bb70e2c96fa88c78b25368db26d48e875ebfe454647183d14fda1a3111ff34c'
SOURCE = '1c835dc48d8cb4ec35faaac9653a168f7ee1e551a1c463a640e3753ef9ca2782'
DRIVER = '4436a8e62065cf399445c75093d6f27fad7c04a3e52bca60e30118374b580992'
LABELS = dict(mandatory=DEFAULT, **{"i"+str(k):seed for k, seed in enumerate(SEEDS)})
P0 = ROOT / "reports/prp03/physics/p0.json"


def compile_probe(d, linked=False):
    world = ROOT / "src/world.cpp"
    driver = HERE / "observe.cpp"
    require((sha(world), sha(driver)) == (LINKED if linked else SOURCE, DRIVER), "unexpected engine or driver")
    d.mkdir(parents=True)
    text = world.read_text()
    def before(at, observer):
        nonlocal text
        text = replace(text, at, observer+"\n"+at)

    before("    const auto discover=[&](unsigned substep)", r'''    static p3t::Tape p3rec(std::getenv("P3_OUT"));''')
    before("        struct PairResult {", "")  # assert unique query struct
    text = replace(text, "        struct PairResult {", "        struct PairResult {\n            p3t::Danger survey;")
    before("                if(history.previous.count>=8)", "                output.survey.old+=old->second.normal_impulse;")
    original = "manifold=plane?*plane:collide(view_a,view_b,discovery_margin,stats,margin,nullptr,history_view);"
    if linked:
        original = original.replace("nullptr,history_view","inspect?&raw:nullptr,history_view")
        # The same discovery can expose all raw rows before the fast-pair
        # admission screen. Store them in the same array passed to hidden().
        text = replace(text, "std::vector<Contact> raw;", "")
    text = replace(text, original, r'''std::vector<Contact> scanned;
                    manifold=plane?*plane:collide(view_a,view_b,discovery_margin,stats,margin,&scanned,history_view);
                    if(!a.is_static && !b.is_static && manifold.count) {
                        auto& risk=output.survey;risk.a=a.id;risk.b=b.id;
                        risk.radius_h=h*(length(a.linear_velocity-b.linear_velocity)
                            +radii[a.id]*length(a.angular_velocity)+radii[b.id]*length(b.angular_velocity));
                        for(const auto& p:scanned)risk.see(a,b,p,h,false);
                        for(unsigned j=0;j<manifold.count;++j)risk.see(a,b,manifold.contacts[j],h,true);
                    }''')
    if linked:
        text = replace(text, "std::vector<Contact> scanned;", "std::vector<Contact> raw;")
        text = replace(text, "&scanned,history_view", "&raw,history_view")
        text = replace(text, "p:scanned", "p:raw")
    before("            tick_history.mark(pair);", "            if(output.survey.kept)p3rec.pairs.push_back(output.survey);")
    before("        const auto velocity_start=Clock::now();", "        p3rec.pre(bodies_,constraints);")
    text = replace(text,"[](std::size_t,const Constraint&){}",
                   "[&](std::size_t i,const Constraint& r){p3rec.observe(i,r);}")
    before("        tick_history.advance(constraints,", "        p3rec.solved(bodies_,constraints);")
    before("        metrics.solver_ms+=elapsed(velocity_start);", "        p3rec.integrated(bodies_);")
    before("        if(substep+1==config_.substeps)final_rows=", "        p3rec.finish(tick_+1,substep,bodies_);")
    if linked:
        # Geometry read in a separate observer only; never used as a solver input.
        def depth(stage):
            return '''        if(tick_==33 && substep==3) {
            const auto o=validateDynamicOverlap(*this);
            std::cout<<"D,%d,"<<o.max_overlap_body_a<<','<<o.max_overlap_body_b
                     <<','<<o.max_overlap<<'\\n';
        }''' % stage
        before("        p3rec.integrated(bodies_);",depth(0))
        before("        p3rec.finish(tick_+1,substep,bodies_);",depth(1))
        text = '#include "overlap_oracle.hpp"\n#include <iostream>\n'+text
    (d/"world.cpp").write_text('#include "prp03_tape.hpp"\n'+text)
    app = replace(driver.read_text(), "Rng rng{0x564f5849U};",
                  'Rng rng{std::uint32_t(std::stoul(std::getenv("P3_SEED")))};')
    app = replace(app, "    World world(config);", '''    config.sleep_enabled=!std::getenv("P3_AWAKE");
    if(!horizon || !World::fixedWorkEnabled())throw std::runtime_error("need fixed and horizon");
    World world(config);''')
    k = app.index("        for(const Body& b:world.bodies())")
    j = app.index("    // The optional full projection", k)
    app = app[:k]+"    }\n"+app[j:]
    if linked:
        app = replace(app, "    World world(config);", "    config.research_linked_rubble=true;\n    World world(config);")
    (d/"driver.cpp").write_text("#include <cstdlib>\n"+app)
    objects = [p.replace("build/", "build/fixed-work/") for p in OBJECTS]
    sp.run([*FLAGS, "-DVOXICS_PRP02_FIXED_WORK=1", d/"world.cpp", d/"driver.cpp", *objects,
            "-o", d/"capture"], cwd=ROOT, check=True)


def forward(d, label, receipts=None):
    awake = label.endswith("-awake")
    key = label.removesuffix("-awake")
    env = {k:v for k, v in os.environ.items() if not k.startswith("P3_")}
    prefix = d / label
    target = prefix.with_suffix(".tape")
    require(not target.exists(), "will not replace capture")
    env.update(P3_OUT=str(target), P3_SEED=str(LABELS[key]))
    if awake:
        env["P3_AWAKE"]="1"
    with prefix.with_suffix(".trace").open("xb") as f:
        sp.run([d/"capture","full","4","--research-load-horizon"], stdout=f, env=env, check=True)
    stream = [line.split(",") for line in prefix.with_suffix(".trace").read_text().splitlines()]
    words = [int(r[1] if r[0]=="I" else r[2]) for r in stream if r[0] in ("I","H")]
    states = sha256(b"".join(w.to_bytes(8,"little") for w in words)).hexdigest()
    require(len(words)==361, "incomplete capture")
    if receipts is None:
        require(awake or states == json.loads(P0.read_text())["runs"][key]["states"], "P0 trajectory")
    else:
        from prp03_live import collect
        _,direct=collect(receipts,key,4,"rub",awake,True,run=False)
        require(words==list(map(int,direct)), "passive observer changed A trajectory")
    print(label, states, sha(target), flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("action", nargs="+")
    p.add_argument("--linked",type=Path,help="Use frozen A and compare to this direct output folder")
    args = p.parse_args()
    for item in args.action:
        if item=="compile": compile_probe(args.folder.resolve(),args.linked is not None)
        else: forward(args.folder.resolve(), item, args.linked)
