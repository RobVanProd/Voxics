from pathlib import Path
import sys
src,dst=map(Path,sys.argv[1:])
s=src.read_text()
old="""        for(unsigned iteration=0;iteration<config_.velocity_iterations;++iteration) {
            for(auto& c:constraints) {
"""
new="""        // Scratch test only: polish already discovered floor rows during the
        // near-rest, free-island regime. Never sleep bodies here, add/remove
        // contacts, or alter the existing initial solver passes.
        std::vector<bool> isolated_floor(count,true);
        for (const auto& row:constraints) {
            if(row.contact.kind==ContactKind::InfinitePlane) continue;
            isolated_floor[row.key.a]=false;
            isolated_floor[row.key.b]=false;
        }
        bool any_polish=false;
        for(const auto& row:constraints) {
            if(row.contact.kind!=ContactKind::InfinitePlane)continue;
            const auto id=bodies_[row.key.a].kind==BodyKind::InfinitePlane?row.key.b:row.key.a;
            const auto& body=bodies_[id];
            if(length(body.linear_velocity)>=config_.sleep_linear_speed) isolated_floor[id]=false;
            any_polish|=isolated_floor[id];
        }
        const auto limit=config_.velocity_iterations*(any_polish?4U:1U);
        for(unsigned iteration=0;iteration<limit;++iteration) {
            for(auto& c:constraints) {
                if(iteration>=config_.velocity_iterations) {
                    if(c.contact.kind!=ContactKind::InfinitePlane)continue;
                    const auto id=bodies_[c.key.a].kind==BodyKind::InfinitePlane?c.key.b:c.key.a;
                    if(!isolated_floor[id])continue;
                }
"""
assert s.count(old)==1
dst.write_text(s.replace(old,new))
