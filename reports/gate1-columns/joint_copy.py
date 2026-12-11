#!/usr/bin/env python3
"""Add read-only position records to the throwaway late-fork diagnostic."""
from pathlib import Path
import subprocess
import sys

source = subprocess.check_output(
    [sys.executable, Path(__file__).with_name('live_copy.py'), 'world'], text=True)
window = 'tick_+1>=133 && tick_+1<=141'
marker = "        phase('I'); // Integrated, before correction."
if source.count(window) != 1 or source.count(marker) != 1:
    raise SystemExit('re-audit live observer')
source = source.replace(window, 'tick_+1==115 || ('+window+')')
print(source.replace(marker, marker+r'''
        if(tracing) {
            for(const auto& c:constraints) {
                record('L')<<','<<c.key.a<<','<<c.key.b<<','<<c.separation_offset;
                vec(c.contact.local_a); vec(c.contact.local_b);
                std::clog<<'\n';
            }
            for(const auto& b:bodies_)if(!b.is_static)
                record('Y')<<','<<b.id<<','<<radii[b.id]<<','<<actual_motion[b.id]
                           <<','<<discovery_travel[b.id]+shared_half_margin<<'\n';
        }
'''), end='')
