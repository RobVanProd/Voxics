"""Insert read-only receipts around the unchanged World and rejected scratch policy."""
from pathlib import Path
import sys

root, out = map(Path,sys.argv[1:])
def generate(source, dest, edits):
    s=(root/source).read_text()
    for a,b in edits:
        if s.count(a)!=1:
            raise ValueError(f"unique source hook missing: {source} {a}")
        s=s.replace(a,b)
    (out/dest).write_text('#include "attribution_probe.hpp"\n'+s)

generate("apps/gate1_bench.cpp","bench.cpp",[
    ("        for(int step=0;step<opt.frames;++step) {","        attribution::Trace observed;\n        for(int step=0;step<opt.frames;++step) {"),
    ("                const auto metrics=world.step();","""                const auto metrics=[&] {
                    attribution::Guard measure(observed);
                    return world.step();
                }();"""),
])
generate("src/world.cpp","world.cpp",[
    ("                    manifold=collideInfinitePlane(plane_a?view_b:view_a,","""                    const attribution::Context query(tick_+1,substep,pair.a,pair.b);
                    manifold=collideInfinitePlane(plane_a?view_b:view_a,"""),
    ("                result.push_back(row);","""                if(attribution::trace&&c.kind==ContactKind::InfinitePlane) {
                    const auto match=matches.previous[i];
                    const auto old=match<0 ? -1 :
                        static_cast<std::int64_t>(previous[static_cast<std::size_t>(match)].key.feature&~attribution::high);
                    attribution::warm(tick_+1,substep,a.is_static?b.id:a.id,c.feature_id,old,
                        static_cast<unsigned>(matches.miss[i]),row.normal_impulse,c.separation);
                }
                result.push_back(row);"""),
    ("        auto constraints=discover(substep);","""        if(attribution::trace)for(const Body& b:bodies_)attribution::boundary(tick_+1,substep,"pre",b);
        auto constraints=discover(substep);"""),
    ("        std::map<ContactKey,CachedImpulse> next_impulses;","""        if(attribution::trace) {
            for(const Body& b:bodies_)attribution::boundary(tick_+1,substep,"solved",b);
            unsigned rows=0; double sum=0; BodyId first=0,second=0;
            const auto flush=[&] {
                if(rows)attribution::trace->dynamic<<tick_+1<<','<<substep<<','<<first<<','<<second<<','<<rows<<','<<sum<<'\\n';
            };
            for(const auto& c:constraints) {
                const auto& a=bodies_[c.key.a];const auto& b=bodies_[c.key.b];
                if(c.contact.kind==ContactKind::InfinitePlane)
                    attribution::solved(tick_+1,substep,a.is_static?b:a,c.contact,c.normal_impulse,c.tangent,a.is_static);
                if(!a.is_static&&!b.is_static&&c.normal_impulse>0) {
                    if(first!=a.id||second!=b.id){flush();first=a.id;second=b.id;rows=0;sum=0;}
                    ++rows;sum+=c.normal_impulse;
                }
            }
            flush();
        }
        std::map<ContactKey,CachedImpulse> next_impulses;"""),
    ("    ++tick_;\n    metrics.solver_ms","""    if(attribution::trace)for(const Body& b:bodies_)attribution::frame(tick_+1,b);
    ++tick_;
    metrics.solver_ms"""),
])
end = """    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics"""
generate("src/plane.cpp","plane.cpp",[
    ('#include "voxics/collision.hpp"','#include "voxics/collision.hpp"\n#include "coverage.hpp"'),
    (end,"""    const auto stock_count=manifold.count;
    const auto original=manifold;
    const bool changed=coverage_trial::replace(manifold,candidates,voxel.transform.rotation,plane_is_a,
                                                std::min(priority_margin,margin));
    if(changed) {
        stats.reduced_contacts-=stock_count;
        stats.reduced_contacts+=manifold.count;
    }
    attribution::selection(original,manifold,candidates.size(),changed,voxel.transform.rotation,plane_is_a);
"""+end)
])
