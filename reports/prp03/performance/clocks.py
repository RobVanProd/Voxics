#!/usr/bin/env python3
"""PRP-03 Performance clock archive. No resampling or outlier removal."""
import argparse
import csv
import hashlib
import io
import json
from math import ceil
from pathlib import Path
from statistics import median
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / 'reports/gate1-columns'))
from fixed_runs import Case, execute, git, sha, manifest_check
from fixed_bursts import backlog, SLICE
from live_gate import require

R9 = ROOT / 'reports/prp02/r9-primary.csv'
HIST = ROOT / 'reports/prp02/r9-matrix.json'
BINARY = ROOT / 'build/fixed-work/gate1_bench'
STAGES = ('step_return_ms', 'physics_ms', 'broadphase_ms', 'narrowphase_ms', 'solver_ms')
CLOCKS = (*STAGES, 'oracle_ms', 'narrowphase_pair_elapsed_ms')
SPEC = ('platform', 'cpu_affinity', 'reported_logical_cpus', 'execution_policy',
        'build_flags', 'build_flags_scope', 'binary_sha256', 'object_sha256',
        'source_sha256', 'observer_sha256')
CHECK = ('pass', 'fault', 'complete', 'timing_pass', 'penetration_pass', 'architecture_pass',
         'sleeping_pass', 'position_correction_caps_pass', 'all_state_finite',
         'floor_tunneling_detected', 'completed_ticks', 'initial_state_hash', 'reset_exact',
         'reset_ms', 'replay_bit_identical', 'replay_compared_ticks', 'first_replay_mismatch_tick',
         'first_all_sleep_tick', 'sleeping_at_300', 'sleep_persisted', 'final_sleeping',
         'max_floor_penetration_m', 'max_independent_voxel_overlap_m',
         'max_independent_voxel_overlap_tick', 'max_independent_voxel_overlap_body_a',
         'max_independent_voxel_overlap_body_b', 'peak_engine_memory_bytes')
WINDOWS = {'tick34': slice(33, 34), 'crowded': slice(35, 65), 'full': slice(None)}


def sha_bytes(b):
    return hashlib.sha256(b).hexdigest()


def encode(rows, fields):
    s = io.StringIO()
    w = csv.DictWriter(s, fieldnames=fields, extrasaction='ignore', lineterminator='\n')
    w.writeheader()
    w.writerows(rows)
    return s.getvalue().encode('ascii')


def read(p):
    return list(csv.DictReader(io.StringIO(p.read_text())))


def load(p):
    return json.loads(p.read_bytes())


def stats(values):
    x = sorted(values)
    def pct(n):
        return x[ceil(n*len(x)/100)-1]
    return {k: round(v/1e6, 7) for k, v in dict(mean=sum(x)/len(x), median=median(x),
                                               p95=pct(95), p99=pct(99), maximum=x[-1]).items()}


def ns(row, field):
    v = float(row[field]) * 1e6
    require(v >= 0 and abs(v-round(v)) < 1e-5, 'not an integer nanosecond clock')
    return round(v)


def describe(rows):
    out = {}
    for region, window in WINDOWS.items():
        clocks = {k: [ns(r,k) for r in rows[window]] for k in STAGES}
        out[region] = {k: stats(xs) for k,xs in clocks.items()}
        for k in ('step_return_ms','physics_ms'):
            values = clocks[k]
            q = out[region][k]
            q['at_or_above'] = sum(x >= 4500000 for x in values)
            q['excess_ms'] = round(sum(max(0,x-4500000) for x in values) / 1e6, 6)
            longest = count = 0
            for x in values:
                count = count+1 if x >= 4500000 else 0
                longest = max(longest,count)
            q['longest_miss_streak'] = longest
    out['caller_debt'] = backlog([ns(r,'step_return_ms') for r in rows], SLICE)
    return out


def receipt(folder, job, validator=manifest_check):
    def path(ext):
        return folder / (job.name + ext)
    m, a, cost = (load(path(e)) for e in ('.manifest.json','.json','.cost.json'))
    validator(job,m,a)
    require(all(sha(path(e)) == digest for e,digest in cost['files'].items()), 'raw SHA')
    require(cost['git']==m['source_commit'] and cost['binary']==m['binary_sha256'] and
            cost['status']==m['exit_code'], 'cost/provenance mismatch')
    identity = {k:m[k] for k in SPEC}
    identity.update(cpu=a['cpu'], compiler=a['compiler'])
    run = {k:m[k] for k in ('label','branch','source_commit','start_utc','end_utc','wall_s',
                            'exit_code','worktree_status','engine_source_unchanged_during_run',
                            'objects_unchanged_during_run','binary_unchanged_during_run',
                            'reported_policy_matches')}
    run.update(files=cost['files'],user_s=cost['user_s'],sys_s=cost['sys_s'],
               engine={k:a[k] for k in CHECK})
    if job.name.startswith('prp03-a2-'):
        run['engine']['setup_ms']=a['setup_ms']
        run['source_tree']=cost['tree']
    if 'peak_process_rss_bytes' in a:
        run['peak_process_rss_bytes']=a['peak_process_rss_bytes']
    # Preserve the invocation without machine-specific absolute paths.
    exe,flag,target,*args = m['command']
    run['command'] = [str(Path(exe).relative_to(Path(target).parents[1])),flag,'reports/'+job.name,*args]
    return identity, run, read(path('.csv'))


