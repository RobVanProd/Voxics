#!/usr/bin/env python3
"""Trace frozen Cycle 2 contact reduction without editing production physics.

Reconstructs Body 26 and its floor at the recorded tick-40 poses. Instruments
only the final reporting point of reduceContacts in an isolated source copy.
No World object or simulation step is used.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
REV = '95100aeb7142123f23e12d4de225908e1a2c4587'
INPUT = ROOT / 'reports/cycle2-remaining-failure-floor.json'


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def vec(a):
    return '{' + ','.join(format(float(x), '.17g') for x in a) + '}'


HOOK = r'''
    if(cycle3_trace_stream) {
        auto& trace=*cycle3_trace_stream;
        const auto write_vec=[&](Vec3 p){trace<<'['<<p.x<<','<<p.y<<','<<p.z<<']';};
        trace<<std::setprecision(17)<<"{\n\"candidate_count\":"<<candidates.size()<<",\"candidates\":[";
        for(std::size_t i=0;i<candidates.size();++i) {
            if(i)trace<<',';
            const auto& c=candidates[i];
            trace<<"{\"index\":"<<i<<",\"feature_id\":\""<<c.feature_id
                 <<"\",\"separation_m\":"<<c.separation<<",\"bucket\":"<<normalBucket(c.normal)
                 <<",\"normal_b_to_a\":";write_vec(c.normal);
            trace<<",\"local_a\":";write_vec(c.local_a);
            trace<<",\"local_b\":";write_vec(c.local_b);trace<<'}';
        }
        trace<<"],\n\"groups\":[";bool first=true;
        for(const auto& group:groups) {
            if(group.indices.empty())continue;
            if(!first)trace<<',';first=false;
            trace<<"{\"bucket\":"<<group.bucket<<",\"sorted_candidate_indices\":[";
            for(std::size_t i=0;i<group.indices.size();++i){if(i)trace<<',';trace<<group.indices[i];}
            trace<<"],\"selected_candidate_indices\":[";
            for(std::size_t i=0;i<group.count;++i){if(i)trace<<',';trace<<group.selected[i];}
            trace<<"]}";
        }
        trace<<"],\n\"active_bucket_order\":[";
        for(std::size_t i=0;i<active.size();++i){if(i)trace<<',';trace<<active[i]->bucket;}
        trace<<"],\n\"retained\":[";
        for(unsigned i=0;i<out.count;++i) {
            if(i)trace<<',';const auto& c=out.contacts[i];
            trace<<"{\"feature_id\":\""<<c.feature_id<<"\",\"separation_m\":"<<c.separation
                 <<",\"bucket\":"<<normalBucket(c.normal)<<",\"normal_b_to_a\":";write_vec(c.normal);
            trace<<",\"local_a\":";write_vec(c.local_a);
            trace<<",\"local_b\":";write_vec(c.local_b);trace<<'}';
        }
        trace<<"],\n\"omitted_normal_groups\":"<<stats.omitted_normal_groups<<"\n}\n";
    }
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--prefix', default='reports/cycle3-floor-trace')
    args = parser.parse_args()
    prefix = (ROOT / args.prefix).resolve()
    if ROOT not in prefix.parents:
        parser.error('prefix must be within the checkout')
    outputs = [Path(str(prefix) + suffix) for suffix in ('.json', '.log', '.manifest.json')]
    if any(p.exists() for p in outputs):
        parser.error('refusing to overwrite existing trace evidence')
    fixture = json.loads(INPUT.read_text())
    production_paths = sorted((ROOT/'src').glob('*.cpp')) + sorted((ROOT/'include/voxics').glob('*.hpp'))
    before = {str(p.relative_to(ROOT)): sha(p) for p in production_paths}
    with tempfile.TemporaryDirectory(prefix='voxics-cycle3-floor-trace-') as temporary:
        tmp = Path(temporary)
        frozen = tmp/'frozen'
        frozen.mkdir()
        for relative in before:
            path = frozen/relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(subprocess.check_output(['git','show',REV+':'+relative],cwd=ROOT))
        frozen_hashes = {relative:sha(frozen/relative) for relative in before}
        original = (frozen/'src/collision.cpp').read_text()
        marker = '    stats.reduced_contacts+=out.count;\n'
        if original.count(marker) != 1:
            raise RuntimeError('frozen reducer marker changed')
        modified = original.replace('#include <utility>', '#include <utility>\n#include <ostream>\n#include <iomanip>')
        entry = 'ContactManifold reduceContacts('
        modified = modified.replace(entry, 'std::ostream* cycle3_trace_stream=nullptr;\nvoid setCycle3Trace(std::ostream* stream){cycle3_trace_stream=stream;}\n\n'+entry, 1)
        modified = modified.replace(marker, HOOK+'\n'+marker, 1)
        instrumented = tmp/'collision_instrumented.cpp'
        instrumented.write_text(modified)

        floor = fixture['floor']; body = fixture['body']
        dims = floor['dimensions']
        expected_voxels = {(x,y,z) for z in range(dims[2]) for y in range(dims[1]) for x in range(dims[0])}
        assert set(map(tuple, floor['occupied_voxels'])) == expected_voxels
        driver = tmp/'driver.cpp'
        driver.write_text('''#include "voxics/collision.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace voxics;
namespace voxics {void setCycle3Trace(std::ostream*);}
int main(int argc,char**argv) {
    if(argc!=2)throw std::runtime_error("output path required");
    BrickMap floor('''+vec(dims)+','+format(floor['voxel_size'],'.17g')+''');
    for(int z=0;z<'''+str(dims[2])+''';++z)for(int y=0;y<'''+str(dims[1])+''';++y)for(int x=0;x<'''+str(dims[0])+''';++x)floor.setVoxel(x,y,z,1);
    BrickMap body('''+vec(body['dimensions'])+','+format(body['voxel_size'],'.17g')+''');
    const IVec3 occupied[]={'''+','.join(vec(p) for p in body['occupied_voxels'])+'''};
    for(auto p:occupied)body.setVoxel(p,1);
    CollisionShape floor_shape(floor),body_shape(body);
    const Transform a{'''+vec(floor['after']['grid_origin'])+','+vec(floor['after']['orientation_wxyz'])+'''};
    const Transform b{'''+vec(body['after']['grid_origin'])+','+vec(body['after']['orientation_wxyz'])+'''};
    std::ofstream output(argv[1]);if(!output)throw std::runtime_error("cannot open trace output");
    setCycle3Trace(&output);
    NarrowphaseStats stats;
    const auto result=collide({&floor_shape,a},{&body_shape,b},.025,stats);
    setCycle3Trace(nullptr);
    std::cout<<"Frozen floor trace: candidates="<<stats.candidate_contacts<<" retained="<<unsigned(result.count)<<" world_steps=0\\n";
}
''')
        binary=tmp/'trace_floor'
        command=['g++','-std=c++20','-O3','-DNDEBUG','-ffp-contract=off','-I'+str(frozen/'include'),str(frozen/'src/brickmap.cpp'),str(instrumented),str(driver),'-o',str(binary)]
        start=time.time()
        subprocess.run(command,check=True,cwd=ROOT)
        result=subprocess.run([str(binary),str(outputs[0])],check=True,cwd=ROOT,capture_output=True,text=True)
        outputs[1].write_text(result.stdout+result.stderr)
        trace=json.loads(outputs[0].read_text())
        archived=fixture['fresh_manifold_floor_a']['contacts']
        assert trace['candidate_count']==fixture['fresh_manifold_floor_a']['raw_candidates']
        assert len(trace['retained'])==len(archived)
        for current,old in zip(trace['retained'],archived):
            assert current['feature_id']==old['feature_id']
            assert current['separation_m']==old['constraint_separation_m']
            assert current['normal_b_to_a']==old['normal_b_to_a']
            assert current['local_a']==old['local_a']
            assert current['local_b']==old['local_b']
        after={str(p.relative_to(ROOT)):sha(p) for p in production_paths}
        assert before==after
        manifest={
            'diagnostic_only':True,'world_steps':0,'physical_method_changed':False,
            'engine_source_commit':REV,'fixture_sha256':sha(INPUT),
            'frozen_source_sha256':frozen_hashes,'production_source_before':before,
            'production_source_unchanged':before==after,
            'driver_sha256':sha(driver),'instrumented_collision_sha256':sha(instrumented),
            'instrumentation':'serialization after reducer selection and before return; adds no contact or physical method changes',
            'script_sha256':sha(__file__),'binary_sha256':sha(binary),
            'compile_command':command,'run_count':1,'exit_code':result.returncode,
            'all_archived_manifold_fields_bit_identical':True,
            'raw_trace_sha256':sha(outputs[0]),'log_sha256':sha(outputs[1]),
            'wall_s':time.time()-start,
        }
        outputs[2].write_text(json.dumps(manifest,indent=2)+'\n')
        print(result.stdout,end='')
        print('All eight archived contacts match exactly; production source unchanged.')


if __name__=='__main__':
    main()
