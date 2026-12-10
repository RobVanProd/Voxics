#!/usr/bin/env python3
"""Frozen Cycle 5 observation only: CPU samples and coarse inclusive timers."""
import csv, hashlib, json, shutil, subprocess, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE='2b21edcf97fcdddf23c7404e686efdb93a9fd7fd'
EXPORT=ROOT/'build/cycle6-profile-export'
PREFIX=ROOT/'reports/cycle6-profile'
sha=lambda b:hashlib.sha256(b).hexdigest()
HEADER=r'''#pragma once
#include <array>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <sys/time.h>
namespace c6prof {
inline volatile sig_atomic_t running=0, current=0;
inline volatile sig_atomic_t samples[1024]{};
enum Mask:unsigned {World=1,Narrow=2,Pair=4,Surface=8,Patch=16,Reduce=32,Field=64,Project=128,Trace=256,Plane=512};
inline constexpr const char* names[]{"world_step","narrowphase","sdf_pair","surface_walk","patch_walk","manifold_reduce","infinite_plane","geometry_dispatch","cache_hydration","finite_plane_try"};
inline std::uint64_t calls[10]{}, nanoseconds[10]{};
using Clock=std::chrono::steady_clock;
inline Clock::time_point started;inline std::clock_t cpu_started;
struct Scope {
    sig_atomic_t previous;bool active;
    explicit Scope(unsigned bits):previous(current),active(running!=0){if(active)current=previous|static_cast<sig_atomic_t>(bits);}
    ~Scope(){if(active)current=previous;}
};
struct Timed {
    Scope scope;unsigned id;Clock::time_point begin;
    Timed(unsigned index,unsigned bits):scope(bits),id(index),begin(scope.active?Clock::now():Clock::time_point{}){}
    ~Timed(){if(scope.active){nanoseconds[id]+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count());++calls[id];}}
};
inline void handler(int){if(running){const unsigned i=static_cast<unsigned>(current)&1023U;samples[i]=samples[i]+1;}}
inline void start(){
    struct sigaction action{};action.sa_handler=handler;sigemptyset(&action.sa_mask);action.sa_flags=SA_RESTART;
    if(sigaction(SIGPROF,&action,nullptr))throw std::runtime_error("profile sigaction failed");
    current=0;running=1;started=Clock::now();cpu_started=std::clock();
    struct itimerval timer{};timer.it_interval.tv_usec=1000;timer.it_value.tv_usec=1000;
    if(setitimer(ITIMER_PROF,&timer,nullptr))throw std::runtime_error("profile setitimer failed");
}
inline void stop(const std::string& path){
    sigset_t blocked,old;sigemptyset(&blocked);sigaddset(&blocked,SIGPROF);sigprocmask(SIG_BLOCK,&blocked,&old);
    struct itimerval timer{};setitimer(ITIMER_PROF,&timer,nullptr);running=0;
    const auto cpu=std::clock()-cpu_started;
    const auto wall=std::chrono::duration<double,std::milli>(Clock::now()-started).count();
    sigprocmask(SIG_SETMASK,&old,nullptr);
    std::ofstream out(path);out<<std::setprecision(17);
    out<<"{\n\"scope\":\"forward 360 ticks; setup/reset/replay excluded\",\n\"sampling\":\"ITIMER_PROF requested 1000 us; raw delivered samples, no extrapolated phase milliseconds\",\n\"forward_wall_ms\":"<<wall<<",\n\"forward_process_cpu_ms\":"<<1000.0*static_cast<double>(cpu)/CLOCKS_PER_SEC<<",\n\"inclusive_coarse_timers\":[";
    for(unsigned i=0;i<10;++i){if(i)out<<',';out<<"{\"name\":\""<<names[i]<<"\",\"calls\":"<<calls[i]<<",\"ns\":"<<nanoseconds[i]<<'}';}
    out<<"],\n\"samples_by_nested_scope_mask\":[";bool first=true;
    for(unsigned i=0;i<1024;++i)if(samples[i]){if(!first)out<<',';first=false;out<<"{\"mask\":"<<i<<",\"samples\":"<<samples[i]<<'}';}
    out<<"]\n}\n";
}
}
'''
def replace(s,old,new):
    assert s.count(old)==1,(old,s.count(old));return s.replace(old,new)
