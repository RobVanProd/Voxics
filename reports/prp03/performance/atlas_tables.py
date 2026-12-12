#!/usr/bin/env python3
from pathlib import Path
import json
import sys
p=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parent
s=json.loads((p/'a2-summary.json').read_text())
d=json.loads((p/'a2-evidence.json').read_text())
arms='RFG'
rows=s['arms']
def trio(fn):
    return ' / '.join(f'{fn(a):.3f}' for a in arms)
def lines(vals):print('| '+' | '.join(map(str,vals))+' |')
print('''# A2 native clocks: complete tables

[Interpretation and provenance](prp03-atlas-live.md) · [All clocks](../../reports/prp03/performance/a2-time.csv)

R = R9, F = A1 impact front, G = A2 front + atlas, all with the same R4B parameters. Broad + narrow is computed per row before pooling. Nearest-rank p95 and p99 coincide with the maximum at tick 34 (12 observations per arm). The final column of the paired table splits the blocks by which arm was earlier, six blocks each. Ratios use the first named arm as numerator.
''')
print('## Each tick 34 in milliseconds\n')
lines(['Block','Order','Narrow R / F / G','Solver R / F / G','Whole caller R / F / G'])
lines(['---:','---','---:','---:','---:'])
for i,o in enumerate(s['order']):
    lines([i,o,*[trio(lambda a:rows[a]['tick34_rows'][i][k+'_ms']) for k in ('narrowphase','solver','step_return')]])
print('')
print('## Pooled observations in milliseconds\n')
lines(['Window','Stage','Median R / F / G','p95 R / F / G','p99 R / F / G','Maximum R / F / G'])
lines(['---','---','---:','---:','---:','---:'])
for region in ('tick34','crowded','full'):
    for field in ('broadphase','narrowphase','broad_narrow','solver','physics','step_return'):
        data=d['candidates'] if field=='broad_narrow' else rows
        vals=[trio(lambda a:data[a][region][field+'_ms'][k]) for k in ('median','p95','p99','maximum')]
        lines([region,field.replace('step_return','caller').replace('broad_narrow','broad + narrow'),*vals])
print('')
print('## Misses at or above 4.5 ms\n')
lines(['Arm','Window','Clock','Misses','Per run min–max','Late in all 12','Longest streak min–max','Median excess ms / run'])
lines(['---','---','---','---:','---:','---:','---:','---:'])
for region in ('crowded','full'):
    for k in ('step_return_ms','physics_ms'):
        for a in arms:
            q=rows[a][region][k]
            def span(f):return f"{q[f]['low']}–{q[f]['high']}"
            lines([a,region,k[:-3].replace('step_return','caller'),q['total_misses'],span('misses'),q['always_late'],span('streak'),f"{q['excess_ms']['median']:.2f}"])
print('')
print('## Paired comparisons of per-process means or summed excess\n')
lines(['Quantity','Reference median ms','Candidate median ms','Paired ratio','Wins','Candidate first / second ratios'])
lines(['---','---:','---:','---:','---:','---:'])
for key in ('tick34_solver_ms','tick34_narrowphase_ms','tick34_step_return_ms','crowded_narrowphase_ms','crowded_step_return_ms','crowded_excess','full_step_return_ms'):
    for lead in ('GR','GF','FR'):
        q=s['table'][lead][key]
        detail=d['paired'][lead][key+'_ms' if key=='crowded_excess' else key]
        lines([f"{lead[0]}/{lead[1]} {key.replace('_ms','').replace('step_return','caller').replace('_',' ')}",f"{q['reference']:.3f}",f"{q['candidate']:.3f}",f"{q['ratio']:.3f}",q['wins'],' / '.join(f"{detail[k]['ratio']:.3f}" for k in ('candidate_before','candidate_after'))])
