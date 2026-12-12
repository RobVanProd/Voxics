#!/usr/bin/env python3
"""Project the census from stock recordings into the detached impulse audit."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("unit", choices=("trace", "driver"))
args = parser.parse_args()
base = Path(__file__).resolve().parent


def change(old, new):
    global source
    if source.count(old) != 1:
        raise SystemExit("ambiguous site: "+old)
    source = source.replace(old, new)


if args.unit == "trace":
    raw = subprocess.check_output([sys.executable, base/"peak_copy.py"])
    if sha256(raw).hexdigest() != "8796559d53ad321c92ce6de4a3010654a4d3e074682ccf5677bbf474c9c8c0ba":
        raise SystemExit("re-audit peak taps")
    source = raw.decode("ascii")
    # The census contains only these ticks. A substep-3 input needs the
    # next four steps through the next tick end, hence 32 and 44 too.
    ticks = [24, 25, 28, 31, 32, 34, 36, 37, 42, 43, 44, 53]
    change("tick_+1==31 || tick_+1==33 || tick_+1==34", " || ".join(f"tick_+1=={t}" for t in ticks))
else:
    raw = subprocess.check_output([sys.executable, base/"patch_forward.py", "driver"])
    if sha256(raw).hexdigest() != "b6aebc28eeb8030e544a1da7516871a4634f0045df31035b489282aa7d613186":
        raise SystemExit("re-audit detached forward driver")
    source = raw.decode("ascii")
    change("n<=10 && lo && lo<hi && hi<=n && substep>0 && substep<4",
           "n<=216 && lo && lo<hi && hi<=n && substep<4")
    change("Cycle5CacheTestAccess::seed(world,rows);",
           "if(substep!=3)Cycle5CacheTestAccess::seed(world,rows);")
    change("forward_observer::follow(world,3-substep);", """
        if(substep==3) {
            // At a tick boundary the cache uses the last *reprojected*
            // gaps. All members must be awake with no sleep transition.
            for(auto& row:rows) {
                const auto& a=bodies[row.key.a]; const auto& b=bodies[row.key.b];
                auto& c=row.contact;
                const auto ra=rotate(a.orientation,c.local_a-a.local_com);
                const auto rb=rotate(b.orientation,c.local_b-b.local_com);
                c.separation=row.separation_offset+dot(a.position-b.position+ra-rb,c.normal);
            }
            Cycle5CacheTestAccess::seed(world,rows);
        }
        forward_observer::follow(world,substep==3?4:3-substep);""")
print(source, end="")
