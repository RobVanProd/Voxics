"""Poke the same native position algebra on copies, never re-query geometry."""
import sys
from pathlib import Path
base,out=map(Path,sys.argv[1:])
s=(base/'world.cpp').read_text()
old='''            const double stock=minimum(d.linear_velocity,d.angular_velocity,false);
            const double margin=first->margin;'''
new='''            const auto projectedGap=[&](Body copy, const std::vector<Constraint>& rows) {
                copy.position+=copy.linear_velocity*h;
                copy.orientation=integrateOrientation(copy.orientation,copy.angular_velocity,h);
                const Vec3 initial_position=copy.position;
                for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {
                    Vec3 displacement{},angle{};
                    const Mat3 ic=copy.worldInverseInertia();
                    const Mat3 ip=p.worldInverseInertia();
                    for(const auto& row:rows) {
                        const Body& pa=witness.plane_a?p:copy;
                        const Body& pb=witness.plane_a?copy:p;
                        auto c=row.contact;
                        const Vec3 ra=rotate(pa.orientation,c.local_a-pa.local_com);
                        const Vec3 rb=rotate(pb.orientation,c.local_b-pb.local_com);
                        c.separation=dot(pa.position-pb.position+ra-rb,c.normal)+row.separation_offset;
                        const Vec3 zero{};
                        const auto delta=projectPositionRow(pa,pb,c,witness.plane_a?ip:ic,witness.plane_a?ic:ip,
                            witness.plane_a?zero:displacement,witness.plane_a?displacement:zero,
                            witness.plane_a?zero:angle,witness.plane_a?angle:zero,
                            radii[pa.id],radii[pb.id],config_);
                        if(delta.active) {
                            displacement+=witness.plane_a?delta.translation_b:delta.translation_a;
                            angle+=witness.plane_a?delta.rotation_b:delta.rotation_a;
                        }
                    }
                    const double motion=length(displacement)+radii[id]*length(angle);
                    if(motion>config_.max_position_surface_motion_m) {
                        const double scale=config_.max_position_surface_motion_m/motion;
                        displacement*=scale;angle*=scale;
                    }
                    if(lengthSquared(displacement)!=0 || lengthSquared(angle)!=0) {
                        copy.position+=displacement;
                        copy.orientation=integrateRotation(copy.orientation,angle);
                    }
                }
                const auto normal_body=rotate(conjugate(copy.orientation),n);
                double min_post=std::numeric_limits<double>::infinity();
                for(const auto& c:witness.raw){
                    const Vec3 local=(witness.plane_a?c.local_b:c.local_a)-copy.local_com;
                    min_post=std::min(min_post,height+dot(copy.linear_velocity,n)*h+
                        dot(copy.position-initial_position,n)+dot(normal_body,local));
                }
                return min_post;
            };
            std::vector<Constraint> stock_rows;
            for(const auto& row:constraints)
                if(row.key.a==first->key.a && row.key.b==first->key.b)stock_rows.push_back(row);
            const double stock=projectedGap(d,stock_rows);
            const double margin=first->margin;'''
assert s.count(old)==1
s=s.replace(old,new)
assert s.count('const double score=minimum(copy.linear_velocity,copy.angular_velocity,false);')==1
s=s.replace('const double score=minimum(copy.linear_velocity,copy.angular_velocity,false);','const double score=projectedGap(copy,rebuilt);')
(out/'world.cpp').write_text(s)
