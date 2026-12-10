#!/usr/bin/env python3
"""Analyze certified frozen final-engine traces; never advances a simulation."""
import collections
import csv
import gzip
import hashlib
import json
import math
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
TRACE=ROOT/'reports/cycle5-final-sleep-trace.jsonl.gz'

def blockers(row):
    result=[]
    for key in ['speed','angular','correction_speed','correction_angular']:
        if row[key]>=.05:result.append(key)
    for key in ['final_depth','discovery_depth']:
        if row[key]>.003:result.append(key)
    for key in ['envelope_valid','supported']:
        if not row[key]:result.append(key)
    return result

def spans(ticks):
    result=[]
    for tick in sorted(ticks):
        if result and tick==result[-1][1]+1:result[-1][1]=tick
        else:result.append([tick,tick])
    return result

def main():
    with gzip.open(TRACE,'rt') as stream:lines=stream.read().splitlines()
    assert len(lines)%2==0 and lines[:len(lines)//2]==lines[len(lines)//2:]
    data=[json.loads(line) for line in lines[:len(lines)//2]]
    official={int(row['tick']):row for row in csv.DictReader((ROOT/'reports/cycle5-attempt3-gate1.csv').open())}
    awake={r['tick']:r for r in data if r['type']=='awake'}
    final=awake[360];ids=[b['id'] for b in final['bodies']]
    predicates=[r for r in data if r['type']=='predicate' and r['body'] in ids]
    assert all(bool(r['quiet'])==(not blockers(r)) for r in predicates)
    bodies=[]
    for body in ids:
        rows=[r for r in predicates if r['body']==body]
        failures=[r for r in rows if not r['quiet']]
        final_state=next(b for b in final['bodies'] if b['id']==body)
        bodies.append({'id':body,'observed_predicate_rows':len(rows),'island_ids':sorted({r['island'] for r in rows}),
            'blocker_counts':dict(collections.Counter(k for r in rows for k in blockers(r))),
            'failure_tick_spans':spans(r['tick'] for r in failures),
            'last_failure_in_observed_window':failures[-1] if failures else None,
            'final_predicate':rows[-1],'final_sleep_timer_s':final_state['timer'],
            'max_observed_inputs':{k:max(r[k] for r in rows) for k in
                ['speed','angular','correction_speed','correction_angular','final_depth','discovery_depth']}})
    quiet_ticks=[]
    for tick in range(240,361):
        rows=[r for r in predicates if r['tick']==tick]
        if len(rows)==6 and all(r['quiet'] for r in rows):quiet_ticks.append(tick)
    matches=[r for r in data if r['type']=='matches']
    # Certify the observational row accounting against the unchanged benchmark,
    # including every active island, before selecting the final-six subset.
    accounting=[]
    for tick in range(240,361):
        rows=[c for r in matches if r['tick']==tick for c in r['rows']]
        hits=sum(c['match']>=0 for c in rows)
        assert len(rows)==int(official[tick]['total_contact_rows'])
        assert hits==int(official[tick]['warm_hits'])
        accounting.append({'tick':tick,'rows':len(rows),'hits':hits})
    selected=[r for r in matches if any(body in ids for body in r['pair'])]
    contact_rows=[c for r in selected for c in r['rows']]
    misses=[c for c in contact_rows if c['match']<0]
    anchors=[c for c in misses if c['miss']==6]
    distances=[c['closest_compatible_anchor_m'] for c in anchors]
    assert all(d is not None and d>.005 for d in distances)
    assert all(len({c['match'] for c in r['rows'] if c['match']>=0})
        ==sum(c['match']>=0 for c in r['rows']) for r in selected)
    caches=next(r['rows'] for r in data if r['type']=='cache' and r['tick']==360)
    for c in caches:
        assert c['revisions']==c['current_revisions'] and c['J']>=0 and math.isfinite(c['J'])
        assert abs(sum(x*x for x in c['normal'])-1)<1e-6
        assert math.sqrt(sum(x*x for x in c['tangent']))<=.7*c['J']+1e-10
    per_pair=[]
    for pair in sorted({tuple(r['pair']) for r in selected}):
        rows=[c for r in selected if tuple(r['pair'])==pair for c in r['rows']]
        current=[c for c in caches if tuple(c['pair'])==pair]
        per_pair.append({'pair':pair,'rows_240_to360':len(rows),'hits_240_to360':sum(c['match']>=0 for c in rows),
            'miss_reasons':dict(collections.Counter(c['miss'] for c in rows if c['match']<0)),
            'final_cache_rows':len(current),'final_normal_impulse_sum_kg_m_s':sum(c['J'] for c in current)})
    terminal_id=ids[-1]
    full_warm_terminal_speed_failures=[]
    selected_tick_controls=[]
    for tick in range(240,361):
        row=next(r for r in predicates if r['tick']==tick and r['body']==terminal_id)
        current=[c for r in selected if r['tick']==tick for c in r['rows']]
        terminal=[c for r in selected if r['tick']==tick and terminal_id in r['pair'] for c in r['rows']]
        control={'tick':tick,'body':terminal_id,'speed_m_s':row['speed'],
            'angular_speed_rad_s':row['angular'],'timer_before_s':row['timer_before'],
            'velocity_m_s':row['velocity'],'island_rows':len(current),
            'island_hits':sum(c['match']>=0 for c in current),
            'terminal_pair_rows':len(terminal),'terminal_pair_hits':sum(c['match']>=0 for c in terminal)}
        if row['speed']>=.05 and all(c['match']>=0 for c in current):
            full_warm_terminal_speed_failures.append(control)
        if tick in [300,326,337,338,339,360]:selected_tick_controls.append(control)
    row_fields=['tick','body','island','speed','angular','correction_speed','correction_angular',
        'final_depth','discovery_depth','envelope_valid','supported','quiet','timer_before','blockers']
    csv_path=ROOT/'reports/cycle5-final-sleep-island.csv'
    with csv_path.open('w') as stream:
        writer=csv.DictWriter(stream,fieldnames=row_fields);writer.writeheader()
        for row in predicates:
            output={k:row[k] for k in row_fields if k!='blockers'};output['blockers']=';'.join(blockers(row));writer.writerow(output)
    summary={'engine_commit':'2b21edcf97fcdddf23c7404e686efdb93a9fd7fd',
        'scope':'read-only exhausted-cycle evidence; no changed engine, extra simulation horizon, or acceptance threshold',
        'certification_manifest':'reports/cycle5-final-sleep-observation.manifest.json',
        'trace_compressed_sha256':hashlib.sha256(TRACE.read_bytes()).hexdigest(),
        'observed_ticks_inclusive':[240,360],
        'sleep_configuration':{'linear_speed_strict_m_s':.05,'angular_speed_strict_rad_s':.05,
            'actual_correction_linear_strict_m_s':.05,'actual_correction_angular_strict_rad_s':.05,
            'final_and_discovery_depth_max_m':.003,'quiet_time_s':.4,'fixed_dt_s':1/60},
        'final_awake_ids':ids,'final_island_roots':sorted({b['island'] for b in final['bodies']}),
        'final_links':final['links'],
        'final_all_instantaneous_predicates_pass':all(b['final_predicate']['quiet'] for b in bodies),
        'final_island_min_quiet_time_s':min(b['timer'] for b in final['bodies']),
        'all_six_quiet_spans':spans(quiet_ticks),'bodies':bodies,
        'cache_and_contact_state':{'scope':'all generated rows touching the final six bodies, ticks240–360, all four substeps',
            'all_active_row_counts_match_official_for_each_tick':True,'final_six_rows':len(contact_rows),
            'final_six_hits':sum(c['match']>=0 for c in contact_rows),
            'final_six_hit_rate':sum(c['match']>=0 for c in contact_rows)/len(contact_rows),
            'positive_impulse_matches':sum(c['match']>=0 and c['cached_normal_impulse']>0 for c in contact_rows),
            'miss_reason_counts':dict(collections.Counter(c['miss'] for c in misses)),
            'reason_enum':{'0':'None','1':'NoPair','2':'Revision','3':'Separated','4':'Kind','5':'Normal','6':'Anchor','7':'Conflict'},
            'anchor_misses':len(anchors),'same_feature_anchor_misses':sum(c['same_feature_previous'] for c in anchors),
            'anchor_miss_min_distance_m':min(distances) if distances else None,
            'anchor_miss_max_distance_m':max(distances) if distances else None,
            'all_anchor_misses_outside_5mm':True,'accepted_row_matches_one_to_one':True,
            'final_cache_rows':len(caches),'final_cache_revisions_current':True,
            'final_cache_impulses_finite_nonnegative_and_friction_bounded':True,
            'per_pair':per_pair,'final_cache':caches,
            'terminal_speed_failures_with_entire_island_warm':full_warm_terminal_speed_failures,
            'selected_tick_controls':selected_tick_controls},
        'static_pose_snapshot':'reports/cycle5-final-sleep-observation-awake-pose.json',
        'snapshot_limit':'poses, occupancy, materials and physical velocities are retained; snapshot alone is not a causal restart. Observed cached rows are separate evidence, not an invented import state. Full causal reproduction is the unchanged 216-body fixture and seed from tick 0.',
        'simulated_beyond_tick360':False}
    output=ROOT/'reports/cycle5-final-sleep-summary.json';output.write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps({'final_awake_ids':ids,'island_min_quiet_s':summary['final_island_min_quiet_time_s'],
        'all_quiet_spans':summary['all_six_quiet_spans'],
        'cache':{k:v for k,v in summary['cache_and_contact_state'].items() if k not in ['final_cache','per_pair']},
        'last_failure':{b['id']:b['last_failure_in_observed_window'] for b in bodies}},indent=2))

if __name__=='__main__':main()
