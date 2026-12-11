"""Analyze interventions at the one frozen boundary only; later sleep is descriptive."""
import csv,itertools,json,sys
from pathlib import Path
out=Path(sys.argv[1])
cases=("origin","offset","shifted")
variants=("stock","0","2","54","108","162","999999")
vectors="x y z qw qx qy qz vx vy vz wx wy wz".split()
corners=tuple(itertools.product((-.0625,.0625),(-.25,.25),(-.1875,.1875)))
def read(p):return list(csv.DictReader(p.open(newline="")))
def independent_floor(r):
    w,x,y,z=(float(r[k]) for k in ('qw','qx','qy','qz'))
    normal=(2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x))
    return float(r['y'])+min(sum(a*b for a,b in zip(normal,c)) for c in corners)
def residual(a,b):
    return max(abs(float(a[k])-(float(b[k])-(5 if k=="x" else 0))) for k in vectors)
rows={}
for case in cases:
    stock=read(out/f'{case}-stock'/'substeps.csv')
    stock_pre=next(r for r in stock if (r['tick'],r['sub'],r['phase'])==('154','0','before'))
    for v in variants:
        d=out/f'{case}-{v}'
        s=read(d/'substeps.csv')
        pre=next(r for r in s if (r['tick'],r['sub'],r['phase'])==('154','0','before'))
        assert pre==stock_pre
        placed=[r for r in s if r['tick']=='154' and r['phase']=='placed']
        assert len(placed)==4
        f=read(d/'frames.csv')
        frame=next(r for r in f if r['tick']=='154')
        assert abs(independent_floor(placed[-1])-float(frame['corner_floor']))<1e-13
        j={r['feature']:float(r['normal_impulse']) for r in read(d/'contacts.csv')
            if (r['tick'],r['sub'],r['phase'])==('154','0','solved')}
        q={'intrastep_worst_mm':1000*min(map(independent_floor,placed)),
           'first_substep_mm':1000*independent_floor(placed[0]),
           'end_tick_mm':1000*float(frame['corner_floor']),
           'full_run_worst_mm':1000*min(float(r['corner_floor']) for r in f),
           'first_sleep_tick':next((int(r['tick']) for r in f if r['sleeping']=='1'),None),
           'normal_load':{str(int(k)%(1<<63)):v for k,v in j.items()}}
        rows[case,v]=(q,placed[0])
best={}
for option in variants:
    r={case:rows[case,option][0] for case in cases}
    r['pivot_max_translation_residual']=max(residual(rows['origin',option][1],rows[c,option][1]) for c in cases[1:])
    best[option]=r
print(json.dumps(best,indent=2))
