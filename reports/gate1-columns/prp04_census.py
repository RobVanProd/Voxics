"""Read-only census of unrepresented dynamic pairs on frozen A trajectories."""
from argparse import ArgumentParser
from pathlib import Path
import json
import os
import resource
import subprocess
from pair_capture import ROOT, HERE, FLAGS, OBJECTS, replace
from prp03_live import collect, CASES
from prp03_tape import LINKED, DRIVER
from fixed_runs import sha, require

# At most two small scratch vectors per cohort; collected on the query *submitter*.
# This output has no effect on the batches or World forces. The relative reach
# screen is a heuristic for approach, not a bound on post-solve motion.
STEP=r"""
        std::array<unsigned,7> p4_counts{};
        std::vector<std::pair<BodyId,BodyId>> p4_pending;
        const auto p4_vec=[](Vec3 x){ std::cout<<','<<x.x<<','<<x.y<<','<<x.z; };
        auto p4_pose=[&](const Body& b){
            const auto tr=b.gridTransform();
            p4_vec(tr.position); std::cout<<','<<tr.rotation.w<<','<<tr.rotation.x
                     <<','<<tr.rotation.y<<','<<tr.rotation.z;
        };
        auto p4_state=[&](const Body& b){
            p4_pose(b);p4_vec(b.position);p4_vec(b.linear_velocity);
            p4_vec(b.angular_velocity);std::cout<<','<<b.mass<<','<<radii[b.id];
        };
"""
SHOW=r"""
            if(!a.is_static&&!b.is_static) {
                const auto& st=output.stats;
                const double approach=h*(length(a.linear_velocity-b.linear_velocity)
                           +radii[a.id]*length(a.angular_velocity)+radii[b.id]*length(b.angular_velocity));
                const double size=std::min(a.map.voxelSize(),b.map.voxelSize());
                const double margin=config_.contact_margin_voxels*size;
                const bool active=!a.sleeping && !b.sleeping;
                const bool empty=!manifold.count && !st.candidate_contacts;
                const bool rejected=st.rejected_speculative_normals || st.rejected_penetrating_normals;
                ++p4_counts[0];
                p4_counts[1]+=empty;
                p4_counts[2]+=empty&&active;
                p4_counts[3]+=empty&&active&&rejected;
                p4_counts[4]+=empty&&active&&rejected&&approach>margin;
                p4_counts[5]+=empty&&active&&rejected&&approach>CollisionShape::quantization_voxels*size;
                p4_counts[6]+=!empty&&active&&rejected&&approach>CollisionShape::quantization_voxels*size;
                if(empty&&active&&rejected&&approach>margin){
                    p4_pending.emplace_back(a.id,b.id);
                    std::cout<<"E,"<<tick_+1<<','<<substep<<','<<a.id<<','<<b.id<<','<<approach<<','<<margin
                             <<','<<st.rejected_speculative_normals<<','<<st.rejected_penetrating_normals
                             <<','<<st.sdf_queries<<','<<st.invalid_gradients+st.saturated_queries+st.outside_band_queries+st.projection_failures;
                    p4_state(a);p4_state(b);std::cout<<'\n';
                }
            }
"""
POST=r"""
        std::cout<<"M,"<<tick_+1<<','<<substep;
        for(auto v:p4_counts)std::cout<<','<<v;
        std::cout<<'\n';
        for(auto [i,j]:p4_pending){
            std::cout<<"Z,"<<tick_+1<<','<<substep<<','<<i<<','<<j;
            p4_pose(bodies_[i]);p4_pose(bodies_[j]);std::cout<<'\n';
        }
"""


def compile_census(out):
    out.mkdir(parents=True)
    w=ROOT/"src/world.cpp"
    driver=HERE/"observe.cpp"
    require((sha(w),sha(driver))==(LINKED,DRIVER),"source drift")
    text=w.read_text()
    for anchor,insert in (("    const auto discover=",STEP),
                          ("        ++metrics.geometry_refreshes;", "        p4_counts.fill(0);p4_pending.clear();"),
                          ("            addStats(output.stats);",SHOW),
                          ("        if(substep+1==config_.substeps)final_rows=",POST)):
        text=replace(text,anchor,insert+"\n"+anchor)
    (out/"wc.cpp").write_text("#include <iostream>\n"+text)
    app=replace(driver.read_text(),"Rng rng{0x564f5849U};",'Rng rng{std::uint32_t(std::stoul(std::getenv("P4_SEED")))};')
    app=replace(app,"    World world(config);","    config.research_linked_rubble=true;\n    World world(config);")
    k=app.index("        for(const Body& b:world.bodies())")
    j=app.index("    // The optional full projection")
    (out/"ac.cpp").write_text("#include <cstdlib>\n"+app[:k]+"    }\n"+app[j:])
    objects=[p.replace("build/","build/fixed-work/") for p in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/"wc.cpp",out/"ac.cpp",*objects,"-o",out/"census"],
                   cwd=ROOT,check=True)


def run(out,base,key):
    r,h=collect(base,key,4,"rub",False,True,run=False)
    env=dict(os.environ,P4_SEED=str(CASES[key]))
    f=out/(key+".csv")
    begin=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open("xb") as writer:
        subprocess.run([out/"census","full","4","--research-load-horizon"],env=env,stdout=writer,cwd=ROOT,check=True)
    end=resource.getrusage(resource.RUSAGE_CHILDREN)
    hashes=[]
    sums=[0]*7
    e=z=m=0
    with f.open() as inp:
        for line in inp:
            fields=line.strip().split(",")
            if line[:2] in ("I,","H,"):
                hashes.append(fields[1 if line[0]=="I" else 2])
            elif line[0]=="M":
                require(int(fields[1])*4+int(fields[2])==4+m,"cohort order")
                sums=[x+int(y) for x,y in zip(sums,fields[3:],strict=True)]
                m+=1
            elif line[:2]=="E,":
                e+=1
            elif line[:2]=="Z,":
                z+=1
    require(hashes==h and m==1440 and sums[4]==e==z,"observer mismatch")
    result=dict(file=sha(f),binary=sha(out/"census"),states=r["states"],counts=sums,
                cpu_s=end.ru_stime+end.ru_utime-begin.ru_stime-begin.ru_utime)
    (out/(key+".json")).write_text(json.dumps(result,sort_keys=True)+"\n")
    print(key,sums,flush=True)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("actions",nargs="+")
    a=p.parse_args()
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":compile_census(out)
        else:run(out,a.base.resolve(),item)
