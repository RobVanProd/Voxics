"""Verify the provisional physical regression contract; not the strict Gate 1."""
import argparse,csv,json,sys
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('runs',type=Path,nargs='+',help='matching JSON output prefixes (without suffix)')
p.add_argument('--stock',type=Path,required=True)
ns=p.parse_args()
def load(path):
    with path.open() as f:
        return list(csv.DictReader(f))
gold=[x['state_hash'] for x in load(ns.stock)]
assert len(gold)==360
result={}
for path in ns.runs:
    d=json.loads(path.with_suffix('.json').read_text())
    csv_rows=load(path.with_suffix('.csv'))
    assert [x['state_hash'] for x in csv_rows]==gold,path
    assert len(csv_rows)==360 and d['completed_ticks']==360,path
    assert d['reset_exact'] and d['replay_bit_identical'] and d['replay_compared_ticks']==360,path
    assert d['sleeping_at_300']==210 and d['final_sleeping']==210,path
    assert d["contact_coherence"]["warm_hits"]==435155 and d["contact_coherence"]["solver_rows"]==471118,path
    assert d['max_independent_voxel_overlap_m']<=.0268705410084,path
    assert d['max_floor_penetration_m']<=.00602234743093,path
    assert all(int(x['geometry_refreshes'])==4 and int(x['position_sdf_queries'])==0 and
               int(x['final_sdf_queries'])==0 and int(x['analytic_refresh_queries'])==0 for x in csv_rows),path
    counters=['floor_support_trials','floor_support_admissions','floor_support_exits','floor_support_overflow']
    state=None
    if counters[0] in csv_rows[0]:
        state={k:sum(int(x[k]) for x in csv_rows) for k in counters}
        assert not any(state.values()),path
    result[path.name]={'tested_threads':d['threads'],'wide_candidate_work':state,
        'matches_stock_ticks':len(csv_rows),'reset_exact':True,'reported_historical_strict_gate_pass':d['pass'],
        'sat_m':d['max_independent_voxel_overlap_m'],'floor_intrusion_m':d['max_floor_penetration_m'],
        'sleeping_at_5s':d['sleeping_at_300'],'sleeping_at_6s':d['final_sleeping'],
        'timing_ms':d['physics_ms'],'warm_matches':d['contact_coherence']['warm_hits'], 'solver_rows':d['contact_coherence']['solver_rows']}
print(json.dumps(result,indent=2))
