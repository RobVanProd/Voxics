#!/usr/bin/env python3
"""Emit a test-build-only observer of two 34-tick stock fixtures."""
from pathlib import Path
import subprocess
import sys

path = Path(__file__).resolve().parent
source = subprocess.check_output([sys.executable, path/'freeze_rows.py'], text=True)


def replace(old, new):
    global source
    if source.count(old) != 1:
        raise SystemExit('re-audit observer: '+old)
    source = source.replace(old, new)


replace('tick_+1>=116 && tick_+1<=134', 'tick_+1==31 || tick_+1==33 || tick_+1==34')
marker = "        phase('I'); // Integrated, before correction."
replace(marker, marker+r'''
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
''')
marker = '                if(!delta.active)continue;'
replace(marker, r'''                if(tracing)
                    record('U')<<','<<iteration<<','<<a.id<<','<<b.id<<','<<c.key.feature
                        <<','<<c.contact.separation<<','<<delta.virtual_separation<<','
                        <<delta.scalar_correction<<','<<delta.max_surface_motion<<','<<delta.active<<'\n';
'''+marker)
print(source, end='')
