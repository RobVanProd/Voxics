"""Diagnostic two-stage composition, explicitly fixture-bound (not an engine mode)."""
import sys
from pathlib import Path
out,relative=map(Path,sys.argv[1:])
h=out/'slot.hpp'
s=h.read_text()
if 'canonical' not in s:h.write_text(s.replace('inline thread_local bool boundary=false;', 'inline thread_local bool boundary=false;\ninline thread_local bool canonical=false;'))
s=(out/'world.cpp').read_text()
s=s.replace('                    slot_audit::boundary=(tick_+1==154 && substep==0);','''                    slot_audit::boundary=(tick_+1==154 && substep==0);
                    slot_audit::canonical=(tick_+1>154 || (tick_+1==154 && substep>0));''')
(out/'world-combine.cpp').write_text(s)
s=(out/'plane.cpp').read_text()
a=s.index('    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,')
b=s.index('\n    if(slot_audit::boundary)',a)
base=s[a:b].strip().replace('auto manifold=','manifold=')
r=relative.read_text()
a0=r.index('    // Scratch: select on body-centred tangent coordinates')
b0=r.index('    stats.analytic_contacts+=manifold.count;',a0)
trial=r[a0:b0].replace('auto manifold=','manifold=')
replacement='    ContactManifold manifold;\n    if(slot_audit::canonical) {\n'+trial+'    } else {\n        '+base+'\n    }'
(out/'plane-combine.cpp').write_text(s[:a]+replacement+s[b:])
