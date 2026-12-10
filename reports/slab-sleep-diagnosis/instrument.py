"""Generate an observation-only World translation unit in scratch."""
from pathlib import Path
import sys
source,out=map(Path,sys.argv[1:])
s=source.read_text()
def change(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)

change("        auto constraints=discover(substep);", """        auto constraints=discover(substep);
        if(observe::active) {
            for(const auto& b:bodies_)if(!b.is_static)observe::bodyPhase(tick_+1,substep,"before",b);
            for(const auto& c:constraints)observe::contact(tick_+1,substep,"warm",c.key.a,c.key.b,
                c.contact,c.normal_impulse,c.tangent,c.restitution_target,c.margin,true);
        }""")
change("        std::map<ContactKey,CachedImpulse> next_impulses;", """        if(observe::active) {
            for(const auto& b:bodies_)if(!b.is_static)observe::bodyPhase(tick_+1,substep,"solved",b);
            for(const auto& c:constraints)observe::contact(tick_+1,substep,"solved",c.key.a,c.key.b,
                c.contact,c.normal_impulse,c.tangent,c.restitution_target,c.margin,true);
        }
        std::map<ContactKey,CachedImpulse> next_impulses;""")
change("        if(substep+1==config_.substeps)final_rows=std::move(constraints);",
    """        if(observe::active)for(const auto& b:bodies_)if(!b.is_static)
            observe::bodyPhase(tick_+1,substep,"placed",b);
        if(substep+1==config_.substeps)final_rows=std::move(constraints);""")
change("        if(!updateAnchor(c,true))continue;",
    """        const bool accepted=updateAnchor(c,true);
        if(observe::active)observe::contact(tick_+1,config_.substeps-1,"final",c.key.a,c.key.b,c.contact,
            c.normal_impulse,c.tangent,c.restitution_target,c.margin,accepted);
        if(!accepted)continue;""")
change("        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;",
    """        if(observe::active)observe::guard(tick_+1,b,sleep_uf.root(b.id),supported[sleep_uf.root(b.id)],quiet,
            config_.sleep_enabled,speed,angular,correction_speed,correction_angular,body_penetration[b.id],
            discovery_penetration[b.id],envelope_valid_tick[b.id],config_);
        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;""")
out.write_text('#include "probe.hpp"\n'+s)
