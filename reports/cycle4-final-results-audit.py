#!/usr/bin/env python3
"""Offline evidence audit only: no engine execution, time stepping or source edits."""
import csv
import functools
import hashlib
import json
import math
from pathlib import Path
import re
import statistics
import subprocess

ROOT=Path(__file__).resolve().parents[1]
COMMIT='b7853470860729a88fc20f7ca617a00122eb5614'
checks=[]
inputs={}
def check(name,value,details=None):
    checks.append({'name':name,'pass':bool(value),**({'details':details} if details is not None else {})})
def load(path):
    p=ROOT/path
    inputs[path]=hashlib.sha256(p.read_bytes()).hexdigest()
    return json.loads(p.read_text())
def close(a,b): return math.isclose(float(a),float(b),rel_tol=6e-12,abs_tol=1e-12)
@functools.lru_cache(None)
def committed(commit,path):
    p=subprocess.run(['git','show',commit+':'+path],cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    return p.stdout if p.returncode==0 else None

def source_audit(manifest,commit,engine_only=False):
    matched=[];mismatches=[];untracked=[]
    for path,expected in manifest['source_sha256'].items():
        if engine_only and path.split('/')[0] not in ('include','src','tests','apps'):continue
        data=committed(commit,path)
        if data is None:untracked.append(path)
        elif hashlib.sha256(data).hexdigest()!=expected:mismatches.append(path)
        else:matched.append(path)
    return {'matched':len(matched),'mismatches':mismatches,'untracked_nonengine_entries':untracked}

def percentile(v,p):return sorted(v)[math.ceil(len(v)*p)-1]
sum_fields={
 'total_sdf_queries':'sdf_queries','total_analytic_pairs':'analytic_pairs',
 'total_analytic_queries':'analytic_queries','total_analytic_refresh_queries':'analytic_refresh_queries',
 'total_analytic_contacts':'analytic_contacts','total_duplicate_contacts':'duplicate_contacts',
 'total_projection_face_tests':'projection_face_tests','total_candidate_refresh_passes':'candidate_refresh_passes',
 'total_candidate_refresh_evaluations':'candidate_refresh_evaluations','total_candidate_refresh_admitted':'candidate_refresh_admitted',
 'total_candidate_refresh_contacts':'candidate_refresh_contacts','total_position_anchor_updates':'position_anchor_updates',
 'total_final_anchor_updates':'final_anchor_updates','total_position_corrections':'position_correction_count',
 'total_omitted_normal_groups':'omitted_normal_groups','total_rejected_speculative_normals':'rejected_speculative_normals',
 'total_contact_rows_generated':'total_contact_rows','total_position_sdf_queries':'position_sdf_queries',
 'total_projection_probes':'projection_probes','total_projection_failures':'projection_failures',
 'total_optimized_patches':'optimized_patches','total_patch_search_limit_hits':'patch_search_limit_hits',
 'total_boundary_normal_queries':'boundary_normal_queries','total_final_sdf_queries':'final_sdf_queries',
 'total_final_retained_contacts':'final_retained_contacts','total_discovery_envelope_exceedances':'discovery_envelope_exceedances',
 'total_contact_wake_events':'contact_wake_events','total_discarded_sleeping_contact_rows':'discarded_sleeping_contact_rows'}
max_fields={'max_contact_penetration_m':'max_penetration_m','max_independent_voxel_overlap_m':'oracle_max_overlap_m',
 'max_floor_penetration_m':'floor_intrusion_m','max_candidate_refresh_passes':'candidate_refresh_passes',
 'peak_candidate_witnesses':'peak_candidate_witnesses','candidate_pool_peak_bytes':'candidate_pool_peak_bytes',
 'max_position_correction_m':'max_position_correction_m','max_position_surface_motion_m':'max_position_surface_motion_m',
 'max_position_rotation_rad':'max_position_rotation_rad','max_position_linear_rate_m_s':'max_position_linear_rate',
 'max_position_angular_rate_rad_s':'max_position_angular_rate','max_geometry_refreshes_per_tick':'geometry_refreshes',
 'max_actual_motion_ratio':'max_actual_motion_ratio','max_discovery_envelope_ratio':'max_discovery_envelope_ratio',
 'max_dynamic_contact_pairs':'dynamic_contact_pairs','peak_contacts':'contacts','max_dynamic_impulse_pairs':'dynamic_impulse_pairs',
 'peak_raw_contacts':'raw_contacts','peak_engine_memory_bytes':'memory_bytes','peak_staged_manifold_bytes':'staged_manifold_peak_bytes'}
zero_cols=['candidate_refresh_passes','candidate_refresh_evaluations','candidate_refresh_admitted',
 'candidate_refresh_contacts','peak_candidate_witnesses','candidate_pool_peak_bytes','position_sdf_queries',
 'final_sdf_queries','analytic_refresh_queries','invalid_gradients','saturated_queries','outside_band_queries','projection_failures']
all_rows={};reports={};attempts=[]
for attempt in (1,2,3):
    prefix=f'reports/cycle4-attempt{attempt}-gate1'
    report=load(prefix+'.json');manifest=load(prefix+'.manifest.json');reports[attempt]=report
    csv_path=ROOT/(prefix+'.csv');inputs[prefix+'.csv']=hashlib.sha256(csv_path.read_bytes()).hexdigest()
    with csv_path.open() as f: rows=list(csv.DictReader(f))
    all_rows[attempt]=rows
    suite_record=load(f'reports/cycle4-attempt{attempt}-suite.json')
    before=len(checks)
    check(f'attempt{attempt}: recorded component suite',suite_record['source_commit']==manifest['source_commit'] and suite_record.get('pass',suite_record.get('all_pass',False)) and suite_record['passed']==suite_record['total']==len(suite_record['tests']) and all(t['exit_code']==0 for t in suite_record['tests']))
    check(f'attempt{attempt}: sequential 360 CSV rows',[int(r['tick']) for r in rows]==list(range(1,361)))
    check(f'attempt{attempt}: finite CSV',all(math.isfinite(float(v)) for row in rows for v in row.values()))
    check(f'attempt{attempt}: active+sleeping',all(int(r['active'])+int(r['sleeping'])==216 for r in rows))
    check(f'attempt{attempt}: simulation times',all(close(float(r['simulation_s']),int(r['tick'])/60) for r in rows))
    check(f'attempt{attempt}: complete recorded',report['complete'] and report['completed_ticks']==360 and not report['fault'])
    check(f'attempt{attempt}: failure exit matches gate',manifest['exit_code']==1 and report['pass'] is False)
    for k,col in sum_fields.items():
        if k in report:check(f'attempt{attempt}: {k}',sum(int(r[col]) for r in rows)==report[k])
    for k,col in max_fields.items():
        if k in report:check(f'attempt{attempt}: {k}',close(max(float(r[col]) for r in rows),report[k]))
    totals={col:sum(float(r[col]) for r in rows) for col in ('physics_ms','broadphase_ms','narrowphase_ms','solver_ms','oracle_ms')}
    check(f'attempt{attempt}: physics sum',close(totals['physics_ms'],report['total_physics_ms']))
    check(f'attempt{attempt}: narrowphase sum',close(totals['narrowphase_ms'],report['total_narrowphase_ms']))
    check(f'attempt{attempt}: oracle sum',close(totals['oracle_ms'],report['independent_oracle_total_ms']))
    stage_names=('broadphase_ms','narrowphase_ms','solver_ms')
    unclassified=[float(r['physics_ms'])-sum(float(r[c]) for c in stage_names) for r in rows]
    check(f'attempt{attempt}: phase sums do not exceed tick',min(unclassified)>=-1e-9)
    stage={c:{'total_ms':totals[c],'mean_ms':totals[c]/len(rows),'percent_physics':100*totals[c]/totals['physics_ms']} for c in stage_names}
    stage['unclassified_ms']={'total_ms':sum(unclassified),'mean_ms':statistics.mean(unclassified),'percent_physics':100*sum(unclassified)/totals['physics_ms']}
    check(f'attempt{attempt}: narrowphase percentage',close(stage['narrowphase_ms']['percent_physics'],report['narrowphase_percent']))
    v=[float(r['physics_ms']) for r in rows]
    timing={'median':statistics.median(v),'p50':percentile(v,.5),'p95':percentile(v,.95),'p99':percentile(v,.99),'max':max(v),'mean':statistics.mean(v)}
    for k,expected in report['physics_ms'].items():check(f'attempt{attempt}: timing {k}',close(timing[k],expected))
    check(f'attempt{attempt}: active timing same',all(int(r['active'])>0 for r in rows) and report['active_physics_ms']==report['physics_ms'])
    check(f'attempt{attempt}: timing pass false',not report['timing_pass'] and timing['max']>=4.5)
    cap=report['position_correction_cap_m']*(1+64*2.220446049250313e-16)
    surface_cap=report['position_surface_motion_cap_m']*(1+64*2.220446049250313e-16)
    check(f'attempt{attempt}: all correction caps',all(float(r['max_position_correction_m'])<=cap and float(r['max_position_surface_motion_m'])<=surface_cap and int(r['position_correction_caps_ok'])==1 for r in rows))
    check(f'attempt{attempt}: all one-discovery architecture',all(int(r['geometry_refreshes'])==4 and int(r['geometry_budget_ok'])==1 for r in rows))
    check(f'attempt{attempt}: forbidden work/query errors zero',all(int(r[c])==0 for r in rows for c in zero_cols))
    check(f'attempt{attempt}: actual travel guard',all(float(r['max_actual_motion_ratio'])<=2 and float(r['max_motion_ratio'])<=2 for r in rows))
    check(f'attempt{attempt}: five second sleeping',int(rows[299]['sleeping'])==report['sleeping_at_300'])
    check(f'attempt{attempt}: final sleeping',int(rows[-1]['sleeping'])==report['final_sleeping'])
    check(f'attempt{attempt}: recorded exact reset/replay',report['reset_exact'] and report['replay_bit_identical'] and report['replay_prefix_identical'] and report['replay_compared_ticks']==360 and report['first_replay_mismatch_tick']==-1)
    source=source_audit(manifest,manifest['source_commit'],True)
    check(f'attempt{attempt}: manifest source hashes equal frozen commit',not source['mismatches'] and not source['untracked_nonengine_entries'],source)
    sat=max(rows,key=lambda r:float(r['oracle_max_overlap_m']));floor=max(rows,key=lambda r:float(r['floor_intrusion_m']));anchor=max(rows,key=lambda r:float(r['max_penetration_m']))
    if 'max_independent_voxel_overlap_tick' in report:
        check(f'attempt{attempt}: SAT attribution',int(sat['tick'])==report['max_independent_voxel_overlap_tick'] and int(sat['oracle_body_a'])==report['max_independent_voxel_overlap_body_a'] and int(sat['oracle_body_b'])==report['max_independent_voxel_overlap_body_b'])
        check(f'attempt{attempt}: floor attribution',int(floor['tick'])==report['max_floor_penetration_tick'] and int(floor['floor_intrusion_body'])==report['max_floor_penetration_body'])
    attempts.append({'attempt':attempt,'source_commit':manifest['source_commit'],'csv_rows':len(rows),'csv_columns':len(rows[0]),'source_audit':source,'recorded_component_suite':{'passed':suite_record['passed'],'total':suite_record['total']},
       'replay_record':{k:report[k] for k in ('reset_exact','replay_bit_identical','replay_compared_ticks','first_replay_mismatch_tick','reset_ms')},
       'physics_ms':timing,'phase_costs':stage,'physics_ticks_at_or_above_4_5_ms':sum(x>=4.5 for x in v),
       'sleeping_at_5s':report['sleeping_at_300'],'sleeping_percent_at_5s':100*report['sleeping_at_300']/216,'sleeping_final':report['final_sleeping'],
       'sat':{'depth_m':float(sat['oracle_max_overlap_m']),'tick':int(sat['tick']),'body_ids':[int(sat['oracle_body_a']),int(sat['oracle_body_b'])],'ticks_above_25mm':sum(float(r['oracle_max_overlap_m'])>.025 for r in rows)},
       'floor':{'depth_m':float(floor['floor_intrusion_m']),'tick':int(floor['tick']),'body_id':int(floor['floor_intrusion_body'])},
       'stored_anchor':{'depth_m':float(anchor['max_penetration_m']),'tick':int(anchor['tick']),'ticks_above_25mm':sum(float(r['max_penetration_m'])>.025 for r in rows)},
       'geometry_discoveries':sum(int(r['geometry_refreshes']) for r in rows),'discovery_envelope_exceedances':report['total_discovery_envelope_exceedances'],
       'maximum_actual_travel_voxels_per_substep':report['max_actual_motion_ratio'],'maximum_discovery_envelope_ratio':report['max_discovery_envelope_ratio'],
       'peak_engine_memory_bytes':report['peak_engine_memory_bytes'],'peak_process_rss_bytes':report['peak_process_rss_bytes'],
       'zero_narrowphase_hypothetical_remainder_ms':{'mean':statistics.mean(float(r['physics_ms'])-float(r['narrowphase_ms']) for r in rows),'median':statistics.median(float(r['physics_ms'])-float(r['narrowphase_ms']) for r in rows)},
       'checks':len(checks)-before})

# Confirm frozen exact-cache trajectory comparison without using its result file.
exclude={'physics_ms','broadphase_ms','narrowphase_ms','solver_ms','memory_bytes','sdf_queries','oracle_ms','projection_probes','projection_face_tests'}
columns=[c for c in all_rows[1][0] if c not in exclude]
changes=[{'tick':int(a['tick']),'column':c,'a':a[c],'b':b[c]} for a,b in zip(all_rows[1],all_rows[2]) for c in columns if a[c]!=b[c]]
check('attempt1/2: identical physical CSV',not changes)
check('attempt1/2/3: same fixture and solver settings',all(reports[1][k]==reports[i][k] for i in (2,3) for k in ('fixture','seed','bodies','dynamic_voxels','fixed_dt_s','substeps','velocity_iterations','position_iterations','penetration_slop_m','position_relaxation','position_correction_cap_m','position_surface_motion_cap_m','contact_margin_voxels','max_motion_voxels_per_substep','friction','restitution','sleep_enabled','initial_state_hash')))

# Verify saved final suite provenance and binaries, without executing them.
suite=load('reports/cycle4-attempt3-suite.json')
expected_programs=re.search(r'^TESTS := (.+)$',committed(COMMIT,'Makefile').decode(),re.MULTILINE).group(1).split()
check('final suite: exact Makefile executable list',[t['program'] for t in suite['tests']]==expected_programs)
check('final suite: all 18 pass',suite['source_commit']==COMMIT and suite['pass'] and suite['passed']==suite['total']==len(suite['tests'])==18 and all(t['exit_code']==0 for t in suite['tests']))
component=[]
for t in suite['tests']:
    manifest=load(t['manifest']);source=source_audit(manifest,COMMIT,True)
    binary=ROOT/t['program'];binary_matches=binary.exists() and hashlib.sha256(binary.read_bytes()).hexdigest()==manifest['binary_sha256']
    log=t['manifest'].replace('.manifest.json','.log');text=(ROOT/log).read_text();inputs[log]=hashlib.sha256((ROOT/log).read_bytes()).hexdigest()
    log_matches=('PASS' in text)
    if t['program']=='build/repro_floor':
        # This legacy executable reports a scalar and exits 0 on <=25 mm;
        # it does not print a PASS marker. Verify its actual source contract.
        match=re.search(r'physical_floor_penetration_m=([^ ]+)',text)
        log_matches=bool(match) and float(match.group(1))<=.025
        source_path='reports/repro_floor.cpp'
        source_data=committed(COMMIT,source_path)
        check('legacy repro source equals frozen tracked input',source_data==(ROOT/source_path).read_bytes())
        inputs[source_path]=hashlib.sha256(source_data).hexdigest()
    all_source=source_audit(manifest,COMMIT,False)
    check('component '+t['program'],manifest['source_commit']==COMMIT and manifest['exit_code']==0 and not source['mismatches'] and not source['untracked_nonengine_entries'] and not all_source['mismatches'] and binary_matches and log_matches)
    check('component tracked worktree clean '+t['program'],all(line.startswith('?? ') for line in manifest['worktree_status'].splitlines()))
    component.append({'program':t['program'],'exit_code':manifest['exit_code'],'binary_sha256_matches_current_file':binary_matches,'engine_source_hashes_verified':source['matched'],'all_tracked_source_hashes_verified':all_source['matched'],'untracked_nonengine_manifest_entries':all_source['untracked_nonengine_entries'],'recorded_wall_ms':manifest['wall_s']*1000})
final_manifest=load('reports/cycle4-attempt3-gate1.manifest.json')
check('final benchmark binary provenance',hashlib.sha256((ROOT/'build/gate1_bench').read_bytes()).hexdigest()==final_manifest['binary_sha256'])

# Independent offline full-occupancy static SAT/floor measurement from sidecars.
# No World, SDF, collision query, impulse cache or time stepping is used.
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def mul(a,s):return tuple(x*s for x in a)
def dot(a,b):return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def rotate(q,p):
    t=mul(cross(q[1:],p),2.)
    return add(add(p,mul(t,q[0])),cross(q[1:],t))
def normalize(q):
    inv=1/math.sqrt(sum(v*v for v in q))
    return tuple(v*inv for v in q)
def apply(transform,p):return add(transform['position'],rotate(transform['rotation_wxyz'],p))
def axes(body):
    q=normalize(body['orientation_wxyz'])
    return [rotate(q,v) for v in ((1.,0.,0.),(0.,1.,0.),(0.,0.,1.))]
def static_sat(body_a,body_b):
    # Keep the oracle's smaller-occupancy source order for floating comparison,
    # but enumerate EVERY occupied pair, independently of its range culling.
    if len(body_a['occupied_voxels'])>len(body_b['occupied_voxels']):body_a,body_b=body_b,body_a
    a=axes(body_a);b=axes(body_b);directions=[];radii=[]
    for axis in a+b+[cross(u,v) for u in a for v in b]:
        squared=dot(axis,axis)
        if squared==0:continue
        axis=mul(axis,1/math.sqrt(squared));radius=0.
        for v in a:radius+=.5*body_a['voxel_size_m']*abs(dot(v,axis))
        for v in b:radius+=.5*body_b['voxel_size_m']*abs(dot(v,axis))
        directions.append(axis);radii.append(radius)
    centers=[]
    for body in (body_a,body_b):
        centers.append([(v[:3],apply(body['grid_transform'],tuple((c+.5)*body['voxel_size_m'] for c in v[:3]))) for v in body['occupied_voxels']])
    best=0.;witness=None;positive=0
    for va,pa in centers[0]:
        for vb,pb in centers[1]:
            delta=sub(pb,pa);depth=math.inf
            for axis,radius in zip(directions,radii):
                d=radius-abs(dot(delta,axis))
                if d<0:depth=-1.;break
                depth=min(depth,d)
            if depth>0:positive+=1
            if depth>best:best=depth;witness={'a':va,'b':vb}
    return {'depth_m':best,'source_body_ids':[body_a['id'],body_b['id']],'occupied_pairs_enumerated':len(centers[0])*len(centers[1]),'overlapping_occupied_pairs':positive,'voxel_witness':witness,'axes':len(directions)}
def static_floor(plane,body):
    low=math.inf;witness=None
    q=plane['grid_transform']['rotation_wxyz'];inverse=(q[0],-q[1],-q[2],-q[3])
    for v in body['occupied_voxels']:
        for corner in range(8):
            p=tuple((v[k]+((corner>>k)&1))*body['voxel_size_m'] for k in range(3))
            world=apply(body['grid_transform'],p)
            local=rotate(inverse,sub(world,plane['grid_transform']['position']))
            if local[1]<low:low=local[1];witness={'voxel':v[:3],'corner_bits_xyz':corner,'world':world}
    return {'depth_m':max(0.,-low),'occupied_corners_enumerated':8*len(body['occupied_voxels']),'witness':witness}

# Reconstruct only immutable voxel masks from the published fixture RNG.
state=reports[3]['seed']
def next_rng():
    global state
    state^=(state<<13)&0xffffffff;state^=state>>17;state^=(state<<5)&0xffffffff;state&=0xffffffff
    return state
masks={}
for i in range(216):
    vox=[]
    for z in range(5):
        for y in range(5):
            for x in range(5):
                boundary=int(x in (0,4))+int(y in (0,4))+int(z in (0,4))
                remove=boundary==3 or (boundary==2 and ((next_rng()+i)&0xffffffff)%4==0)
                if not remove:vox.append([x,y,z,1])
    masks[i+1]=vox
    for _ in range(3):next_rng() # Fixed orientation consumes three draws.
check('fixture immutable voxel total',sum(map(len,masks.values()))==23368)
peaks=[]
for attempt in (2,3):
    for kind,column in (('sat','oracle_max_overlap_m'),('floor','floor_intrusion_m')):
        path=f'reports/cycle4-attempt{attempt}-gate1-peak-{kind}.json';snap=load(path)
        row=all_rows[attempt][snap['tick']-1]
        check(f'attempt{attempt}: {kind} peak metadata',snap['captured'] and snap['state_hash']==row['state_hash'] and close(snap['depth_m'],row[column]) and snap['depth_m']==max(float(r[column]) for r in all_rows[attempt]))
        check(f'attempt{attempt}: {kind} frozen occupancy',all(b['occupied_voxels']==masks[b['id']] for b in snap['bodies'] if b['kind']=='Voxel'))
        if kind=='sat':
            result=static_sat(*snap['bodies'])
            check(f'attempt{attempt}: SAT body IDs',sorted(b['id'] for b in snap['bodies'])==sorted((int(row['oracle_body_a']),int(row['oracle_body_b']))))
        else:
            plane=next(b for b in snap['bodies'] if b['kind']=='InfinitePlane');body=next(b for b in snap['bodies'] if b['kind']=='Voxel');result=static_floor(plane,body)
            check(f'attempt{attempt}: floor body ID',body['id']==int(row['floor_intrusion_body']))
        result.update(attempt=attempt,kind=kind,tick=snap['tick'],saved_depth_m=snap['depth_m'],absolute_error_m=abs(result['depth_m']-snap['depth_m']))
        check(f'attempt{attempt}: offline {kind} geometry',result['absolute_error_m']<=1e-12,result['absolute_error_m'])
        peaks.append(result)

final=reports[3];rows=all_rows[3]
new_counts={k:final[k] for k in ('total_contact_wake_events','total_discarded_sleeping_contact_rows','peak_staged_manifold_bytes','total_position_corrections','total_position_anchor_updates','total_final_anchor_updates','peak_contacts','total_contact_rows_generated')}
new_counts['wake_ticks']=[{'tick':int(r['tick']),'events':int(r['contact_wake_events'])} for r in rows if int(r['contact_wake_events'])]
new_counts['ticks_with_discarded_sleeping_rows']=sum(int(r['discarded_sleeping_contact_rows'])>0 for r in rows)
new_counts['peak_persistent_engine_bytes_excluding_named_staging']=max(int(r['memory_bytes'])-int(r['staged_manifold_peak_bytes']) for r in rows)
changes23=[int(a['tick']) for a,b in zip(all_rows[2],all_rows[3]) if a['state_hash']!=b['state_hash']]
inputs['reports/cycle4-final-results-audit.py']=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
result={'audit_mode':'offline only; no engine execution or time stepping','frozen_final_commit':COMMIT,
 'audit_pass':all(c['pass'] for c in checks),'checks_total':len(checks),'checks_failed':[c for c in checks if not c['pass']],
 'gate_pass':False,'gate_failures':['sleep at five seconds/persistence','independent SAT overlap above 25 mm','stored-anchor residual above 25 mm','physics step above 4.5 ms'],
 'attempts':attempts,'component_suite':{'passed':suite['passed'],'total':suite['total'],'checks':component},
 'exact_cache_comparison':{'compared_columns':len(columns),'compared_values':len(columns)*360,'state_hash_matches':sum(a['state_hash']==b['state_hash'] for a,b in zip(all_rows[1],all_rows[2])),'mismatches':changes},
 'wake_change_comparison':{'first_state_hash_divergence_tick':changes23[0] if changes23 else None,'state_hash_difference_ticks':len(changes23)},
 'final_new_counters':new_counts,'offline_peak_geometry':peaks,
 'comparison_ratios':{'attempt1_to2_median_speedup':attempts[0]['physics_ms']['median']/attempts[1]['physics_ms']['median'],'attempt1_to3_median_speedup':attempts[0]['physics_ms']['median']/attempts[2]['physics_ms']['median'],'attempt2_to3_median_change_percent':100*(attempts[2]['physics_ms']['median']/attempts[1]['physics_ms']['median']-1),'final_p99_times_4_5ms':attempts[2]['physics_ms']['p99']/4.5,'final_max_times_4_5ms':attempts[2]['physics_ms']['max']/4.5},
 'evidence_limits':['Replay loop records all 360 matches, but only forward per-tick hashes are archived; no separate replay hash stream.','SAT and floor observers sample each completed outer tick, not every substep or continuous motion.','Peak sidecars capture static pair geometry, not impulse cache or surrounding bodies; they are not full dynamic reproductions.','One recorded timing run per candidate; Attempt 3 changes trajectory; no statistical repeatability claim.','Projection-face counter meaning changes in Attempt 2; it is not comparable with Attempt 1.','Engine memory adds named staging in Attempt 3; RSS includes other allocations and is not a pure cache/staging delta.','No threading-only conclusion: overlap, continued motion and discovery-envelope coverage remain unresolved.','Per-check source hash enumeration omits reports/repro_floor.cpp; its current bytes match the frozen tracked source and the recorded tracked worktree was clean.'],
 'input_sha256':inputs}
(ROOT/'reports/cycle4-final-metrics.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:result[k] for k in ('audit_pass','checks_total','checks_failed','exact_cache_comparison','wake_change_comparison','final_new_counters','comparison_ratios')},indent=2))
print(json.dumps({'offline_peak_geometry':peaks,'phase_costs':attempts[-1]['phase_costs'],'zero_narrowphase_hypothetical_remainder_ms':attempts[-1]['zero_narrowphase_hypothetical_remainder_ms']},indent=2))
