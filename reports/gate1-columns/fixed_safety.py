#!/usr/bin/env python3
"""Read-only ASan/UBSan check against the corresponding four-worker Release R9 run."""
import argparse
import csv
import json
from pathlib import Path

from fixed_checks import audit, digest, queue, read
from fixed_runs import ROOT, sha
from live_gate import physical, require


def stable(d):
    """Remove only timing measurements, result based on them and process RSS."""
    if isinstance(d,dict):
        return {k:stable(v) for k,v in d.items() if not k.endswith(("_ms","_us"))
                and k not in ("timing_pass","pass","peak_process_rss_bytes","narrowphase_percent")}
    return d


def hashes(folder):
    out={}
    for file in ("sources.sha256","exe.sha256"):
        for row in (folder/file).read_text().splitlines():
            key,path=row.split("  ",1)
            require(len(key)==64 and path not in out,"manifest entry")
            if not path.startswith("build/"):
                require(path in expected and sha(ROOT/path)==key,"source mismatch")
            out[path]=key
    require(set(out)==expected|{"build/r9/san/libvoxics.a","build/r9/san/gate1_bench"},"wrong sources")
    return out


expected={f"src/{x}.cpp" for x in ("brickmap","collision","manifold","plane","world","narrowphase_executor")}
expected.update(("include/voxics/world.hpp","apps/gate1_bench.cpp","apps/gate1_block_report.hpp",
                 "tests/overlap_oracle.hpp"))


def main(folder,matrix):
    definition,jobs=queue(matrix,"matrix")
    job=next(j for j in jobs if j.build=="F" and j.horizon and j.n==4)
    _,ref,_,rows,_,peaks,_=audit(matrix,job,definition)
    flags={}
    for target in ("gate1_bench","voxics"):
        path=folder.parent/"CMakeFiles"/(target+".dir")/"flags.make"
        lines=[s for s in path.read_text().splitlines() if s.startswith(("CXX_FLAGS","CXX_DEFINES"))]
        options=" ".join(lines).split()
        require(all(k in options for k in ("-DVOXICS_PRP02_FIXED_WORK=1","-D_GLIBCXX_ASSERTIONS",
                  "-ffp-contract=off","-fsanitize=address,undefined","-fno-sanitize-recover=all")),
                "invalid sanitizer setup")
        flags[target]=lines
    require((folder/"exit").read_text().strip()=="1" and (folder/"checked.err").read_bytes()==b"" and
            "FAIL Gate 1: completed=360" in (folder/"checked.log").read_text(),"unexpected exit")
    got=read(folder/"checked.json")
    with (folder/"checked.csv").open() as f: sample=list(csv.DictReader(f))
    require(all(physical(sample).values()) and got["replay_bit_identical"] and got["reset_exact"] and
            got["replay_compared_ticks"]==360 and got["architecture_pass"] and
            got["all_state_finite"] and got["containment_pass"] and not got["floor_tunneling_detected"]
            and not got["fault"] and got["complete"] and not got["pass"] and not got["timing_pass"],
            "unexpected qualification or failure")
    require(stable(got)==stable(ref) and [stable(s) for s in sample]==[stable(r) for r in rows],
            "instrumented state, work, storage or metric differed")
    require(all(sha(folder/("checked-peak-"+k+".json"))==v for k,v in peaks.items()),"peak mismatch")
    captures={k:sha(folder/k) for k in ("checked.csv","checked.json","checked.err","checked.log")}
    return dict(scope="Safety only, no timing inference; leak detection disabled.",
                source=(folder/"source.ids").read_text().splitlines(),flags=flags,inputs=hashes(folder),
                start=(folder/"start").read_text().strip(),end=(folder/"end").read_text().strip(),
                outputs=captures,peaks=peaks,checks=physical(sample),reset=True,replay_ticks=360,
                release=job.name,release_binary=definition["binaries"]["F"],
                summary_sha256=digest(stable(got)),ticks_sha256=digest([stable(s) for s in sample]))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("checked",type=Path)
    p.add_argument("matrix",type=Path)
    a=p.parse_args()
    print(json.dumps(main(a.checked,a.matrix),sort_keys=True,indent=2,allow_nan=False))
