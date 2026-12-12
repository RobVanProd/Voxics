#!/usr/bin/env python3
"""Ablate sharing the compiled target bank with fixed surface samples."""
from pathlib import Path
import argparse
import shutil
from atlas_build import HERE,once,assemble,replay

QUEUE='''
        const auto dispatch_sample=[&](const SurfaceSample& sample,Vec3 p,const SdfQuery& value) {
            const auto count=candidates.size(),recoveries=stats.compatible_exit_recoveries;
            emit(sample,p,value);
            if(fixed_work::enabled && candidates.size()!=count && stats.compatible_exit_recoveries==recoveries)
                aliases.remember(sample,candidates.size());
        };
        const auto& grid_for_samples=*target.shape;
        const bool can_sample=grid_for_samples.bank_.size()==4096 && boundedFieldArithmetic() && atlas::supported();
        atlas::Samples sampled;
        const auto flush_samples=[&] {
            if(!sampled.size)return;
            const auto active=atlas::sample(sampled,grid_for_samples.bank_,grid_for_samples.h_,grid_for_samples.field_spacing_);
            stats.sdf_queries+=sampled.size;
            stats.full_field_probes+=sampled.size;
            for(unsigned j=0;j<sampled.size;++j) {
                const auto p=sampled.at(j);
                if(active&(1u<<j))dispatch_sample(*sampled.source[j],p,sampled.get(j));
                else dispatch_sample(*sampled.source[j],p,query(p));
            }
            sampled.size=0;
        };
'''
APPLY='''                if(can_sample) {
                    sampled.add(sample,target_point);
                    if(sampled.size==8)flush_samples();
                }else dispatch_sample(sample,target_point,query(target_point));'''


def add(c):
    k='        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {'
    a=c.index('                const auto count=candidates.size(),recoveries=',c.index(k))
    b=c.index('            }\n        }\n        // Local projected',a)
    c=c[:a]+APPLY+'\n'+c[b:]
    c=once(c,k,QUEUE+k)
    k='        // Local projected descent over an exposed rectangle also searches its'
    return '#include "atlas_samples.hpp"\n'+once(c,k,'        flush_samples();\n'+k)


def clone(src,d):
    d.mkdir(parents=True)
    for k in ('include','src','tests','apps','build','reports'):
        shutil.copytree(src/k,d/k)
    shutil.copy(HERE/'atlas_samples.hpp',d/'src/atlas_samples.hpp')
    c=d/'src/collision.cpp'
    c.write_text(add(c.read_text()))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('src','output','tape','base'):p.add_argument(k,type=Path)
    a=p.parse_args()
    d=a.output.resolve()
    clone(a.src,d)
    obj,r=assemble(d,False,False)
    replay(obj,r,a.tape.resolve(),a.base)
