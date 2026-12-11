import csv,json,sys
from pathlib import Path
root=Path(sys.argv[1])
keys='x y z qw qx qy qz vx vy vz wx wy wz'.split()
answer={}
for v in ('0','54','162'):
    rows={}
    for case in ('origin','offset','shifted'):
        p=root/f'combined-{case}-{v}'
        a=list(csv.DictReader((p/'frames.csv').open()))
        rows[case]=a
        answer.setdefault(v,{})[case]={'peak_floor_m':max(0,-min(float(r['corner_floor']) for r in a)),
                      'sleep_tick':next((int(r['tick']) for r in a if r['sleeping']=='1'),None)}
    for case in ('offset','shifted'):
        drift=[max(abs(float(x[k])-(float(y[k])-(5 if k=='x' else 0))) for k in keys)
               for x,y in zip(rows['origin'],rows[case])]
        answer[v][case]['max_translated_residual']=max(drift)
        answer[v][case]['first_divergent_frame']=next((x['tick'] for x,e in zip(rows['origin'],drift) if e>2e-10),None)
print(json.dumps(answer,indent=2))
