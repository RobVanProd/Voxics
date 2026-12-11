#!/usr/bin/env python3
"""Emit an observer-only copy of the frozen World to stdout, never into src/."""
import hashlib
from pathlib import Path

src = Path(__file__).resolve().parents[2] / "src/world.cpp"
if hashlib.sha256(src.read_bytes()).hexdigest() != "95b4d9cee43eb5d7e5caf96a4921f1f5bf56da3b2d13842115012a44e01d97a7":
    raise SystemExit("wrong engine revision: re-audit observation sites")
world = src.read_text()


def before(marker, addition):
    global world
    if world.count(marker) != 1:
        raise SystemExit("ambiguous observation site: " + marker)
    world = world.replace(marker, addition + marker)


before('#include "floor_support_query.hpp"', '#include <iomanip>\n#include <iostream>\n')
before('    const auto solveVelocities=', r'''
    // Observe only the real solve, not a speculative query. The last sweep
    // visits all rows in ContactKey order. Save velocities after each row.
    struct RowTrace { double target,normal,friction; Vec3 va,wa,vb,wb; };
    std::vector<RowTrace> row_trace;
    bool recording=false;
    unsigned recorded_substep=0;
''')
before('                c.normal_impulse=next;', r'''
                if(recording && iteration+1==config_.velocity_iterations)
                    row_trace.push_back({target,dot(relativeVelocity(a,b,ra,rb),n),0,{},{},{},{}});
''')
before('                c.tangent=candidate;', r'''
                if(recording && iteration+1==config_.velocity_iterations) {
                    auto& r=row_trace.back();
                    r.friction=dot(relativeVelocity(a,b,ra,rb),n);
                    r.va=a.linear_velocity; r.wa=a.angular_velocity;
                    r.vb=b.linear_velocity; r.wb=b.angular_velocity;
                }
''')
before('        }\n    };\n    const auto hydrate=', r'''
            if(recording) {
                double normal=0,friction=0;
                for(const auto& row:rows) {
                    const auto& a=bodies_[row.key.a]; const auto& b=bodies_[row.key.b];
                    const auto ra=rotate(a.orientation,row.contact.local_a-a.local_com);
                    const auto rb=rotate(b.orientation,row.contact.local_b-b.local_com);
                    const auto v=relativeVelocity(a,b,ra,rb);
                    normal+=dot(v,row.contact.normal*row.normal_impulse);
                    friction+=dot(v,row.tangent);
                }
                std::clog<<std::setprecision(17)<<"W,"<<tick_+1<<','<<recorded_substep<<','
                         <<iteration<<','<<normal<<','<<friction<<'\n';
            }
''')
before('        auto constraints=discover(substep);', r'''
        const bool tracing=tick_+1>=116 && tick_+1<=133;
        const auto record=[&](char tag) -> std::ostream& {
            return std::clog<<std::setprecision(17)<<tag<<','<<tick_+1<<','<<substep;
        };
        const auto vec=[](Vec3 x) { std::clog<<','<<x.x<<','<<x.y<<','<<x.z; };
        const auto phase=[&](char tag) {
            if(!tracing)return;
            for(const Body& b:bodies_)if(!b.is_static) {
                const auto q=b.orientation;
                const auto R=rotationMatrix(q);
                record(tag)<<','<<b.id<<','<<b.mass;
                vec(b.position); vec(b.linear_velocity); vec(b.angular_velocity);
                vec((R*b.inertia_local*transpose(R))*b.angular_velocity);
                std::clog<<','<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<'\n';
            }
        };
        phase('B'); // Start of the substep.
''')
before('        solveVelocities(constraints,', r'''
        phase('G'); // After gravity.
        row_trace.clear();
        recording=tracing; recorded_substep=substep;
''')
before('        std::map<ContactKey,CachedImpulse> next_impulses;', r'''
        recording=false;
        phase('V'); // Fixed poses, after the entire velocity solve.
        if(tracing)for(std::size_t i=0;i<constraints.size();++i) {
            const auto& c=constraints[i];
            const auto& a=bodies_[c.key.a];const auto& b=bodies_[c.key.b];
            const Vec3 ra=rotate(a.orientation,c.contact.local_a-a.local_com);
            const Vec3 rb=rotate(b.orientation,c.contact.local_b-b.local_com);
            std::size_t k=i;
            while(k+1<constraints.size() && constraints[k+1].key.a==a.id && constraints[k+1].key.b==b.id)++k;
            const auto& last=row_trace.at(k);
            const auto& own=row_trace.at(i);
            record('J')<<','<<a.id<<','<<b.id<<','<<c.contact.separation;
            vec(ra); vec(rb); vec(c.contact.normal*c.normal_impulse); vec(c.tangent);
            std::clog<<','<<c.normal_impulse<<','<<own.target<<','<<own.normal<<','<<own.friction
                     <<','<<dot(last.va+cross(last.wa,ra)-last.vb-cross(last.wb,rb),c.contact.normal)<<'\n';
        }
''')
before('        metrics.solver_ms+=elapsed(velocity_start);', "        phase('I'); // Integrated, before correction.\n")
before('                ++metrics.position_correction_count;', r'''
                if(tracing) {
                    record('D')<<','<<iteration<<','<<a.id<<','<<b.id;
                    vec(delta.translation_a); vec(delta.translation_b);
                    vec(delta.rotation_a); vec(delta.rotation_b);
                    std::clog<<'\n';
                }
''')
before('            metrics.solver_ms+=elapsed(position_start);', r'''
            if(tracing) {
                for(double scale:position_island_scale)if(scale!=1)record('X')<<','<<scale<<'\n';
                phase(iteration==0?'P':'Q');
            }
''')
print(world, end="")
