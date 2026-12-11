"""Verify frozen 216 hashes and exact same-config replay plus holdout tolerances."""
from pathlib import Path
import csv,json,sys
root,stock,matrix=map(Path,sys.argv[1:4])
prefix=sys.argv[4] if len(sys.argv)>4 else ""
def read(p):return list(csv.DictReader(p.open()))
def hashes(p):return [r['state_hash'] for r in read(p)]
assert len(hashes(stock))==360
result={}
for workers in (1,4):
    base=root/f'{prefix}gate-{workers}'
    assert hashes(base.with_suffix('.csv'))==hashes(stock)
    g=json.loads(base.with_suffix('.json').read_text())
    assert g['reset_exact'] and g['replay_bit_identical'] and g['replay_compared_ticks']==360
    assert g['sleeping_at_300']==g['final_sleeping']==210
    assert g['max_independent_voxel_overlap_m']<=.027
    assert g['max_floor_penetration_m']<=.00602234743093
    assert not any(r.startswith('PREFLIGHT,') for r in base.with_suffix('.log').read_text().splitlines())
    result[f'wide_{workers}']={k:g[k] for k in ('initial_state_hash','reset_exact','replay_compared_ticks',
        'sleeping_at_300','final_sleeping','max_independent_voxel_overlap_m','max_floor_penetration_m')}
cases={}
for case in ('both','mixed','compact','flat','origin','offset','shifted'):
    for f in ('frames','contacts','sleep','substeps'):
        assert (root/(prefix+case+'-1')/(f+'.csv')).read_bytes()==(root/(prefix+case+'-4')/(f+'.csv')).read_bytes(),case
    rows=read(root/(prefix+case+'-1')/'frames.csv')
    cases[case]={'floor_intrusion_mm':-1000*min(float(x['corner_floor']) for x in rows),
        'sleep':{i:next(int(r['tick']) for r in rows if r['id']==i and r['sleeping']=='1') for i in sorted({r['id'] for r in rows})}}
    if case in ('origin','offset','shifted'):
        assert cases[case]['floor_intrusion_mm']<=.13314 and cases[case]['sleep']=={'1':351}
    if case in ('both','mixed'):
        assert cases[case]['sleep']=={'4':371,'5':371}
result['toys']=cases
rows=list(csv.reader(matrix.open()))
assert len(rows)==20 and all(len(r)==10 for r in rows)
assert {r[0] for r in rows}=={'0','1'}
peak=max(-1000*float(r[6]) for r in rows)
drift=max(float(r[7]) for r in rows)
assert peak<=.13314 and drift<=2e-10 and all(r[4]==r[5]=='351' and r[-1]=='0' for r in rows)
result['matrix']={'cases':len(rows),'peak_mm':peak,'max_world_component_difference':drift}
print(json.dumps(result,indent=2))
