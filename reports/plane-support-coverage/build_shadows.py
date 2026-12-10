"""Generate scratch copies only; production and default tests never link them."""
from pathlib import Path
import sys

root, out = map(Path, sys.argv[1:])
marker = """    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics"""

def generate(source, target, header, old, new):
    raw = source.read_text()
    if raw.count(old) != 1:
        raise ValueError(f"observer insertion no longer unique: {source}")
    target.write_text(f'#include "{header}"\n' + raw.replace(old, new))

call = "                    manifold=collideInfinitePlane(plane_a?view_b:view_a,"
generate(out/"world-probe.cpp", out/"world-audit.cpp", "plane_audit.hpp", call,
         "                    const plane_audit::Context audit(observe::active,tick_+1,substep,pair.a,pair.b);\n"+call)
generate(root/"src/plane.cpp", out/"plane-audit.cpp", "plane_audit.hpp", marker, """    if(plane_audit::current && plane_audit::current->tick>=149 && plane_audit::current->tick<=160)
        plane_audit::dump(candidates,manifold,voxel.transform.rotation,plane_is_a,margin,priority_margin);
"""+marker)
generate(root/"src/plane.cpp", out/"plane-coverage.cpp", "coverage.hpp", marker, """    const auto stock_count=manifold.count;
    if(coverage_trial::replace(manifold,candidates,voxel.transform.rotation,plane_is_a,
                               std::min(priority_margin,margin))) {
        stats.reduced_contacts-=stock_count;
        stats.reduced_contacts+=manifold.count;
    }
"""+marker)
