#!/usr/bin/env python3
"""Observation-only export of frozen Cycle 5 Attempt 2; no production edits."""
import csv
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import time

ROOT=Path(__file__).resolve().parents[1]
REV='7726c0f39c82afab04daab132de6cce87c437824'
OUT=ROOT/'build/cycle5-attempt2-cache-pair-observer'
PREFIX=ROOT/'reports/cycle5-attempt2-cache-pair-replay'
TRACE=OUT/'cache-trace.jsonl'
ARCHIVE=ROOT/'reports/cycle5-attempt2-cache-pair-trace.jsonl.gz'
MANIFEST=ROOT/'reports/cycle5-attempt2-cache-pair-trace.manifest.json'
SOURCE=ROOT/'reports/cycle5-attempt2-cache-pair-trace-world.cpp'
sha=lambda b:hashlib.sha256(b).hexdigest()

def main():
    for path in (TRACE,ARCHIVE,MANIFEST,SOURCE,Path(str(PREFIX)+'.json')):
        if path.exists():raise RuntimeError(f'refusing to overwrite {path}')
    baseline=json.loads((ROOT/'reports/cycle5-attempt2-column.manifest.json').read_text())
    before={p:sha((ROOT/p).read_bytes()) for p in baseline['source_sha256'] if p.startswith(('src/','include/'))}
    OUT.mkdir(parents=True,exist_ok=False)
    paths=['include/voxics/brickmap.hpp','include/voxics/collision.hpp','include/voxics/math.hpp',
           'include/voxics/world.hpp','tests/overlap_oracle.hpp','reports/cycle5-column-check.cpp']
    for p in paths:
        content=subprocess.check_output(['git','show',f'{REV}:{p}'],cwd=ROOT)
        if sha(content)!=baseline['source_sha256'][p]:raise RuntimeError(f'export differs: {p}')
        target=OUT/p;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(content)
    world=subprocess.check_output(['git','show',f'{REV}:src/world.cpp'],cwd=ROOT).decode()
    if sha(world.encode())!=baseline['source_sha256']['src/world.cpp']:raise RuntimeError('world provenance differs')
    def insert(marker,addition,before=False):
        nonlocal world
        if world.count(marker)!=1:raise RuntimeError(f'instrumentation site changed: {marker}')
        world=world.replace(marker,addition+marker if before else marker+addition)
    insert('#include <limits>','\n#include <iostream>\n#include <iomanip>')
    insert('using Clock = std::chrono::steady_clock;\n',
        "void observe_cycle5_vector(Vec3 v) {std::cerr<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}\n")
    insert('            const CacheMatches matches=matchContactCache(manifold,previous,pair_key,match_distance,margin);\n',r'''
            // Observation only: matching/geometry/impulses remain untouched.
            if(tick_+1==112 || tick_+1==141) {
                std::cerr<<std::setprecision(17)<<"{\"type\":\"correspondence\",\"tick\":"<<tick_+1
                    <<",\"substep\":"<<substep<<",\"pair\":["<<a.id<<','<<b.id<<"],\"current\":[";
                for(unsigned j=0;j<manifold.count;++j) {
                    if(j)std::cerr<<',';
                    const auto& c=manifold.contacts[j];
                    std::cerr<<"{\"feature\":"<<c.feature_id<<",\"gap\":"<<c.separation
                        <<",\"normal\":";observe_cycle5_vector(c.normal);
                    std::cerr<<",\"a\":";observe_cycle5_vector(c.local_a);
                    std::cerr<<",\"b\":";observe_cycle5_vector(c.local_b);
                    std::cerr<<",\"match\":"<<matches.previous[j]
                        <<",\"miss\":"<<static_cast<unsigned>(matches.miss[j])
                        <<",\"accepted_anchor_distance\":"<<matches.anchor_distance[j]<<'}';
                }
                std::cerr<<"],\"previous\":[";
                for(unsigned j=0;j<previous.size();++j) {
                    if(j)std::cerr<<',';
                    const auto& c=previous[j];
                    std::cerr<<"{\"feature\":"<<c.key.feature<<",\"J\":"<<c.impulse.normal_impulse
                        <<",\"tangent\":";observe_cycle5_vector(c.impulse.tangent);
                    std::cerr<<",\"normal\":";observe_cycle5_vector(c.impulse.normal);
                    std::cerr<<",\"a\":";observe_cycle5_vector(c.impulse.local_a);
                    std::cerr<<",\"b\":";observe_cycle5_vector(c.impulse.local_b);
                    std::cerr<<'}';
                }
                std::cerr<<"]}\n";
            }
''')
    insert('    // This contains only the immediately preceding discovery/velocity-solve\n',r'''
    const auto observe_velocity=[&](const std::vector<Constraint>& rows,unsigned substep,
                                    const char* phase,unsigned iteration=0) {
        if(tick_+1!=112 && tick_+1!=141)return;
        std::cerr<<std::setprecision(17)<<"{\"type\":\"velocity\",\"tick\":"<<tick_+1
            <<",\"substep\":"<<substep<<",\"phase\":\""<<phase<<"\",\"iteration\":"<<iteration
            <<",\"bodies\":[";
        bool first=true;
        for(const auto& body:bodies_)if(!body.is_static) {
            if(!first)std::cerr<<',';first=false;
            std::cerr<<"{\"id\":"<<body.id<<",\"position\":";observe_cycle5_vector(body.position);
            std::cerr<<",\"orientation\":["<<body.orientation.w<<','<<body.orientation.x<<','
                <<body.orientation.y<<','<<body.orientation.z<<"],\"v\":";observe_cycle5_vector(body.linear_velocity);
            std::cerr<<",\"w\":";observe_cycle5_vector(body.angular_velocity);std::cerr<<'}';
        }
        std::cerr<<"],\"rows\":[";first=true;
        for(const auto& row:rows) {
            if(!first)std::cerr<<',';first=false;
            const auto& a=bodies_[row.key.a];const auto& b=bodies_[row.key.b];
            const Vec3 ra=rotate(a.orientation,row.contact.local_a-a.local_com);
            const Vec3 rb=rotate(b.orientation,row.contact.local_b-b.local_com);
            const Vec3 relative=relativeVelocity(a,b,ra,rb);
            const double target=row.contact.separation>0?-row.contact.separation/h:row.restitution_target;
            std::cerr<<"{\"pair\":["<<a.id<<','<<b.id<<"],\"feature\":"<<row.key.feature
                <<",\"gap\":"<<row.contact.separation<<",\"J\":"<<row.normal_impulse
                <<",\"normal\":";observe_cycle5_vector(row.contact.normal);
            std::cerr<<",\"tangent\":";observe_cycle5_vector(row.tangent);
            std::cerr<<",\"ra\":";observe_cycle5_vector(ra);
            std::cerr<<",\"rb\":";observe_cycle5_vector(rb);
            std::cerr<<",\"relative\":";observe_cycle5_vector(relative);
            std::cerr<<",\"vn\":"<<dot(relative,row.contact.normal)<<",\"target\":"<<target<<'}';
        }
        std::cerr<<"]}\n";
    };
''',True)
    insert('        const auto velocity_start=Clock::now();\n',
        '        observe_velocity(constraints,substep,"pre_gravity");\n')
    insert('        // Exactly one warm application per substep. Algebraic anchor updates and\n',
        '        observe_velocity(constraints,substep,"pre_warm");\n',True)
    insert('        for(unsigned iteration=0;iteration<config_.velocity_iterations;++iteration) {\n',
        '        observe_velocity(constraints,substep,"post_warm");\n',True)
    insert('                c.tangent=candidate;\n            }\n',
        '            observe_velocity(constraints,substep,"post_iteration",iteration);\n')
    insert('                c.tangent=candidate;\n',r'''
                const auto observation_row=static_cast<unsigned>(&c-constraints.data());
                if(observation_row+1==constraints.size()
                    || constraints[observation_row+1].key.a!=c.key.a
                    || constraints[observation_row+1].key.b!=c.key.b)
                    observe_velocity(constraints,substep,"post_pair",
                        iteration*static_cast<unsigned>(constraints.size())+observation_row);
''')
    SOURCE.write_text('// Frozen7726c0f plus observation-only contact/velocity logging.\n'+world)
    objects=[]
    for name in ('brickmap','collision','manifold','plane'):
        path=f'build/{name}.o';data=(ROOT/path).read_bytes()
        if sha(data)!=baseline['object_sha256'][path]:raise RuntimeError(f'object differs: {path}')
        target=OUT/f'{name}.o';target.write_bytes(data);objects.append(str(target))
    flags=['-I'+str(OUT/'include'),'-I'+str(OUT/'tests'),'-O3','-DNDEBUG','-std=c++20',
           '-Wall','-Wextra','-Wpedantic','-ffp-contract=off']
    binary=OUT/'cache_observer'
    command=['g++',*flags,str(OUT/'reports/cycle5-column-check.cpp'),str(SOURCE),*objects,'-o',str(binary)]
    subprocess.run(command,cwd=ROOT,check=True)
    start=time.monotonic()
    with (ROOT/'reports/cycle5-attempt2-cache-pair-trace.log').open('w') as out,TRACE.open('w') as err:
        result=subprocess.run([str(binary),str(PREFIX)],cwd=ROOT,stdout=out,stderr=err)
    observed=list(csv.DictReader(Path(str(PREFIX)+'-ticks.csv').open()))
    original=list(csv.DictReader((ROOT/'reports/cycle5-attempt2-column-ticks.csv').open()))
    ignored={'physics_ms','broadphase_ms','narrowphase_ms','solver_ms'}
    differences=[(a['tick'],k,a[k],b[k]) for a,b in zip(original,observed) for k in a if k not in ignored and a[k]!=b[k]]
    body_equal=(ROOT/'reports/cycle5-attempt2-column-bodies.csv').read_bytes()==Path(str(PREFIX)+'-bodies.csv').read_bytes()
    trace_lines=TRACE.read_text().splitlines()
    repeated=len(trace_lines)%2==0 and trace_lines[:len(trace_lines)//2]==trace_lines[len(trace_lines)//2:]
    with ARCHIVE.open('wb') as compressed:
        with gzip.GzipFile(filename='',fileobj=compressed,mode='wb',mtime=0) as stream:
            stream.write(TRACE.read_bytes())
    after={p:sha((ROOT/p).read_bytes()) for p in before}
    report={'engine':REV,'observer_only':True,'compile_command':command,'run_command':[str(binary),str(PREFIX)],
        'exit_code':result.returncode,'wall_s':time.monotonic()-start,
        'source_sha256':sha(SOURCE.read_bytes()),'binary_sha256':sha(binary.read_bytes()),
        'engine_source_unchanged':before==after,'ticks':len(observed),
        'matching_state_hashes':sum(a['state_hash']==b['state_hash'] for a,b in zip(original,observed)),
        'all_non_timing_tick_fields_identical':not differences,'body_rows_byte_identical':body_equal,
        'trace_replay_byte_identical':repeated,'trace_records_including_replay':len(trace_lines),
        'differences':differences,'uncompressed_trace_sha256':sha(TRACE.read_bytes()),
        'uncompressed_trace_location':str(TRACE.relative_to(ROOT)),
        'trace_compression':'gzip with empty filename and mtime=0',
        'output_sha256':{str(p.relative_to(ROOT)):sha(p.read_bytes()) for p in
            [ARCHIVE,Path(str(PREFIX)+'.json'),Path(str(PREFIX)+'-ticks.csv'),Path(str(PREFIX)+'-bodies.csv')]}}
    MANIFEST.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('compile_command','source_sha256','binary_sha256','output_sha256')},indent=2))
    if len(observed)!=360 or differences or not body_equal or not repeated or before!=after:
        raise RuntimeError('observer changes physical evidence')

if __name__=='__main__':main()
