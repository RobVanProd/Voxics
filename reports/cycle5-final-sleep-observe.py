#!/usr/bin/env python3
"""Observe the exhausted final engine without changing any physical operation."""
import csv
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import time

ROOT=Path(__file__).resolve().parents[1]
ENGINE='2b21edcf97fcdddf23c7404e686efdb93a9fd7fd'
EXPORT=ROOT/'build/cycle5-final-sleep-observer'
PREFIX=ROOT/'reports/cycle5-final-sleep-observation'
TRACE=EXPORT/'sleep-trace.jsonl'
ARCHIVE=ROOT/'reports/cycle5-final-sleep-trace.jsonl.gz'
MANIFEST=ROOT/'reports/cycle5-final-sleep-observation.manifest.json'
sha=lambda data:hashlib.sha256(data).hexdigest()

def main():
    assert not EXPORT.exists() and not ARCHIVE.exists() and not MANIFEST.exists()
    official=json.loads((ROOT/'reports/cycle5-attempt3-gate1.manifest.json').read_text())
    objects_manifest=json.loads((ROOT/'reports/cycle5-attempt3-column.manifest.json').read_text())
    assert official['source_commit']==ENGINE==objects_manifest['source_commit']
    before={p:sha((ROOT/p).read_bytes()) for p in official['source_sha256'] if p.startswith(('src/','include/','apps/'))}
    EXPORT.mkdir(parents=True)
    exported={}
    for p in ['include/voxics/brickmap.hpp','include/voxics/collision.hpp','include/voxics/math.hpp',
              'include/voxics/world.hpp','tests/overlap_oracle.hpp','apps/gate1_bench.cpp','src/world.cpp']:
        data=subprocess.check_output(['git','show',f'{ENGINE}:{p}'],cwd=ROOT)
        assert sha(data)==official['source_sha256'][p],p
        target=EXPORT/p;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        exported[p]=sha(data)
    source=EXPORT/'src/world.cpp';world=source.read_text()
    def insert(marker,addition,before=False):
        nonlocal world
        assert world.count(marker)==1,marker
        world=world.replace(marker,addition+marker if before else marker+addition)
    insert('#include <limits>','\n#include <iostream>\n#include <iomanip>')
    insert('using Clock = std::chrono::steady_clock;\n',
        "void observe_sleep_vector(Vec3 v) {std::cerr<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}\n")
    insert('            const CacheMatches matches=matchContactCache(manifold,previous,pair_key,match_distance,margin);\n',r'''
            if(tick_+1>=240 && tick_+1<=360) {
                std::cerr<<std::setprecision(17)<<"{\"type\":\"matches\",\"tick\":"<<tick_+1
                    <<",\"substep\":"<<substep<<",\"pair\":["<<a.id<<','<<b.id<<"],\"rows\":[";
                for(unsigned j=0;j<manifold.count;++j) {
                    if(j)std::cerr<<',';
                    const auto& c=manifold.contacts[j];
                    double closest=std::numeric_limits<double>::infinity();
                    for(const auto& old:previous)if(old.key.revision_a==a.map.revision()
                        && old.key.revision_b==b.map.revision() && old.key.kind==c.kind
                        && dot(old.impulse.normal,c.normal)>.98)
                        closest=std::min(closest,std::max(length(old.impulse.local_a-c.local_a),
                            length(old.impulse.local_b-c.local_b)));
                    std::cerr<<"{\"feature\":"<<c.feature_id<<",\"match\":"<<matches.previous[j]
                        <<",\"miss\":"<<static_cast<unsigned>(matches.miss[j])
                        <<",\"gap\":"<<c.separation<<",\"closest_compatible_anchor_m\":";
                    if(std::isfinite(closest))std::cerr<<closest;else std::cerr<<"null";
                    std::cerr<<",\"same_feature_previous\":";
                    bool same_feature=false;
                    for(const auto& old:previous)same_feature|=old.key.feature==c.feature_id;
                    std::cerr<<same_feature<<",\"cached_normal_impulse\":";
                    if(matches.previous[j]>=0)std::cerr<<previous[static_cast<std::size_t>(matches.previous[j])].impulse.normal_impulse;
                    else std::cerr<<"null";
                    std::cerr<<'}';
                }
                std::cerr<<"]}\n";
            }
''')
    insert('        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;\n',r'''
        if(tick_+1>=240 && tick_+1<=360 && !b.sleeping) {
            std::size_t observed_root=b.id;
            while(sleep_uf.parent[observed_root]!=observed_root)observed_root=sleep_uf.parent[observed_root];
            std::cerr<<std::setprecision(17)<<"{\"type\":\"predicate\",\"tick\":"<<tick_+1
                <<",\"body\":"<<b.id<<",\"island\":"<<observed_root
                <<",\"speed\":"<<speed<<",\"angular\":"<<angular
                <<",\"correction_speed\":"<<correction_speed<<",\"correction_angular\":"<<correction_angular
                <<",\"final_depth\":"<<body_penetration[b.id]<<",\"discovery_depth\":"<<discovery_penetration[b.id]
                <<",\"envelope_valid\":"<<envelope_valid_tick[b.id]<<",\"supported\":"<<supported[observed_root]
                <<",\"quiet\":"<<quiet<<",\"timer_before\":"<<b.sleep_timer<<",\"velocity\":";
            observe_sleep_vector(b.linear_velocity);std::cerr<<",\"angular_velocity\":";
            observe_sleep_vector(b.angular_velocity);std::cerr<<"}\n";
        }
''',True)
    insert('    ++tick_;\n',r'''
    if(tick_+1>=240 && tick_+1<=360) {
        std::cerr<<std::setprecision(17)<<"{\"type\":\"awake\",\"tick\":"<<tick_+1<<",\"bodies\":[";
        bool first=true;
        for(const auto& b:bodies_)if(!b.is_static&&!b.sleeping) {
            if(!first)std::cerr<<',';
            first=false;
            std::size_t observed_root=b.id;
            while(sleep_uf.parent[observed_root]!=observed_root)observed_root=sleep_uf.parent[observed_root];
            std::cerr<<"{\"id\":"<<b.id<<",\"island\":"<<observed_root<<",\"timer\":"<<b.sleep_timer
                <<",\"island_min_timer\":"<<quiet_time[observed_root]<<",\"position\":";
            observe_sleep_vector(b.position);std::cerr<<'}';
        }
        std::cerr<<"],\"links\":[";first=true;
        for(const auto& l:links_)if((!bodies_[l.a].is_static&&!bodies_[l.a].sleeping)
            ||(!bodies_[l.b].is_static&&!bodies_[l.b].sleeping)) {
            if(!first)std::cerr<<',';
            first=false;std::cerr<<'['<<l.a<<','<<l.b<<']';
        }
        std::cerr<<"]}\n";
    }
    if(tick_+1==240 || tick_+1==300 || tick_+1==360) {
        std::cerr<<std::setprecision(17)<<"{\"type\":\"cache\",\"tick\":"<<tick_+1<<",\"rows\":[";
        bool first=true;
        for(const auto& [key,value]:cache_)if((!bodies_[key.a].is_static&&!bodies_[key.a].sleeping)
            ||(!bodies_[key.b].is_static&&!bodies_[key.b].sleeping)) {
            if(!first)std::cerr<<',';
            first=false;
            std::cerr<<"{\"pair\":["<<key.a<<','<<key.b<<"],\"feature\":"<<key.feature
                <<",\"kind\":"<<static_cast<unsigned>(key.kind)<<",\"revisions\":["<<key.revision_a<<','<<key.revision_b
                <<"],\"current_revisions\":["<<bodies_[key.a].map.revision()<<','<<bodies_[key.b].map.revision()
                <<"],\"J\":"<<value.normal_impulse<<",\"normal\":";observe_sleep_vector(value.normal);
            std::cerr<<",\"tangent\":";observe_sleep_vector(value.tangent);
            std::cerr<<",\"local_a\":";observe_sleep_vector(value.local_a);
            std::cerr<<",\"local_b\":";observe_sleep_vector(value.local_b);std::cerr<<'}';
        }
        std::cerr<<"]}\n";
    }
''',True)
    source.write_text(world)
    archived_source=ROOT/'reports/cycle5-final-sleep-world.cpp';archived_source.write_text(world)
    app=EXPORT/'apps/gate1_bench.cpp';app_source=app.read_text()
    marker='        csv.close();\n';assert app_source.count(marker)==1
    addition='''        // Observation only: static poses/occupancy, not a causal restart.
        std::vector<BodyId> observed_awake_ids{floor_id};
        for(const auto& body:world.bodies())if(!body.is_static&&!body.sleeping)observed_awake_ids.push_back(body.id);
        savePeakSnapshot(opt.output+"-awake-pose.json",peakSnapshot(world,opt.fixture,world.stateHash(),
            "final_awake_static_pose",0,observed_awake_ids),"final_awake_static_pose");
'''
    app.write_text(app_source.replace(marker,marker+addition))
    archived_app=ROOT/'reports/cycle5-final-sleep-bench.cpp';archived_app.write_text(app.read_text())
    objects=[]
    for name in ['brickmap','collision','manifold','plane']:
        p=f'build/{name}.o';data=(ROOT/p).read_bytes()
        assert sha(data)==objects_manifest['object_sha256'][p],p
        target=EXPORT/f'{name}.o';target.write_bytes(data);objects.append(str(target))
    binary=EXPORT/'sleep_observer'
    command=['g++','-I'+str(EXPORT/'include'),'-I'+str(EXPORT/'tests'),'-O3','-DNDEBUG','-std=c++20',
        '-Wall','-Wextra','-Wpedantic','-ffp-contract=off',str(app),str(source),*objects,'-o',str(binary)]
    with (ROOT/'reports/cycle5-final-sleep-build.log').open('w') as log:
        subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT,check=True)
    print('Compiled isolated observer; starting identical 216-body/360-tick replay.',flush=True)
    run=[str(binary),'--output',str(PREFIX),'--count','216','--frames','360','--seed','1448040521','--fixture','infinite-plane-v2']
    start=time.monotonic()
    with Path(str(PREFIX)+'.log').open('w') as log,TRACE.open('w') as trace:
        process=subprocess.Popen(run,cwd=ROOT,stdout=subprocess.PIPE,stderr=trace,text=True)
        for line in process.stdout:
            log.write(line);log.flush();print(line,end='',flush=True)
        result=process.wait()
    raw=TRACE.read_bytes();lines=raw.splitlines();half=len(lines)//2
    repeated=len(lines)%2==0 and lines[:half]==lines[half:]
    with ARCHIVE.open('wb') as out:
        with gzip.GzipFile(filename='',fileobj=out,mode='wb',mtime=0) as stream:stream.write(raw)
    original=list(csv.DictReader((ROOT/'reports/cycle5-attempt3-gate1.csv').open()))
    observed=list(csv.DictReader(Path(str(PREFIX)+'.csv').open()))
    ignored={'physics_ms','broadphase_ms','narrowphase_ms','solver_ms','oracle_ms'}
    differences=[(a['tick'],k,a[k],b[k]) for a,b in zip(original,observed) for k in a if k not in ignored and a[k]!=b[k]]
    after={p:sha((ROOT/p).read_bytes()) for p in before}
    result_json=json.loads(Path(str(PREFIX)+'.json').read_text())
    report={'engine_commit':ENGINE,'observer_only':True,'compile_command':command,'run_command':run,
        'exit_code':result,'observed_wall_s_not_performance':time.monotonic()-start,
        'frozen_export_sha256':exported,'instrumented_world_sha256':sha(source.read_bytes()),
        'instrumented_benchmark_sha256':sha(app.read_bytes()),'binary_sha256':sha(binary.read_bytes()),
        'verified_object_provenance':'reports/cycle5-attempt3-column.manifest.json',
        'engine_source_unchanged':before==after,'observed_ticks':len(observed),
        'matching_official_hashes':sum(a['state_hash']==b['state_hash'] for a,b in zip(original,observed)),
        'non_timing_csv_identical':not differences,'excluded_timing_columns':sorted(ignored),
        'replay_bit_identical':result_json['replay_bit_identical'],'replay_compared_ticks':result_json['replay_compared_ticks'],
        'trace_replay_byte_identical':repeated,'trace_lines_including_replay':len(lines),
        'trace_window_inclusive':[240,360],'trace_raw_sha256':sha(raw),
        'trace_raw_location':str(TRACE.relative_to(ROOT)),'differences':differences,
        'output_sha256':{str(p.relative_to(ROOT)):sha(p.read_bytes()) for p in
            [ARCHIVE,archived_source,archived_app,Path(str(PREFIX)+'.csv'),Path(str(PREFIX)+'.json'),
             Path(str(PREFIX)+'-awake-pose.json')]}}
    MANIFEST.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in
        ['frozen_export_sha256','output_sha256','compile_command','run_command']},indent=2),flush=True)
    assert len(observed)==360 and not differences and repeated and before==after
    assert result_json['replay_bit_identical'] and result_json['replay_compared_ticks']==360

if __name__=='__main__':main()
