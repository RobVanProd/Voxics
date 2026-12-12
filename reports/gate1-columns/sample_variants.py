#!/usr/bin/env python3
"""Pack in-box ordinary points, preserving source identity and emission order."""
import argparse
from pathlib import Path

from derivative_variants import variant
from pair_capture import require
from pair_report import sha
from pair_exact import link


def pack(source,wide):
    source=variant(source,True,False)
    pos=source.index("        for(const SurfaceSampleGroup& group:",source.index("fixed_work::SampleAliases aliases("))
    end=source.index("        // Local projected descent",pos)
    first=source.index("        const CollisionShape& grid=",end)
    last=source.index("        for(const SurfacePatch& patch:",first)
    code=source[first:last]+"""        Vec3 point_batch[4];
        const SurfaceSample* sample_batch[4];
        unsigned used=0;
        const auto flush=[&]() {
"""
    if wide:
        code+="""            fixed_work::CellQuad cells;
            const bool packed=used==4 && cells.lookup(field,point_batch);
            if(packed) {
                cells.evaluate(.25*field.h,field.gradient_scale);
                stats.sdf_queries+=4;stats.full_field_probes+=4;
            }
"""
    code+="""            for(unsigned i=0;i<used;++i) {
                const auto& sample=*sample_batch[i];
                const auto target_point=point_batch[i];
                const auto count=candidates.size(),recoveries=stats.compatible_exit_recoveries;
"""
    if wide:
        code+="""                const auto raw=packed?cells.finish(field,i):query(target_point);
                if(packed)stats.boundary_normal_queries+=raw.boundary_normal;
                emit(sample,target_point,raw);
"""
    else:
        code+="""                emit(sample,target_point,query(target_point));
"""
    code+="""                if(candidates.size()!=count && stats.compatible_exit_recoveries==recoveries)
                    aliases.remember(sample,candidates.size());
            }
            used=0;
        };
        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {
            if(!group.bounds.overlaps(region)) continue;
            for(std::size_t i=group.first;i<group.first+group.count;++i) {
                const SurfaceSample& sample=samples[i];
                const Vec3 target_point=relative.apply(sample.local_position);
                if(!target_bounds.contains(target_point)) continue;
                point_batch[used]=target_point;
                sample_batch[used++]=&sample;
                if(used==4)flush();
            }
        }
        if(used!=0)flush();
"""
    return ('#include "sample_packet.hpp"\n' if wide else '')+source[:pos]+code+source[end:first]+source[last:]


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("mode",choices=["gather","quad"])
    a=p.parse_args()
    require(sha(a.base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L")
    code=pack((a.base/"collision.cpp").read_text(),a.mode=="quad")
    link(a.out.resolve(),code,a.base.resolve(),isa=["-mavx2"])
