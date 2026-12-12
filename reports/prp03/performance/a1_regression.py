#!/usr/bin/env python3
"""A1 / A2 controls in a pristine frozen checkout. No timing inferences."""
import argparse
from collections import Counter
import csv
import fcntl
import json
import os
from pathlib import Path
import subprocess as sp
import sys
from clocks import HERE,ROOT,sha,load,read,git,require
from jobs import FLAGS,utc,once
from qualification import LOCK
from reuse import PINS,digest as streamhash
from horizon_checks import column
from rubble_probe import PROBE

TREE='d38864206e1a728013e72bac5913cc26e2ef4aae'
PRE=load(ROOT/'reports/prp02/r9-prereq.json')
COLS=Path('reports/gate1-columns')
ATLAS=False
TAG='prp03-a1'
MODE='impact-front'
FRONT=Path('build/impact-front')
FLAGS=[*FLAGS,'-DVOXICS_PRP03_IMPACT_FRONT=1']
OBJECTS=[FRONT/(k+'.o') for k in ('brickmap','collision','manifold','plane','world','narrowphase_executor')]


def check_columns(root,d,hist):
    (d/'column').mkdir()
    data={}
    for name in ('block','stock'):
        tag=TAG+'-column-'+name
        cmd=[sys.executable,'scripts/run_cycle5_column.py','--label',tag,'--research-'+MODE]
        if name=='block':cmd+=['--research-load-horizon']
        with (d/(tag+'.out')).open('x') as f:
            sp.run(cmd,cwd=root,stdout=f,stderr=sp.STDOUT,check=True)
        for p in (root/'reports').glob(tag+'*'):
            p.rename(d/'column'/p.name)
        current=column(d,TAG,name)
        prefix=d/'column'/tag
        prior=hist/'r9/column'/('prp02-r9-fixed-column-'+name)
        def clean(k):
            rows=[{a:b for a,b in t.items() if not a.endswith('_ms')} for t in read(Path(str(k)+'-ticks.csv'))]
            if k==prior and ATLAS:
                for r in rows:
                    r['memory_bytes']=str(int(r['memory_bytes'])+6*(32768+24))
            return rows
        m=load(prefix.with_suffix('.manifest.json'))
        require(m['execution_policy']==MODE and m['reported_policy_matches'] and
                m['objects_unchanged_during_run'] and not git(root,'status','--porcelain'),'column policy')
        current['bodies']=sha(Path(str(prefix)+'-bodies.csv'))
        require(current['bodies']==PRE['columns'][name]['fixed']['bodies'] and
                current['state_hashes_sha256']==PRE['columns'][name]['fixed']['state_hashes_sha256']
                and sha(Path(str(prior)+'-ticks.csv'))==PRE['columns'][name]['fixed']['tick_csv_sha256']
                and clean(prefix)==clean(prior),'column changed')
        data[name]=current
    return data


def reduced(root,d,hist):
    exe=d/'observe'
    sp.run(['c++',*FLAGS,COLS/'observe.cpp',*OBJECTS,'-o',exe],cwd=root,check=True)
    result=json.loads(sp.check_output([sys.executable,COLS/'live_reduced.py',d/'reduced',
                                       '--run',exe,'--horizon'],cwd=root))
    require(not result['failed'] and {k:v['physical'] for k,v in result['cases'].items()}==PRE['reduced'],
            'reduced controls')
    with (d/'reduced/full-4.trace').open('xb') as f:
        sp.run([exe,'full','4','--research-load-horizon'],stdout=f,check=True)
    files={p.name:sha(p) for p in (d/'reduced').glob('*.trace')}
    require(len(files)==19 and all(sha(hist/'r9/reduced-fixed'/n)==v for n,v in files.items()),
            'R9 observer changed')
    return dict(traces=files,physical=PRE['reduced'])


