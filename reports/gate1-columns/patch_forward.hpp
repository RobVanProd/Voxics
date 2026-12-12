// Build-only extension to the R2 subset calculator. A new stock World
// continuation is observed, never modified by its observations.
namespace voxics {
struct Cycle5CacheTestAccess {
    static void seed(World& world,const std::vector<Cycle5PositionTestAccess::Constraint>& rows) {
        const auto margin=world.config_.contact_margin_voxels*.1;
        if(!world.cache_.empty() || !world.links_.empty() || world.config_.restitution!=0)
            throw std::runtime_error("unexpected start state");
        // Cache rows from discovery, not the reprojected post-position gaps.
        for(const auto& r:rows)if(r.contact.separation<=margin) {
            const auto& c=r.contact;
            const World::CachedImpulse j{c.normal,r.tangent,r.normal_impulse,c.local_a,c.local_b};
            if(!world.cache_.emplace(r.key,j).second)throw std::runtime_error("duplicate key");
        }
    }
};

namespace forward_observer {
struct Snapshot {
    Vec3 p,v,w;
    Quat q;
};
struct Response {
    BodyId a,b;
    std::uint64_t id;
    double gap,normal;
    Vec3 tangent,local_a,local_b;
};
struct Event {
    std::vector<Snapshot> end;
    std::vector<Response> impulses;
};
std::array<Event,4> captures;
void solved(unsigned index,BodyId a,BodyId b,const Contact& c,double lambda,Vec3 tangent) {
    captures.at(index).impulses.push_back({a,b,c.feature_id,c.separation,lambda,tangent,c.local_a,c.local_b});
}
void pose(unsigned index,const World& world) {
    auto& end=captures.at(index).end;
    for(const auto& b:world.bodies())if(!b.is_static)
        end.push_back({b.position,b.linear_velocity,b.angular_velocity,b.orientation});
}
void follow(World& world,unsigned steps) {
    for(auto& c:captures){c.end.clear();c.impulses.clear();}
    const auto metrics=world.step();
    if(metrics.sleeping_bodies || metrics.geometry_refreshes!=4 || metrics.ccd_budget_failures ||
       metrics.candidate_refresh_passes || metrics.analytic_refresh_queries ||
       metrics.position_sdf_queries || metrics.final_sdf_queries)
        throw std::runtime_error("activation, motion or geometry mismatch");
    // The entire stock step has returned. Only now run the external SAT.
    // The other substeps, reset tick clock and sleep counters are NOT metrics.
    auto& bodies=Cycle5PositionTestAccess::values(world);
    for(unsigned index=0;index<steps;++index) {
        const auto& event=captures.at(index);
        if(event.end.size()+1!=bodies.size())throw std::runtime_error("body count");
        for(unsigned i=1;i<bodies.size();++i) {
            const auto& p=event.end.at(i-1);
            auto& b=bodies[i];
            b.position=p.p; b.orientation=p.q; b.linear_velocity=p.v; b.angular_velocity=p.w;
        }
        const auto sat=validateDynamicOverlap(world);
        std::cout<<"S "<<index<<' '<<sat.max_overlap<<' '<<sat.max_overlap_body_a<<' '<<sat.max_overlap_body_b;
        for(const auto& e:event.end) {
            for(auto v:{e.p,e.v,e.w})std::cout<<' '<<v.x<<' '<<v.y<<' '<<v.z;
            std::cout<<' '<<e.q.w<<' '<<e.q.x<<' '<<e.q.y<<' '<<e.q.z;
        }
        std::cout<<' '<<event.impulses.size();
        for(const auto& r:event.impulses) {
            std::cout<<' '<<r.a<<' '<<r.b<<' '<<r.id<<' '<<r.gap<<' '<<r.normal
                     <<' '<<r.tangent.x<<' '<<r.tangent.y<<' '<<r.tangent.z;
            for(auto point:{r.local_a,r.local_b})std::cout<<' '<<point.x<<' '<<point.y<<' '<<point.z;
        }
        std::cout<<'\n';
    }
}
}
}
