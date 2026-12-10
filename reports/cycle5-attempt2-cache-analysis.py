#!/usr/bin/env python3
"""Summarize certified, read-only Attempt 2 correspondence/velocity traces."""
import collections
import csv
import gzip
import hashlib
import json
import math
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
REPORT=ROOT/'reports/cycle5-attempt2-cache-analysis.json'

def norm(v):return math.sqrt(sum(x*x for x in v))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def distance(a,b):return norm([x-y for x,y in zip(a,b)])
def records(path):
    with gzip.open(path,'rt') as stream:lines=stream.read().splitlines()
    assert len(lines)%2==0 and lines[:len(lines)//2]==lines[len(lines)//2:]
    return [json.loads(line) for line in lines[:len(lines)//2]]
def residuals(snapshot,pair=None):
    rows=[row for row in snapshot['rows'] if pair is None or row['pair']==pair]
    normal=[];sticking=[];sliding=0
    for row in rows:
        error=row['vn']-row['target']
        normal.append(abs(error) if row['J']>1e-9 else max(0,-error))
        tangent_speed=norm([v-n*row['vn'] for v,n in zip(row['relative'],row['normal'])])
        if row['J']>1e-9:
            if norm(row['tangent'])<.6*row['J']-1e-8:sticking.append(tangent_speed)
            else:sliding+=1
    return {'normal_max_m_s':max(normal,default=0),
        'normal_rms_m_s':math.sqrt(sum(x*x for x in normal)/len(normal)) if normal else 0,
        'unsaturated_friction_slip_max_m_s':max(sticking,default=0),
        'unsaturated_friction_slip_rms_m_s':math.sqrt(sum(x*x for x in sticking)/len(sticking)) if sticking else 0,
        'unsaturated_rows':len(sticking),'saturated_rows':sliding}
def energy(body):
    # This fixture has 300 kg, .5 m cubes: all principal moments are 12.5 kg m^2.
    return 150*norm(body['v'])**2+6.25*norm(body['w'])**2

def main():
    trace=ROOT/'reports/cycle5-attempt2-cache-trace.jsonl.gz'
    pair_trace=ROOT/'reports/cycle5-attempt2-cache-pair-trace.jsonl.gz'
    data=records(trace);pair_data=records(pair_trace)
    correspondences=[r for r in data if r['type']=='correspondence']
    velocity={(r['tick'],r['substep'],r['phase'],r['iteration']):r for r in data if r['type']=='velocity'}
    ticks={int(r['tick']):r for r in csv.DictReader((ROOT/'reports/cycle5-attempt2-column-ticks.csv').open())}
    misses=[]
    for r in correspondences:
        for i,c in enumerate(r['current']):
            if c['match']>=0:continue
            closest=min(max(distance(c['a'],old['a']),distance(c['b'],old['b']))
                for old in r['previous'] if dot(c['normal'],old['normal'])>.98)
            misses.append({'tick':r['tick'],'substep':r['substep'],'pair':r['pair'],'row':i,
                'reason':c['miss'],'closest_guarded_anchor_m':closest,
                'same_feature_exists':any(c['feature']==old['feature'] for old in r['previous'])})
    distances=sorted(m['closest_guarded_anchor_m'] for m in misses)
    phases=[]
    for t in [76,95,112,120,137,141,158,169]:
        for s in [0,3]:
            for phase,it in [('pre_gravity',0),('pre_warm',0),('post_warm',0),
                             ('post_iteration',0),('post_iteration',1),('post_iteration',2),('post_iteration',3)]:
                r=velocity[t,s,phase,it];top=r['bodies'][-1]
                phases.append({'tick':t,'substep':s,'phase':phase,'iteration':it,
                    'body6_linear_velocity':top['v'],'body6_angular_velocity':top['w'],
                    'body6_speed_m_s':norm(top['v']),
                    'body6_horizontal_speed_m_s':math.hypot(top['v'][0],top['v'][2]),
                    'upper_3_kinetic_energy_j':sum(energy(b) for b in r['bodies'] if b['id']>=4),
                    'all_kinetic_energy_j':sum(energy(b) for b in r['bodies']),
                    'all_pair_residual':residuals(r),'pair5_6_residual':residuals(r,[5,6])})
    onset=[]
    for t in [76,95,101,112,120,137,158]:
        r=velocity[t,3,'post_iteration',3];top=r['bodies'][-1]
        onset.append({'tick':t,'cold_rows_this_tick':int(ticks[t]['cache_misses']),
            'last_tick_with_cold_row':max(i for i in range(1,t+1) if int(ticks[i]['cache_misses'])),
            'cold_rows_preceding_5_ticks':sum(int(ticks[i]['cache_misses']) for i in range(t-5,t)),
            'body6_speed_m_s':norm(top['v']),'body6_angular_speed_rad_s':norm(top['w'])})
    boundary=[]
    for t in [112,141]:
        for s in [0,3]:
            samples=[r for r in pair_data if r['type']=='velocity' and r['tick']==t and r['substep']==s]
            end=next(r for r in samples if r['phase']=='post_iteration' and r['iteration']==3)
            for pair in [[0,1],[1,2],[2,3],[3,4],[4,5],[5,6]]:
                own=next(r for r in samples if r['phase']=='post_pair' and r['iteration']//24==3
                    and r['rows'][r['iteration']%24]['pair']==pair)
                boundary.append({'tick':t,'substep':s,'iteration':3,'pair':pair,
                    'immediately_after_own_pair':residuals(own,pair),
                    'after_remaining_pairs':residuals(end,pair)})
    result={'engine':'7726c0f39c82afab04daab132de6cce87c437824',
        'scope':'read-only frozen-run diagnosis; no candidate variant or performance measurement',
        'trace_window_inclusive':[59,194],
        'certification_manifests':['reports/cycle5-attempt2-cache-trace.manifest.json',
            'reports/cycle5-attempt2-cache-pair-trace.manifest.json'],
        'trace_sha256':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [trace,pair_trace]},
        'residual_contract':{
            'normal':'abs(vn-target) when J>1e-9 kg m/s, otherwise max(0,target-vn)',
            'unsaturated_friction':'tangential speed only where J>1e-9 and |Jt| < 0.6 J - 1e-8 kg m/s; saturated sliding is not counted as a sticking error',
            'energy':'sum .5*m*|v|^2 + .5*I*|w|^2; frozen fixture has m=300 kg and isotropic I=12.5 kg m^2',
            'caveat':'diagnostic residuals are not changed acceptance thresholds, and correlation does not isolate causal variants'},
        'cold_summary':{'rows':len(misses),'reason_counts':dict(collections.Counter(m['reason'] for m in misses)),
            'same_feature_exists':sum(m['same_feature_exists'] for m in misses),
            'closest_prior_distance_quantiles_m':{str(q):distances[int((len(distances)-1)*q)] for q in [0,.25,.5,.75,.9,1]},
            'pair_counts':{str(k):v for k,v in collections.Counter(tuple(m['pair']) for m in misses).items()},
            'manifold_row_counts':dict(collections.Counter(m['row'] for m in misses))},
        'fully_warm_physical_failure_ticks':[t for t in range(60,195) if int(ticks[t]['cache_misses'])==0 and int(ticks[t]['physical_quiet_bodies'])<6],
        'fully_warm_run_before_tick112':{'start':102,'end':112,'ticks':11,'solver_rows':1056,'warm_hits':1056},
        'physical_failure_onsets':onset,'selected_velocity_phases':phases,'last_sweep_pair_boundaries':boundary,
        'all_missed_rows':misses}
    REPORT.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({'cold_summary':result['cold_summary'],'failure_onsets':onset,
        'fully_warm_physical_failure_ticks':result['fully_warm_physical_failure_ticks'],
        'output':str(REPORT)},indent=2))

if __name__=='__main__':main()
