#!/usr/bin/env python3
"""Fresh R9/A1 clocks and separate untimed physical controls. No engine changes."""
import argparse
from dataclasses import dataclass
import fcntl
import json
from pathlib import Path
import resource
from statistics import median
import subprocess as sp
import sys
from clocks import HERE,ROOT,STAGES,WINDOWS,CLOCKS,sha,read,load,git,require,pack,verify,receipt
from fixed_runs import Case, EXT, DEFAULT, runs
from fixed_checks import canonical,digest
from live_gate import guard, CONTROL

ORDER=('RF','FR','FR','RF','FR','RF','RF','FR')
POLICIES={'R':('fixed-work','fixed','--research-fixed-work'),
          'F':('impact-front','impact-front','--research-impact-front'),
          'G':('stencil-atlas','stencil-atlas','--research-stencil-atlas')}
LOCK=Path('/tmp/voxics-prp03-cpu.lock')
P0=load(HERE/'baseline-receipt.json')['inputs']['R9']
MATRIX=load(ROOT/'reports/prp02/r9-matrix.json')
CONTROLS=load(ROOT/'reports/prp02/r9-controls.json')


@dataclass(frozen=True)
class Job:
    arm:str
    case:Case

    @property
    def name(self):
        c=self.case
        return f'prp03-a1-{c.series}-{"h" if c.horizon else "s"}-{c.n}-{c.index}-{self.arm.lower()}'


def primary(i):
    return [Job(a,Case('pair','F',8,i,True)) for a in ORDER[i]]


def controls():
    for section in ('matrix','awake','transfer'):
        for c in runs(section):
            if c.build=='F' and not (c.series=='pair' and c.n==8):
                yield section,Job('F',c)


def validate(job,m,a):
    directory,policy,_=POLICIES[job.arm]
    c=job.case
    cmd=m['command']
    require(m['label']==job.name and not m['worktree_status'] and
            m['execution_policy']==policy and Path(cmd[0]).parent.name==directory and
            cmd[1]=='--output' and Path(cmd[2]).name==job.name and
            cmd[3:]==['--count','216','--frames','360','--seed',str(c.seed),'--fixture',
                      'infinite-plane-v2','--substeps','4','--threads',str(c.n),*c.flags] and
            all(m[k] for k in ('engine_source_unchanged_during_run','objects_unchanged_during_run',
                               'binary_unchanged_during_run','reported_policy_matches')), 'input '+job.name)
    require(m['fixture']==a['fixture']=='infinite-plane-v2' and c.n==a['threads']==m['threads_including_caller']
            and c.seed==a['seed'] and a['sleep_enabled']==(c.series!='awake') and
            a.get('research_load_horizon',False)==c.horizon and
            ('research_contact_blocks' in a)==c.horizon and a['research_fixed_work']['enabled']
            and ('research_impact_front' in a)==(job.arm in ('F','G'))
            and ('research_stencil_atlas' in a)==(job.arm=='G') and
            all(a[k]==v for k,v in CONTROL.items() if k not in ('seed','dynamic_voxels','sleep_enabled')) and
            abs(a['fixed_dt_s']-1/60)<1e-12, 'wrong physics, observer or policy')
    require(a['complete'] and not a['fault'] and a['completed_ticks']==360 and
            all(a[k] for k in ('all_state_finite','reset_exact','replay_bit_identical','architecture_pass',
                               'position_correction_caps_pass','containment_pass')) and
            not a['floor_tunneling_detected'] and a['replay_compared_ticks']==360 and
            m['exit_code']==int(not a['pass']), 'completion/replay '+job.name)
    if job.arm=='R':
        require(m['binary_sha256']==P0['binary_sha256'] and m['object_sha256']==P0['object_sha256'],
                'not the original R9 build')
    if job.arm in ('F','G'):
        proof=(load(HERE/'a1-receipt.json')['inputs']['F'] if job.arm=='F' else
               load(HERE/'atlas-ready.json')['build'])
        require(all(m[k]==proof[k] for k in ('binary_sha256','object_sha256','build_flags')),
                'not the frozen candidate '+job.name)
    require((m['cpu_affinity'],m['platform'],a['compiler'],a['cpu'])==
            (P0['cpu_affinity'],P0['platform'],P0['compiler'],P0['cpu']), 'host differs from P0')


def check_rows(job,rows):
    c=job.case
    identity=digest(canonical(rows))
    if c.series=='transfer':
        expected=CONTROLS['transfer']['cases'][f"{c.index}-{'horizon' if c.horizon else 'stock'}"]['canonical']
    elif c.series=='awake':
        expected=CONTROLS['awake']['physical']
    else:
        expected=MATRIX['trajectory']['block' if c.horizon else 'stock']['canonical_sha256']
    require(guard(rows) and len(rows)==360 and identity==expected,'physical mismatch '+job.name)
    if c.series=='pair' and c.n==8:
        expected_rows=read(HERE/'baseline-R9-work.csv')
        if job.arm=='G':
            probes=[x for x in read(HERE/'atlas-work.csv') if x['arm']=='S']
            for r,v in zip(expected_rows,probes,strict=True):
                require(r['tick']==v['tick'], 'atlas clock order')
                r.update(memory_bytes=str(int(r['memory_bytes'])+216*(32768+24)),sdf_queries=v['probes'],
                         scalar_field_probes=v['scalar'],full_field_probes=v['full'])
        require([{k:v for k,v in r.items() if k not in CLOCKS} for r in rows]==expected_rows,
                'changed counts or memory')
    return identity


