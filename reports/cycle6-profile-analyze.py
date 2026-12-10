#!/usr/bin/env python3
"""Derive phase shares from the frozen observation; never runs physics."""
import hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
P=ROOT/'reports'
read=lambda n:json.loads((P/n).read_text())
base=read('cycle6-profile-baseline.json')
inst=read('cycle6-profile-instrumented.json')
raw=read('cycle6-profile-instrumented-profile.json')
cert=read('cycle6-profile-manifest.json')
timers={x['name']:x for x in raw['inclusive_coarse_timers']}
samples={x['mask']:x['samples'] for x in raw['samples_by_nested_scope_mask']}
world=sum(n for mask,n in samples.items() if mask&1)
narrow=sum(n for mask,n in samples.items() if mask&2)
all_samples=sum(samples.values())
def count(predicate):return sum(n for mask,n in samples.items() if predicate(mask))
categories={
 'field_evaluation':count(lambda m:m&64),
 'inside_projection_and_trace_excluding_field':count(lambda m:(m&128 or m&256) and not m&64),
 'manifold_reduction':count(lambda m:m&32),
 'patch_search_and_emission_excluding_field_projection':count(lambda m:m&16 and not m&(64|128|256)),
 'surface_walk_and_emission_excluding_field_projection':count(lambda m:m&8 and not m&(64|128|256)),
 'other_narrowphase':count(lambda m:m&2 and not m&(8|16|32|64|128|256)),
 'other_world_step':count(lambda m:m&1 and not m&2),
}
assert sum(categories.values())==world
scope=lambda name:timers[name]['ns']/1e6
count_pairs=timers['geometry_dispatch']['calls']
assert count_pairs==timers['sdf_pair']['calls']+timers['infinite_plane']['calls']
assert timers['world_step']['calls']==360 and timers['narrowphase']['calls']==1440
for name in ['baseline','instrumented']:
 assert cert['runs'][name]['hashes_equal_to_official']==360
 assert cert['runs'][name]['all_non_timing_csv_fields_equal']
 assert cert['runs'][name]['replay_compared_ticks']==360 and cert['runs'][name]['replay_bit_identical']
result={
 'engine':cert['engine'],
 'qualification_scope':'read-only cost attribution; current user regression floor evaluated by parent; original strict gate fails',
 'baseline_physics_ms':base['physics_ms'],
 'baseline_total_physics_ms':base['total_physics_ms'],
 'baseline_narrowphase_ms':base['total_narrowphase_ms'],
 'baseline_narrowphase_percent':base['narrowphase_percent'],
 'baseline_geometry_dispatches':count_pairs,
 'baseline_narrowphase_inclusive_us_per_dispatch':1000*base['total_narrowphase_ms']/count_pairs,
 'instrumented_physics_ms':inst['physics_ms'],
 'instrumented_total_physics_ms':inst['total_physics_ms'],
 'observed_total_physics_delta_percent':100*(inst['total_physics_ms']/base['total_physics_ms']-1),
 'overhead_limit':'single adjacent sequential baseline/observer comparison; includes shared-host variability, not isolated observer overhead',
 'coarse_phase_instrumented':[
  {**x,'ms':x['ns']/1e6,'percent_of_narrowphase':100*x['ns']/timers['narrowphase']['ns'],'us_per_call':x['ns']/1000/x['calls'] if x['calls'] else None}
  for x in raw['inclusive_coarse_timers']],
 'coarse_phase_contract':'inclusive timers; world, narrowphase and geometry_dispatch nest children and must not be summed. surface_walk, patch_walk and manifold_reduce are mutually disjoint; reduction also includes analytic-plane reduction.',
 'sampling':{
  'requested_interval_us':1000,'delivered_samples':all_samples,'world_samples':world,'narrowphase_samples':narrow,
  'outside_world_samples':samples.get(0,0),'forward_process_cpu_ms':raw['forward_process_cpu_ms'],
  'effective_delivered_cpu_us_per_sample':1000*raw['forward_process_cpu_ms']/all_samples,
  'disjoint_world_categories':[{ 'name':name,'samples':n,'percent_of_world_samples':100*n/world,'percent_of_narrowphase_samples':100*n/narrow if name!='other_world_step' else None} for name,n in categories.items()],
  'nested_diagnostics':{
   'field_in_patch_search_excluding_projection_samples':count(lambda m:m&16 and m&64 and not m&(128|256)),
   'field_in_surface_emission_excluding_projection_samples':count(lambda m:m&8 and m&64 and not m&(128|256)),
   'inside_projection_including_field_and_trace_samples':count(lambda m:m&128),
  },
  'limitations':'Periodic process-CPU sampling, delivered signal resolution/coalescence and correlation can bias percentages. No category milliseconds extrapolated. Scope-label and timer overhead included. Not a statistical confidence interval.',
 },
 'certification':{'official_state_hashes':360,'all_non_timing_csv_fields_equal':True,'replay_hashes':360,'production_unchanged_during_runs':cert['production_unchanged']},
}
(P/'cycle6-profile-summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'baseline':result['baseline_physics_ms'],'dispatches':count_pairs,'us_per_dispatch':result['baseline_narrowphase_inclusive_us_per_dispatch'],'coarse':result['coarse_phase_instrumented'],'sampling':result['sampling'],'total_physics_delta_percent':result['observed_total_physics_delta_percent']},indent=2))
