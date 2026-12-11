"""Reject drift against frozen stock and record distinct potential substitutions."""
import csv,json,sys
from pathlib import Path
shadow,projected,stock=map(Path,sys.argv[1:])
def observations(path):
    return sorted({tuple(r.strip().split(',')[1:]) for r in path.read_text().splitlines() if r.startswith('SHADOW,')},
                  key=lambda row: tuple(map(int,row[:3])))
def summary(rows):
    return {'distinct_eligible_violations':len(rows),'strictly_improved':sum(int(r[6])>=0 for r in rows),
            'alternative_solves':sum(int(r[7]) for r in rows),
            'maximum_improvement_mm':1000*max((float(r[5])-float(r[3]) for r in rows),default=0)}
def hashes(base):
    return [r['state_hash'] for r in csv.DictReader(base.with_suffix('.csv').open())]
baseline=hashes(stock)
assert len(baseline)==360
result={}
for mode,root in [('pre_projection',shadow),('post_projection',projected)]:
    detail={}; result[mode]=detail
    for c in ('both','mixed','compact','origin','offset','shifted','flat'):
        serial=observations(root/(c+'-1.log'))
        assert serial==observations(root/(c+'-4.log')),c
        stat=detail[c]=summary(serial)
        if c in ('origin','offset','shifted'):
            pivot=next(r for r in serial if tuple(r[:3])==('154','0','1'))
            stat['frozen_pivot']={'stock_gap_mm':1000*float(pivot[3]),
                'best_gap_mm':1000*float(pivot[5]),'best_feature':int(pivot[6])}
    for workers in ((1,4) if root==shadow else (4,)):
        d=root/('gate-'+str(workers))
        g=json.loads(d.with_suffix('.json').read_text())
        assert hashes(d)==baseline and g['replay_bit_identical'] and g['reset_exact'] and g['replay_compared_ticks']==360
        assert g['sleeping_at_300']==g['final_sleeping']==210
        reference=json.loads(stock.with_suffix('.json').read_text())
        for key in ('initial_state_hash','max_floor_penetration_m','max_independent_voxel_overlap_m'):
            if key in g:assert g[key]==reference[key],key
        detail['wide_'+str(workers)]={**summary(observations(d.with_suffix('.log'))),
            'exact_stock_ticks':len(baseline),'sleeping_5s':g['sleeping_at_300'],'sleeping_6s':g['final_sleeping'],
            'floor_intrusion_mm':1000*g['max_floor_penetration_m'], 'sat_mm':1000*g['max_independent_voxel_overlap_m']}
    if root==shadow: assert observations(root/'gate-1.log')==observations(root/'gate-4.log')
print(json.dumps(result,indent=2))