def observe(job,root,out):
    c=job.case
    folder,_,flag=POLICIES[job.arm]
    exe=root/'build'/folder/'gate1_bench'
    command=[sys.executable,'scripts/run_gate.py','--label',job.name,'--threads',str(c.n),
             '--seed',str(c.seed),*c.flags,flag]
    base=out/job.name
    require(not git(root,'status','--porcelain'),'dirty source tree')
    local=git(root,'rev-parse','HEAD')
    tree=git(root,'rev-parse','HEAD^{tree}')
    before=sha(exe)
    require(not list(out.glob(job.name+'.*')) and not list((root/'reports').glob(job.name+'.*')),
            'label already used')
    print('start',job.name,flush=True)
    t0=resource.getrusage(resource.RUSAGE_CHILDREN)
    with base.with_suffix('.stdout').open('x') as f:
        code=sp.run(command,cwd=root,stdout=f,stderr=sp.STDOUT).returncode
    t1=resource.getrusage(resource.RUSAGE_CHILDREN)
    for suffix in EXT:
        path=root/'reports'/(job.name+suffix)
        if path.exists():
            path.rename(out/path.name)
    require(code in (0,1),'benchmark invocation failed: '+job.name)
    m=load(base.with_suffix('.manifest.json'))
    files={ext:sha(out/(job.name+ext)) for ext in EXT}
    cost=dict(git=local,tree=tree,binary=before,status=code,files=files,
              user_s=t1.ru_utime-t0.ru_utime,sys_s=t1.ru_stime-t0.ru_stime)
    base.with_suffix('.cost.json').write_text(json.dumps(cost,sort_keys=True)+'\n')
    require(m['exit_code']==code and m['source_commit']==git(root,'rev-parse','HEAD')==local
            and m['binary_sha256']==before==sha(exe) and not git(root,'status','--porcelain')
            and m['output_sha256']=={'reports/'+job.name+e:files[e] for e in EXT[:-1]},
            'postcheck '+job.name)
    _,r,rows=receipt(out,job,validate)
    check_rows(job,rows)
    print(job.name,m['end_utc'],'exit',code,'sleep',r['engine']['sleeping_at_300'],
          'SAT',r['engine']['max_independent_voxel_overlap_m'],'34 solver/caller',
          rows[33]['solver_ms'],rows[33].get('step_return_ms'),flush=True)


def compare(parsed):
    by_arm={a:[r for r in parsed if r['tag']==a] for a in 'RF'}
    require([r['label'] for r in parsed]==[job.name for i in range(8) for job in primary(i)],'pair order')
    def merged(scope,k,metric):
        vals={a:[r[scope][k][metric] for r in v] for a,v in by_arm.items()}
        ratios=[f/r for f,r in zip(vals['F'],vals['R'])]
        return dict(R=median(vals['R']),F=median(vals['F']),wins=sum(x<1 for x in ratios),
                    ratio=median(ratios),pairs=ratios)
    table={}
    for region in WINDOWS:
        for k in STAGES:
            table[region+'_'+k]=merged(region,k,'mean')
    table['crowded_excess']=merged('crowded','step_return_ms','excess_ms')
    def accept(key,limit):
        x=table[key]
        return x['wins']>=6 and x['ratio']<=limit
    return dict(table=table,solver=accept('tick34_solver_ms',.8),
                caller=accept('tick34_step_return_ms',1) and table['tick34_step_return_ms']['ratio']<1,
                sustained=accept('crowded_step_return_ms',.95) and accept('crowded_excess',.95),
                strict_clocks=all(not x['full'][k]['at_or_above'] for x in by_arm['F']
                                  for k in ('physics_ms','step_return_ms')))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('raw',type=Path)
    p.add_argument('--reference',type=Path)
    p.add_argument('--candidate',type=Path)
    p.add_argument('--pair',type=int,nargs='+')
    p.add_argument('--control',type=int,nargs='+')
    p.add_argument('--pack',type=Path)
    p.add_argument('--report',type=Path)
    p.add_argument('--list',action='store_true')
    args=p.parse_args()
    out=args.raw.resolve()
    if args.list:
        for i,(section,j) in enumerate(controls()):
            print(i,section,j.name,j.case.seed)
    if args.pair or args.control:
        out.mkdir(parents=True,exist_ok=True)
        with LOCK.open('a') as lock:
            for i in args.pair or []:
                fcntl.flock(lock,fcntl.LOCK_EX)
                for job in primary(i):
                    here=args.reference if job.arm=='R' else args.candidate
                    observe(job,here.resolve(),out)
                fcntl.flock(lock,fcntl.LOCK_UN)
            for i in args.control or []:
                fcntl.flock(lock,fcntl.LOCK_SH)
                observe(list(controls())[i][1],args.candidate.resolve(),out)
                fcntl.flock(lock,fcntl.LOCK_UN)
    if args.pack:
        args.pack.mkdir(parents=True,exist_ok=True)
        pack(out,args.pack,'a1',[(j.arm,j) for i in range(8) for j in primary(i)],validate)
        args.report=args.pack
    if args.report:
        parsed=verify(args.report,'a1')
        print(json.dumps(dict(summary=compare(parsed),runs=parsed),indent=2,sort_keys=True))
if __name__=='__main__':
    main()