def add_function_scope(s,signature,scope):
    at=s.index(signature);brace=s.index('{',at)
    return s[:brace+1]+'\n    '+scope+'\n'+s[brace+1:]
def main():
    assert not EXPORT.exists() and not Path(str(PREFIX)+'-manifest.json').exists()
    official=json.loads((ROOT/'reports/cycle5-attempt3-gate1.manifest.json').read_text())
    before={p:sha((ROOT/p).read_bytes()) for p in official['source_sha256'] if p.startswith(('src/','include/','apps/','tests/'))}
    assert all(before[p]==official['source_sha256'][p] for p in before)
    baseline=ROOT/'build/gate1_bench';assert sha(baseline.read_bytes())==official['binary_sha256']
    EXPORT.mkdir(parents=True);exported={}
    files=['include/voxics/brickmap.hpp','include/voxics/collision.hpp','include/voxics/math.hpp','include/voxics/world.hpp','tests/overlap_oracle.hpp','apps/gate1_bench.cpp','src/brickmap.cpp','src/collision.cpp','src/manifold.cpp','src/plane.cpp','src/world.cpp']
    for name in files:
        data=subprocess.check_output(['git','show',f'{ENGINE}:{name}'],cwd=ROOT)
        assert sha(data)==official['source_sha256'][name],name
        dst=EXPORT/name;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(data);exported[name]=sha(data)
    shutil.copy2(baseline,EXPORT/'baseline-gate1')
    (EXPORT/'include/cycle6_profile.hpp').write_text(HEADER)
    for file in ['src/collision.cpp','src/manifold.cpp','src/plane.cpp','src/world.cpp','apps/gate1_bench.cpp']:
        p=EXPORT/file;s='#include "cycle6_profile.hpp"\n'+p.read_text()
        if file=='src/collision.cpp':
            s=add_function_scope(s,'SdfQuery CollisionShape::evaluateField(', 'c6prof::Scope profile_field(c6prof::Field);')
            s=add_function_scope(s,'SdfQuery CollisionShape::projectInside(', 'c6prof::Scope profile_project(c6prof::Project);')
            s=add_function_scope(s,'SdfQuery CollisionShape::traceFirstExit(', 'c6prof::Scope profile_trace(c6prof::Trace);')
            s=add_function_scope(s,'ContactManifold collide(', 'c6prof::Timed profile_pair(2,c6prof::Pair);')
            s=replace(s,'        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {','        { c6prof::Timed profile_surface(3,c6prof::Surface);\n        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {')
            s=replace(s,'        // Local projected descent over an exposed rectangle also searches its','        }\n        // Local projected descent over an exposed rectangle also searches its')
            s=replace(s,'        for(const SurfacePatch& patch:source.shape->surfacePatches()) {','        { c6prof::Timed profile_patch(4,c6prof::Patch);\n        for(const SurfacePatch& patch:source.shape->surfacePatches()) {')
            s=replace(s,'    };\n    directional(a,b,false);','        }\n    };\n    directional(a,b,false);')
        elif file=='src/manifold.cpp':
            s=add_function_scope(s,'ContactManifold reduceContacts(', 'c6prof::Timed profile_reduce(5,c6prof::Reduce);')
        elif file=='src/plane.cpp':
            s=add_function_scope(s,'std::optional<ContactManifold> tryCollideAnalyticTop(', 'c6prof::Timed profile_finite_plane(9,c6prof::Plane);')
            s=add_function_scope(s,'ContactManifold collideInfinitePlane(', 'c6prof::Timed profile_infinite_plane(6,c6prof::Plane);')
        elif file=='src/world.cpp':
            s=add_function_scope(s,'StepMetrics World::step()', 'c6prof::Timed profile_world(0,c6prof::World);')
            s=replace(s,'        const auto narrow_start=Clock::now();','        const auto narrow_start=Clock::now();\n        c6prof::Timed profile_narrow(1,c6prof::Narrow);')
            s=replace(s,'            try {\n                if(a.kind==BodyKind::InfinitePlane','            try {\n                c6prof::Timed profile_dispatch(7,c6prof::Pair);\n                if(a.kind==BodyKind::InfinitePlane')
            s=replace(s,'        for(const auto& entry:staged) {','        { c6prof::Timed profile_hydrate(8,0);\n        for(const auto& entry:staged) {')
            s=replace(s,'        // The public manifold remains deepest-first for its geometry contract.','        }\n        // The public manifold remains deepest-first for its geometry contract.')
        else:
            s=replace(s,'        for(int step=0;step<opt.frames;++step) {','        c6prof::start();\n        for(int step=0;step<opt.frames;++step) {')
            s=replace(s,'        csv.close();','        c6prof::stop(opt.output+"-profile.json");\n        csv.close();')
        p.write_text(s)
    instrumented={str(p.relative_to(EXPORT)):sha(p.read_bytes()) for p in EXPORT.rglob('*') if p.is_file() and p.suffix in ('.cpp','.hpp')}
    flags=['-O3','-DNDEBUG','-std=c++20','-Wall','-Wextra','-Wpedantic','-ffp-contract=off','-Iinclude','-Itests']
    compile_commands=[]
    with Path(str(PREFIX)+'-build.log').open('w') as log:
        for name in ['brickmap','collision','manifold','plane','world']:
            cmd=['g++',*flags,'-c',f'src/{name}.cpp','-o',f'{name}.o'];compile_commands.append(cmd)
            subprocess.run(cmd,cwd=EXPORT,stdout=log,stderr=subprocess.STDOUT,check=True)
        cmd=['g++',*flags,'apps/gate1_bench.cpp',*[f'{x}.o' for x in ['brickmap','collision','manifold','plane','world']],'-o','profile-gate1'];compile_commands.append(cmd)
        subprocess.run(cmd,cwd=EXPORT,stdout=log,stderr=subprocess.STDOUT,check=True)
    manifest={'engine':ENGINE,'source_export_sha256':exported,'instrumented_source_sha256':instrumented,'compile_commands':compile_commands,'runs':{}}
    for kind,binary in [('baseline',EXPORT/'baseline-gate1'),('instrumented',EXPORT/'profile-gate1')]:
        prefix=Path(str(PREFIX)+'-'+kind)
        cmd=[str(binary),'--output',str(prefix),'--count','216','--frames','360','--seed','1448040521','--fixture','infinite-plane-v2']
        print(f'START {kind}',flush=True);started=time.monotonic()
        with Path(str(prefix)+'.log').open('w') as log:
            process=subprocess.Popen(cmd,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
            for line in process.stdout:log.write(line);log.flush();print(line,end='',flush=True)
            code=process.wait()
        manifest['runs'][kind]={'command':cmd,'binary_sha256':sha(binary.read_bytes()),'exit_code':code,'wall_s':time.monotonic()-started}
        assert code==1,(kind,code)
    base=list(csv.DictReader((ROOT/'reports/cycle5-attempt3-gate1.csv').open()))
    timing={'physics_ms','broadphase_ms','narrowphase_ms','solver_ms','oracle_ms'}
    for kind in ['baseline','instrumented']:
        rows=list(csv.DictReader(Path(str(PREFIX)+'-'+kind+'.csv').open()))
        assert len(rows)==len(base)==360
        differences=[(i+1,k,a[k],b[k]) for i,(a,b) in enumerate(zip(base,rows)) for k in a if k not in timing and a[k]!=b[k]]
        manifest['runs'][kind]['hashes_equal_to_official']=sum(a['state_hash']==b['state_hash'] for a,b in zip(base,rows))
        manifest['runs'][kind]['all_non_timing_csv_fields_equal']=not differences
        manifest['runs'][kind]['non_timing_differences']=differences[:20]
        result=json.loads(Path(str(PREFIX)+'-'+kind+'.json').read_text())
        manifest['runs'][kind]['replay_compared_ticks']=result['replay_compared_ticks']
        manifest['runs'][kind]['replay_bit_identical']=result['replay_bit_identical']
        assert not differences,(kind,differences[:3])
        assert result['replay_compared_ticks']==360 and result['replay_bit_identical']
    after={p:sha((ROOT/p).read_bytes()) for p in before}
    manifest['production_unchanged']=after==before;assert manifest['production_unchanged']
    manifest['output_sha256']={str(p.relative_to(ROOT)):sha(p.read_bytes()) for p in ROOT.glob('reports/cycle6-profile-*') if p.is_file() and not p.name.endswith('manifest.json')}
    Path(str(PREFIX)+'-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('CERTIFIED 360/360 official hashes, all non-timing CSV fields, reset/replay, unchanged production',flush=True)
if __name__=='__main__':main()
