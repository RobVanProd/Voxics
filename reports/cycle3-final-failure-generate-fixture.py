#!/usr/bin/env python3
"""Recover complete captured records without rewriting interrupted artifacts."""
from pathlib import Path
import json

REPORTS=Path(__file__).resolve().parent
recovered=json.loads((REPORTS/'cycle3-final-failure-recovered.json').read_text())
maps=json.loads((REPORTS/'cycle3-final-failure-maps.json').read_text())
raw=[json.loads(line) for line in (REPORTS/'cycle3-final-contact-raw.jsonl').read_text().splitlines()]
final=next(row for row in reversed(raw) if row.get('phase')=='final_pool_reporting' and row['tick']==131)
def vec(v): return '{'+','.join(format(x,'.17g') for x in v)+'}'
out=['#pragma once','#include "voxics/world.hpp"','#include <vector>',
     '// Diagnostic fixtures from the one interrupted9fd6f79 replay.',
     '// Complete observed prefix248. Public construction means cold cache.',
     'namespace voxics::final_failure_fixture {']
def function(name,bodies):
    out.append('inline std::vector<BodyId> '+name+'(World& world) {\n    std::vector<BodyId> ids;')
    for body in bodies:
        m=maps[str(body['id'])];d=m['dimensions'];occupied=m['occupied_voxels']
        out.append('    { // Original body '+str(body['id'])+'\n        BrickMap map('+vec(d)+','+format(m['voxel_size'],'.17g')+');')
        if len(occupied)==d[0]*d[1]*d[2]:
            out.append(f'        for(int z=0;z<{d[2]};++z)for(int y=0;y<{d[1]};++y)for(int x=0;x<{d[0]};++x)map.setVoxel(x,y,z,1);')
        else:
            out.append('        const IVec3 occupied[]={'+','.join(vec(v) for v in occupied)+'};\n        for(auto p:occupied)map.setVoxel(p,1);')
        orientation=body.get('orientation',body.get('orientation_wxyz'))
        static=body.get('static',False)
        out.append('        ids.push_back(world.addBody(std::move(map),{'+vec(body['grid_origin'])+','+vec(orientation)+'},'+str(static).lower()+','+vec(body['linear'])+','+vec(body['angular'])+'));\n    }')
    out.append('    return ids;\n}')
for snap in recovered['recovered_complete_states']:
    bodies={b['id']:b for b in snap['bodies']}
    tick=snap['completed_ticks']
    function('pair'+str(tick),[bodies[i] for i in (24,60)])
    function('column'+str(tick),[bodies[i] for i in (0,24,60,96)])
function('staticWorst131',[final['a'],final['b']])
function('freefall248',[recovered['last_body185_state']['body']])
out.append('} // namespace voxics::final_failure_fixture')
(REPORTS/'cycle3-final-failure-fixture.hpp').write_text('\n'.join(out)+'\n')
print('Generated public cold fixtures129/130, static131, and freefall248 from complete persisted records.')
