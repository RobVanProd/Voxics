"""Ordinary and no-sleep: compare recorded diagnostics, never substitute one trajectory for another."""
import csv,json,sys
from pathlib import Path
from prp04_live import CASES,collect
from fixed_runs import require

COLUMNS=('max_linear_m_s','max_angular_rad_s','oracle_max_overlap_m','max_penetration_m',
         'floor_intrusion_m','dynamic_impulse_pairs','sdf_queries','total_contact_rows')


def trace(d,mode,key,awake):
    r,h=collect(d,key,4,mode,awake,True,run=False)
    f=d/(r['label']+'.csv')
    with f.open()as fp:
        xs=list(csv.DictReader(fp))
    require(len(xs)==360 and [row['state_hash']for row in xs]==h[1:],'trajectory')
    def peak(col):
        y=max(xs[300:],key=lambda x:float(x[col]))
        return float(y[col]),int(y['tick'])
    late={col:peak(col)for col in COLUMNS[:5]}
    require(late['max_linear_m_s']==r['residual_301_360']['max_linear_m_s']
            and late['max_angular_rad_s']==r['residual_301_360']['max_angular_rad_s'],'late speeds')
    first=next((i for i,x in enumerate(xs,1)if int(x['sleeping'])>0),None)
    require((first is None)==awake,'unexpected sleep mode')
    return xs,dict(late_peaks=late,csv=r['cost']['hashes']['.csv'],states=r['states'],
                   at360={col:float(xs[-1][col])for col in COLUMNS[:5]},first_sleeping_body=first)


def compare(d,mode,key):
    x,a=trace(d,mode,key,False)
    y,b=trace(d,mode,key,True)
    diff={c:next((i for i,(l,r)in enumerate(zip(x,y),1)if l[c]!=r[c]),None)for c in COLUMNS}
    return dict(ordinary=a,no_sleep=b,first_printed_difference=diff)


if __name__=='__main__':
    folder=Path(sys.argv[1]).resolve()
    print(json.dumps({m:{k:compare(folder,m,k)for k in CASES}for m in ('rub','cov')},
                     separators=(',',':'),sort_keys=True,allow_nan=False))