def pairs(root,d,hist):
    tape=hist/'r5/export'
    require(all(streamhash(tape/(key+'.bin'))==v for key,v in PINS.items()),'pair tape pins')
    exe=d/'pair-replay'
    sp.run(['c++',*FLAGS,'-DPRP_ALTERNATIVE_WORK',COLS/'pair_replay.cpp',*OBJECTS,'-o',exe],
           cwd=root,check=True)
    reply=sp.check_output([exe,tape,'raw'],cwd=root,text=True)
    (d/'raw.txt').write_text(reply)
    rows=[line.split() for line in reply.splitlines() if line.startswith('F ')]
    ref=read(HERE/'baseline-R9-work.csv')
    if ATLAS:
        from atlas_controls import expect_primary
        ref=expect_primary()
    require(len(rows)==len(ref)==360 and all(r[1]==s['tick'] and r[2]==s['narrowphase_sdf_pair_calls'] and
            r[3]==s['narrowphase_plane_pair_calls'] and
            r[8:11]==[s[t] for t in ('sdf_queries','scalar_field_probes','full_field_probes')] for r,s in zip(rows,ref)),
            'pair coverage or work')
    return dict(tapes=PINS,executable=sha(exe),ticks=360,
                **{k:sum(int(r[i]) for r in rows) for i,k in enumerate(
                    ('sdf','plane','sdf_raw','plane_raw','all_reduced'),2)})


def repeated(root,d,hist):
    # The R9 test instrumentation only selects flags, logs and asserts the loaded policy.
    test=root/'tests/test_rubble_repeat.cpp'
    require(sha(test)=='d9106281d5e684f100266e3e8860002635ceae083ef6e5092e84b34c6c2e639e',
            'changed repeat control')
    src=once(test.read_text(),'    World w(cfg);','''    cfg.research_contact_blocks=PRP_BLOCKS;
    cfg.research_load_horizon=PRP_BLOCKS;
    check(World::fixedWorkEnabled() && World::impactFrontEnabled(),"wrong build");
    World w(cfg);''')
    if ATLAS:
        src=once(src,'World::impactFrontEnabled()', 'World::impactFrontEnabled() && CollisionShape::stencilAtlasAvailable()')
    marker='            result.old_poses.push_back(oldPoses());'
    (d/'case.cpp').write_text(once(src,marker,marker+PROBE))
    libs=[d/'regular'/('libvoxics'+k+'.a') for k in
          ('_lab_support_graph','_lab_live_split','_lab_fragments','_lab_connectivity','')]
    traces={}
    for mode in ('stock','block'):
        sp.run(['c++',*FLAGS,f"-DPRP_BLOCKS={int(mode=='block')}",d/'case.cpp',*libs,'-o',d/mode],
               cwd=root,check=True)
        out,trace=(d/(mode+k) for k in ('.out','.trace'))
        with out.open('x') as f,trace.open('x') as g:
            sp.run([d/mode],cwd=d,stdout=f,stderr=g,check=True)
        seen=Counter()
        for line in trace.read_text().splitlines():
            if line.startswith('H '):
                _,n,layout,rep,tick,state,impact,load_trials=line.split()
                seen[n,layout,rep]+=1
                require(seen[n,layout,rep]==int(tick) and int(impact)==int(load_trials)==0,
                        'changed repeat event')
        expect=Counter({(n,a,r):1000 for n in ('1','4') for a in ('00','10','11') for r in ('0','1')})
        require(seen==expect and sha(trace)==PRE['rubble']['hashes'][mode] and
                list(csv.DictReader(out.read_text().splitlines()[:7]))==PRE['rubble']['layouts']
                and 'PASS:' in out.read_text(),'repeat/miss changed')
        traces[mode]=sha(trace)
    return dict(ticks=1000,per_mode=12,hashes=traces,outputs=PRE['rubble']['layouts'])


