#!/usr/bin/env python3
"""Audit frozen90 gprof data and compare every non-timing observation."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import statistics
import struct
import subprocess

p=argparse.ArgumentParser()
p.add_argument('--repo',type=Path,required=True)
p.add_argument('--binary',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
if a.output.exists():raise SystemExit('Refusing to overwrite analysis')
r=a.repo/'reports'
prefix=r/'cycle4-profile-frozen90'
recorded=list(csv.DictReader(prefix.with_suffix('.csv').open()))
golden=list(csv.DictReader((r/'cycle3-attempt3-gate1.csv').open()))
summary=json.loads(prefix.with_suffix('.json').read_text())
manifest=json.loads(prefix.with_suffix('.manifest.json').read_text())
timings={'physics_ms','broadphase_ms','narrowphase_ms','solver_ms','oracle_ms'}
columns=[k for k in golden[0] if k not in timings]
assert len(recorded)==90
differences=[]
for actual,expected in zip(recorded,golden):
    for column in columns:
        if actual[column]!=expected[column]:
            differences.append({'tick':actual['tick'],'column':column,'actual':actual[column],'expected':expected[column]})
assert not differences,differences[:5]
assert summary['reset_exact'] and summary['replay_compared_ticks']==90 and summary['replay_bit_identical']
assert not summary['fault']
assert hashlib.sha256(a.binary.read_bytes()).hexdigest()==manifest['binary_sha256']

def cohort(rows):
    counters=['sdf_queries','position_sdf_queries','final_sdf_queries','projection_probes','projection_face_tests',
              'candidate_refresh_evaluations','candidate_refresh_passes','raw_contacts','duplicate_contacts',
              'optimized_patches','patch_search_limit_hits','geometry_refreshes','total_contact_rows']
    values={k:sum(int(row[k]) for row in rows) for k in counters}
    for k in ('physics_ms','broadphase_ms','narrowphase_ms','solver_ms'):
        values[k]=sum(float(row[k]) for row in rows)
    values['ticks']=len(rows)
    values['midpoint_median_physics_ms']=statistics.median(float(row['physics_ms']) for row in rows)
    values['narrowphase_fraction']=values['narrowphase_ms']/values['physics_ms']
    values['discovery_field_probes']=values['sdf_queries']-values['position_sdf_queries']-values['final_sdf_queries']
    values['position_plus_final_probe_fraction']=(values['position_sdf_queries']+values['final_sdf_queries'])/values['sdf_queries']
    return values

flat=prefix.with_suffix('.flat.txt').read_text()
pattern=re.compile(r'^\s*(\d+\.\d+)\s+(\d+\.\d+)\s+(\d+\.\d+)(?:\s+(\d+)\s+([\d.]+)\s+([\d.]+))?\s+(.+)$')
functions=[]
for line in flat.splitlines():
    m=pattern.match(line)
    if not m:continue
    percentage,cumulative,self_seconds,calls,self_call,total_call,name=m.groups()
    functions.append({'function':name,'sample_share_percent':float(percentage),'self_seconds':float(self_seconds),
                      'gprof_entry_calls':int(calls) if calls else None})
assert functions[0]['function'].startswith('voxics::CollisionShape::projectInside(')
assert functions[1]['function'].startswith('voxics::CollisionShape::evaluateField(')
assert functions[2]['function'].startswith('voxics::reduceContacts(')

raw=prefix.with_suffix('.gmon').read_bytes()
assert raw[:4]==b'gmon' and raw[20]==0
low,high,size,rate=struct.unpack_from('<QQII',raw,21)
histogram=struct.unpack_from('<'+str(size)+'H',raw,61)
width=(high-low)/size
symbol_checks=[]
targets={f['function'] for f in functions[:3]}
for line in subprocess.check_output(['nm','-n','-S','-C',str(a.binary)],text=True).splitlines():
    fields=line.split(maxsplit=3)
    if len(fields)!=4 or fields[2]!='T' or fields[3] not in targets:continue
    address,length=int(fields[0],16),int(fields[1],16)
    samples=sum(n for i,n in enumerate(histogram) if address<=low+(i+.5)*width<address+length)
    symbol_checks.append({'function':fields[3],'address':hex(address),'bytes':length,'histogram_bin_midpoint_samples':samples,
                          'histogram_bin_midpoint_seconds':samples/rate})
assert len(symbol_checks)==3
file_inputs=['cycle3-attempt3-gate1.csv','cycle4-profile-frozen90.csv','cycle4-profile-frozen90.json',
             'cycle4-profile-frozen90.gmon','cycle4-profile-frozen90.flat.txt','cycle4-profile-frozen90.gprof.txt',
             'cycle4-profile-frozen90.manifest.json','cycle4-profile-prepare.manifest.json']
out={'diagnostic_only':True,'physics_source_changed':False,'full_360_tick_trials':0,'profile_prefix_invocations':1,'profile_prefix_world_steps':90,
     'separate_reset_replay_steps':90,'frozen_physics_commit':manifest['frozen_physics'],'cpu':summary['cpu'],
     'non_timing_columns_compared':columns,'non_timing_values_compared':90*len(columns),'all_non_timing_values_match':True,
     'state_hashes_matching_archive':90,'reset_exact':True,'replay_hashes_matching':90,'fault':'',
     'original90':cohort(golden[:90]),'original260':cohort(golden),'profiled90':cohort(recorded),
     'sample_rate_hz':rate,'histogram_sample_count':sum(histogram),'histogram_seconds':sum(histogram)/rate,
     'top_functions':functions[:10],'top3_share_percent_printed':sum(f['sample_share_percent'] for f in functions[:3]),
     'raw_symbol_checks':symbol_checks,
     'profile_window':'Only forward World::step; setup/oracle/reset/replay disabled by moncontrol',
     'profile_is_acceptance_timing':False,'phase_timings_from_callgraph_used':False,
     'line_profile_usable':False,'line_profile_error':prefix.with_suffix('.line-flat.stderr.txt').read_text().strip(),
     'raw_histogram_scope':'Main executable address histogram; shared-library/profiling overhead and descheduled time not fully attributed.',
     'field_probe_counters_are_timing_fractions':False,
     'patch_optimizer_projection_audit':{
         'probe_function':'CollisionShape::evaluateField','objective':'raw field_value and field_gradient',
         'seed_probes_use_projectInside':False,'descent_and_backtracking_use_projectInside':False,
         'projection_only_at_emit_or_querySdf':True,'deferred_projection_already_implemented':True,
         'projection_result_consumed':['status','distance','normal','target anchor','admission','manifold depth/bucket ordering'],
         'final_raw_probe_redundancy_not_assumed':'The final relative.apply(stored source point) can round differently from origin + u*edge_u + v*edge_v; source comment explicitly preserves anchor agreement.'},
     'input_sha256':{name:hashlib.sha256((r/name).read_bytes()).hexdigest() for name in file_inputs}}
a.output.write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps({k:out[k] for k in ('state_hashes_matching_archive','non_timing_values_compared','histogram_seconds','top3_share_percent_printed','line_profile_usable')},indent=2))
