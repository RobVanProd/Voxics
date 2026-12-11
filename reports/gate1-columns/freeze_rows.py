#!/usr/bin/env python3
"""Extend the hash-pinned work observer; emit a build-only C++ copy on stdout."""
from pathlib import Path
import subprocess
import sys

source = subprocess.check_output([sys.executable, Path(__file__).with_name("work_trace.py")], text=True)
window = "tick_+1>=116 && tick_+1<=133"
marker = "        solveVelocities(constraints,"
if source.count(window) != 1 or source.count(marker) != 1:
    raise SystemExit("re-audit the observation sites")
source = source.replace(window, "tick_+1>=116 && tick_+1<=134")
# J already logs both arms, but Jn is zero for unloaded rows. Retain all
# directions and the original warm start for exact independent reconstruction.
extra = r'''
        if(tracing) {
            record('K')<<','<<h<<','<<config_.friction<<','<<config_.velocity_iterations<<'\n';
            for(const Body& b:bodies_) {
                const auto R=rotationMatrix(b.orientation);
                const auto I=R*b.inertia_local*transpose(R);
                record('M')<<','<<b.id<<','<<b.inv_mass;
                for(double x:I.a)std::clog<<','<<x;
                for(double x:inverse_inertia[b.id].a)std::clog<<','<<x;
                std::clog<<'\n';
            }
            for(const auto& c:constraints) {
                record('F')<<','<<c.key.a<<','<<c.key.b<<','<<c.key.feature;
                vec(c.contact.normal);vec(c.tangent);
                std::clog<<','<<c.normal_impulse<<','<<c.restitution_target<<'\n';
            }
        }
'''
print(source.replace(marker, extra + marker), end="")
