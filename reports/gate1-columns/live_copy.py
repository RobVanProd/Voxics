#!/usr/bin/env python3
"""Emit ONLY a throwaway paired observer or instrumented world on stdout."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('unit', choices=('world', 'observer'))
unit = parser.parse_args().unit
root = Path(__file__).resolve().parent


def replace(original, new):
    global source
    if source.count(original) != 1:
        raise SystemExit('re-audit test site: '+original)
    source = source.replace(original, new)


def before(marker, extra):
    replace(marker, extra+marker)


if unit == 'observer':
    path = root/'observe.cpp'
    if hashlib.sha256(path.read_bytes()).hexdigest() != 'eb8a703d8c3978e18331a987ab0247895fb0a6566d626add2133934bdf6e60b6':
        raise SystemExit('re-audit fixture observer')
    source = path.read_text()
    replace('#include "../../apps/gate1_bench.cpp"', '#include "apps/gate1_bench.cpp"')
    before('namespace voxics {', 'bool slip_test_fork=false;\n')
    replace('    for(int t=1;t<=selection.ticks;++t) {', r'''
    if(selection.name!="stack" && selection.name!="five")
        throw std::runtime_error("expected stack or five");
    std::uint64_t fork_hash=0;
    // Prefix, uninterrupted stock, reset stock, reset test, reset test again.
    for(int pass=0;pass<=4;++pass) {
        if(pass==1) {
            fork_hash=world.stateHash();
            world.captureBaseline();
        } else if(pass>1)world.resetBaseline();
        if(pass) {
            if(world.tick()!=132 || world.stateHash()!=fork_hash)
                throw std::runtime_error("fork mismatch");
            std::cout<<"R,"<<pass<<','<<fork_hash<<'\n';
            std::clog<<"R,"<<pass<<','<<fork_hash<<'\n';
        }
        slip_test_fork=pass>=3;
        for(int t=pass?133:1;t<=(pass?141:132);++t) {
''')
    before('        Cycle5CacheTestAccess::emit(world,ids);', r'''
        if(pass) {
            double floor=0;
            for(const Body& b:world.bodies())if(!b.is_static) {
                const auto ground=observeGround(b,world.body(0));
                if(!finiteBody(b)||ground.below_floor_inside_footprint)
                    throw std::runtime_error("state or floor crossing");
                floor=std::max(floor,ground.penetration);
            }
            std::clog<<"T,"<<t<<','<<floor<<','<<m.max_penetration<<','<<m.geometry_refreshes
                     <<','<<m.ccd_budget_failures<<','<<m.discovery_envelope_exceedances
                     <<','<<m.position_island_scale_events<<'\n';
        }
''')
    a = source.index('    // The optional full projection')
    b = source.index('\n}\n}', a)
    source = source[:a]+'    }'+source[b:]
else:
    source = subprocess.check_output([sys.executable, root/'freeze_rows.py'], text=True)
    replace('tick_+1>=116 && tick_+1<=134', 'tick_+1>=133 && tick_+1<=141')
    before('namespace voxics {', 'extern bool slip_test_fork;\n')
    before('        solveVelocities(constraints,', r'''
        std::vector<std::pair<Vec3,Vec3>> free_state;
        if(tracing && slip_test_fork)for(const Body& b:bodies_)
            free_state.emplace_back(b.linear_velocity,b.angular_velocity);
''')
    before('        std::map<ContactKey,CachedImpulse> next_impulses;', r'''
        if(tracing) {
            const auto asleep=std::count_if(bodies_.begin(),bodies_.end(),
                [](const Body& b){return !b.is_static && b.sleeping;});
            record('?')<<','<<constraints.size()<<','<<asleep<<'\n'<<std::flush;
            // V/J were the four-sweep seed. Only this generated test fork
            // accepts replacement impulses. Restore G, then apply totals ONCE.
            if(slip_test_fork && !constraints.empty()) {
                for(auto& b:bodies_) {
                    b.linear_velocity=free_state.at(b.id).first;
                    b.angular_velocity=free_state.at(b.id).second;
                }
                for(auto& c:constraints) {
                    std::uint64_t feature;
                    auto& j=c.tangent;
                    if(!(std::cin>>feature>>c.normal_impulse>>j.x>>j.y>>j.z)
                       || feature!=c.key.feature || !std::isfinite(c.normal_impulse)
                       || c.normal_impulse<0 || !finite(j)
                       || length(j)>config_.friction*c.normal_impulse+1e-9
                       || std::abs(dot(j,c.contact.normal))>1e-9)
                        throw std::runtime_error("invalid test reaction");
                    Body& a=bodies_[c.key.a];Body& b=bodies_[c.key.b];
                    const auto ra=rotate(a.orientation,c.contact.local_a-a.local_com);
                    const auto rb=rotate(b.orientation,c.contact.local_b-b.local_com);
                    impulse(velocityEndpoint(a,a.linear_velocity,a.angular_velocity),
                            velocityEndpoint(b,b.linear_velocity,b.angular_velocity),ra,rb,
                            c.contact.normal*c.normal_impulse+j,inverse_inertia[a.id],inverse_inertia[b.id]);
                }
            }
            phase('A'); // Actual pre-integration velocities.
        }
''')
    before('        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;', r'''
        if(tick_>=132 && tick_<141)std::clog<<"S,"<<tick_+1<<','<<b.id<<','<<speed<<','<<angular
            <<','<<correction_speed<<','<<correction_angular<<','<<body_penetration[b.id]
            <<','<<discovery_penetration[b.id]<<','<<envelope_valid_tick[b.id]
            <<','<<supported[sleep_uf.root(b.id)]<<','<<quiet<<','<<b.sleeping
            <<','<<b.sleep_timer<<','<<sleep_uf.root(b.id)<<'\n';
''')

print(source, end='')
