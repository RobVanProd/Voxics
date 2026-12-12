// Gravity and inertia setup already done for the normal substep.
// Dry run uses the unaltered coverage flags (not the new requests).
if(!requests.empty()) {
    if(mode<2 || narrowphase_executor_ || !fixed_work::enabled)throw std::runtime_error("preview scope");
    std::vector<std::pair<Vec3,Vec3>> saved;
    for(const auto& b:bodies_)saved.emplace_back(b.linear_velocity,b.angular_velocity);
    auto dry=constraints;
    ContactBlockMetrics preview_stats{};
    fixed_work::solve<UnionFind>(dry,bodies_,inverse_inertia,solved_impulses,
        config_,h,nullptr,preview_stats,velocityEndpoint,tangents,[](std::size_t,const Constraint&){});
    UnionFind groups(count);
    std::vector<std::vector<Vec3>> footprint(count);
    for(const auto& row:dry) {
        const auto a=row.key.a,b=row.key.b;
        if(!bodies_[a].is_static && !bodies_[b].is_static)groups.join(a,b);
        if(row.normal_impulse>0){
            if(row.contact.normal.y>0)footprint[a].push_back(row.contact.local_a);
            if(row.contact.normal.y<0)footprint[b].push_back(row.contact.local_b);
        }
    }
    std::map<std::size_t,std::vector<c13::Request>> cohorts;
    for(const auto& request:requests){
        if(groups.root(request.a)!=groups.root(request.b))
            throw std::runtime_error("unlinked request");
        cohorts[groups.root(request.a)].push_back(request);
    }
    for(const auto& [root,edges]:cohorts){
        std::array<double,4> peak{};
        std::size_t retained=0,extra=0;
        const auto score=[&](BodyId a,BodyId b,const Contact& p,bool raw) {
            if(bodies_[a].is_static || bodies_[b].is_static ||
               groups.root(a)!=root || groups.root(b)!=root)return;
            if(raw)++extra;else ++retained;
            for(unsigned k=1;k<=4;++k) {
                const auto movement=c13::delta(bodies_[a],p.local_a,k*h)-
                                    c13::delta(bodies_[b],p.local_b,k*h);
                const double depth=-p.separation-dot(movement,p.normal);
                if(!std::isfinite(depth))throw std::runtime_error("nonfinite prediction");
                peak[k-1]=std::max(peak[k-1],depth);
            }
        };
        for(const auto& row:dry)score(row.key.a,row.key.b,row.contact,false);
        for(const auto& x:raw_samples)score(x.a,x.b,x.p,true);
        if(!retained)throw std::runtime_error("missing dynamic rows");
        const bool risk=*std::max_element(peak.begin(),peak.end())>.025;
        if(mode==3 || risk)for(const auto& edge:edges) {
            bool found=false;
            for(auto& row:constraints)if(row.key.a==edge.a && row.key.b==edge.b){
                row.coverage_turnover=true;
                found=true;
            }
            if(!found)throw std::runtime_error("missing request rows");
            std::cout<<"B,"<<substep<<','<<edge.a<<','<<edge.b<<'\n';
        }
        c13::Audit audit{substep,{}};
        std::cout<<"U,"<<mode<<','<<substep<<','<<root<<','<<retained<<','<<extra<<','<<risk;
        for(double depth:peak)std::cout<<','<<depth;
        std::cout<<',';
        for(auto& e:edges)std::cout<<e.a<<':'<<e.b<<';';
        std::cout<<',';
        for(const auto& b:bodies_)if(!b.is_static && groups.root(b.id)==root) {
            audit.ids.push_back(b.id);
            std::cout<<b.id<<':';
            for(unsigned k=0;k<=4;++k)
                std::cout<<c13::covered(b,footprint[b.id],k*h);
            std::cout<<';';
        }
        std::cout<<'\n';
        groups_seen.push_back(std::move(audit));
    }
    for(auto& b:bodies_){
        b.linear_velocity=saved.at(b.id).first;b.angular_velocity=saved.at(b.id).second;
    }
}