def suites(root,d,hist):
    from control_corpus import ctest_pass
    env=dict(os.environ,VOXICS_PRP02_FIXED_WORK='ON',VOXICS_PRP03_IMPACT_FRONT='ON',
             VOXICS_PRP03_STENCIL_ATLAS='ON' if ATLAS else 'OFF',PYTHONPATH=str(root/COLS))
    with (d/'regular.log').open('x') as f:
        sp.run(['bash','scripts/run_research_correctness.sh',d/'regular'],cwd=root,env=env,
               stdout=f,stderr=sp.STDOUT,check=True)
    txt=(d/'regular.log').read_text()
    require(ctest_pass(txt,55) and 'Ran 10 tests' in txt and txt.rstrip().endswith('OK'),'normal suite')
    # Old opt-in adapter expects a particular source file and fixed-work policy.
    # Freeze the new tree instead, then assert both policies rather than only fixed.
    copy=root/('build/prp03-round-check/control_corpus.py' if ATLAS else 'build/prp03-check/control_corpus.py')
    copy.parent.mkdir()
    src=(root/COLS/'control_corpus.py').read_text()
    require(src.count('from preflight_native import WORLD')==2,'wrong adapter')
    src=src.replace('from preflight_native import WORLD',"WORLD='"+sha(root/'src/world.cpp')+"'")
    marker='!voxics::World::fixedWorkEnabled()) std::abort();'
    require(src.count(marker)==2,'wrong fixed policy checks')
    more=''
    if ATLAS:
        # gate2_support_cascade deliberately checks invalidation under FE_DOWNWARD.
        # A2 must be enabled in the default environment and declined in that step.
        from atlas_rounding import NEW
        src=once(src,'#include <mutex>','#include <mutex>\n#include <cfenv>')
        more=NEW+' || '
    copy.write_text(src.replace(marker,more+'!voxics::World::impactFrontEnabled() || '+marker))
    raw=sp.check_output([sys.executable,copy,d/'forced','--fixed','--horizon','--run'],cwd=root,env=env)
    obj=json.loads(raw)
    old=load(hist/'r9/control.json')
    require(obj['complete'] and obj['ctest55'] and obj['python10'] and not obj['failures'] and
            obj['completed_steps']==old['completed_steps'],'forced corpus changed')
    options=['PRP02_FIXED_WORK','PRP03_IMPACT_FRONT']
    if ATLAS:options.append('PRP03_STENCIL_ATLAS')
    for build in (d/'regular',d/'forced/test'):
        cache=(build/'CMakeCache.txt').read_text()
        require(all('VOXICS_'+k+':BOOL=ON' in cache for k in options),
                'wrong test policy')
    return dict(ordinary=sha(d/'regular.log'),forced=sha(d/'forced/correctness.log'),
                forced_adapter=sha(copy),forced_ticks=obj['completed_steps'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('history',type=Path)
    todo={'columns':check_columns,'reduced':reduced,'pairs':pairs,'suites':suites,'repeated':repeated}
    p.add_argument('--run',choices=todo,nargs='+')
    p.add_argument('--publish',type=Path)
    global ATLAS,TAG,MODE,FLAGS,TREE,OBJECTS
    p.add_argument('--atlas',action='store_true')
    a=p.parse_args()
    if a.atlas:
        from atlas_controls import TREE as NEW_TREE
        ATLAS=True
        TREE=NEW_TREE
        TAG='prp03-a2'
        MODE='stencil-atlas'
        FLAGS=[*FLAGS,'-DVOXICS_PRP03_STENCIL_ATLAS=1']
        OBJECTS=[Path('build')/MODE/o.name for o in OBJECTS]
    root,d,hist=[x.resolve() for x in (a.root,a.out,a.history)]
    require(git(root,'rev-parse','HEAD^{tree}')==TREE and not git(root,'status','--porcelain'),
            'wrong '+TAG+' tree')
    d.mkdir(exist_ok=True,parents=True)
    with LOCK.open('a') as lock:
        for k in a.run or []:
            fcntl.flock(lock,fcntl.LOCK_SH)
            record=dict(start=utc(),tree=TREE)
            print(k,record['start'],flush=True)
            record['result']=todo[k](root,d,hist)
            record['end']=utc()
            with (d/(k+'.json')).open('x') as f:
                f.write(json.dumps(record,indent=2,sort_keys=True)+'\n')
            fcntl.flock(lock,fcntl.LOCK_UN)
        if a.publish:
            terms={k:load(d/(k+'.json')) for k in todo}
            require(all(v['tree']==TREE for v in terms.values()),'mixed builds')
            a.publish.write_text(json.dumps(terms,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