def pack(folder, destination, prefix, jobs, validator=manifest_check):
    """Factor repeated data losslessly: clock columns per run, exact logical row per identical cohort."""
    identities, all_runs, clocks, layouts = {}, [], [], {}
    for tag, job in jobs:
        identity, run, rows = receipt(folder,job,validator)
        require([int(r['tick']) for r in rows] == list(range(1,361)), 'tick sequence')
        require([r['state_hash'] for r in rows] == [r['state_hash'] for r in read(R9)], 'R9 mismatch')
        require(identities.setdefault(tag,identity)==identity, 'input drift '+tag)
        data = encode(rows, [k for k in rows[0] if k not in CLOCKS])
        layout = layouts.setdefault(sha_bytes(data),tag)
        p = destination / (prefix+'-'+layout+'-work.csv')
        if p.exists():
            require(p.read_bytes()==data, 'counter drift '+tag)
        else:
            p.write_bytes(data)
        run.update(tag=tag,work=p.name,work_sha256=sha_bytes(data),fields=list(rows[0]))
        clocks.extend({'sample':len(all_runs),'tick':r['tick'],**{k:r[k] for k in CLOCKS}} for r in rows)
        all_runs.append(run)
    filename = prefix+'-time.csv'
    p = destination / filename
    p.write_bytes(encode(clocks, ['sample','tick',*CLOCKS]))
    fields = all_runs[0]['fields']
    for r in all_runs:
        require(fields==r.pop('fields'), 'schema changed')
    obj = dict(inputs=identities, runs=all_runs, fields=fields, clocks=filename,
               clocks_sha256=sha(p), reference=sha(R9))
    (destination/(prefix+'-receipt.json')).write_text(json.dumps(obj,indent=2,sort_keys=True)+'\n')


def verify(folder,prefix):
    meta = load(folder/(prefix+'-receipt.json'))
    times = read(folder/meta['clocks'])
    require(meta['reference']==sha(R9) and sha(folder/meta['clocks'])==meta['clocks_sha256']
            and len(times)==360*len(meta['runs']), 'clock archive mismatch')
    results = []
    for i,run in enumerate(meta['runs']):
        p = folder/run['work']
        require(sha(p)==run['work_sha256'], 'work SHA')
        clocks = times[360*i:360*(i+1)]
        require(all(int(x['sample'])==i and int(x['tick'])==j for j,x in enumerate(clocks,1)), 'order')
        rows = [{**w,**c} for w,c in zip(read(p),clocks,strict=True)]
        require([r['state_hash'] for r in rows]==[r['state_hash'] for r in read(R9)], 'state oracle')
        require(sha_bytes(encode(rows,meta['fields']))==run['files']['.csv'], 'CSV round trip')
        a = run['engine']
        require(a['replay_bit_identical'] and a['reset_exact'] and a['replay_compared_ticks']==360
                and run['exit_code']==int(not a['pass']) and not run['worktree_status'],
                'replay/exit')
        results.append(dict(tag=run['tag'],label=run['label'],**describe(rows)))
    return results


def baseline():
    return [('R9', Case('pre03','F',8,i,True)) for i in range(4)]


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--run',type=Path,help='empty raw folder inside ignored build/; acquire lock externally')
    p.add_argument('--pack',type=Path,help='baseline raw folder to archive')
    p.add_argument('--archive',type=Path,default=HERE)
    p.add_argument('--prefix',default='baseline')
    args = p.parse_args()
    if args.run:
        out = args.run.resolve()
        out.mkdir(parents=True,exist_ok=True)
        require(sha(BINARY)==load(HIST)['definition']['binaries']['F'], 'R9 binary mismatch')
        for _, job in baseline():
            execute(job,out,{'F':ROOT},{'F':git(ROOT,'rev-parse','HEAD')},{'F':sha(BINARY)})
        args.pack = out
    if args.pack:
        args.archive.mkdir(parents=True,exist_ok=True)
        pack(args.pack,args.archive,args.prefix,baseline())
    print(json.dumps(verify(args.archive,args.prefix),indent=2,sort_keys=True))
