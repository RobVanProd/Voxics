#!/usr/bin/env python3
"""Observe the result of physically checked **detached** reaction impulses."""
from hashlib import sha256
import sys

source = sys.stdin.buffer.read()
if sha256(source).hexdigest() != "5882b004c1df01c9a5c92daaead7837a8124b30e98725200e2021cd40c585c74":
    raise SystemExit("re-audit detached algebra before receiving external impulses")
source = source.decode("ascii")
needle = "        solveVelocities(constraints,"
if source.count(needle) != 1:
    raise SystemExit("ambiguous velocity insertion")
print(source.replace(needle, r"""
        bool external=false;
        std::cin>>external;
        if(external) {
            // Start at G, apply the TOTAL reaction of each point once.
            // Never take a velocity, unverified duplicate or arbitrary kick.
            for(auto& c:constraints) {
                BodyId a_id,b_id;
                std::uint64_t f;
                Vec3 t; double l;
                std::cin>>a_id>>b_id>>f>>l>>t.x>>t.y>>t.z;
                if(a_id!=c.key.a || b_id!=c.key.b || f!=c.key.feature || !std::isfinite(l) ||
                    !finite(t) || l<0 || length(t)>config_.friction*l+1e-10 ||
                    std::abs(dot(t,c.contact.normal))>1e-10)
                    throw std::runtime_error("external contact key or impulse cone");
                c.normal_impulse=l; c.tangent=t;
                Body& a=bodies_.at(a_id); Body& b=bodies_.at(b_id);
                const Vec3 ra=rotate(a.orientation,c.contact.local_a-a.local_com);
                const Vec3 rb=rotate(b.orientation,c.contact.local_b-b.local_com);
                impulse(velocityEndpoint(a,a.linear_velocity,a.angular_velocity),
                        velocityEndpoint(b,b.linear_velocity,b.angular_velocity),ra,rb,
                        c.contact.normal*l+t,inverse_inertia[a_id],inverse_inertia[b_id]);
            }
            double gap=0;
            for(const auto& b:bodies_)if(!b.is_static) {
                Vec3 v,w; std::cin>>v.x>>v.y>>v.z>>w.x>>w.y>>w.z;
                if(!finite(v)||!finite(w))throw std::runtime_error("external witness finite");
                gap=std::max({gap,length(v-b.linear_velocity),length(w-b.angular_velocity)});
            }
            if(!(gap<1e-10))throw std::runtime_error("independent momentum reconstruction");
        } else
"""+needle), end="")
