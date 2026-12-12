"""C01 first receipt; no regrading. First observed four-worker passes only."""
from argparse import ArgumentParser
from pathlib import Path
import csv
import json
from fixed_runs import ROOT,sha,require
from prp04_origin_report import one,body
from prp04_controls import read

def summarize(d):
    result={'runs':{},'observers':{}}
    for name in ('nine','transfer'):
        a=read(ROOT/'reports/prp03/physics'/('a-'+name+'.json'))
        r=read(d/('c01-first-'+name+'.json'))
        require(r['flags']==dict(awake=False,mode='cov',workers=[4]) and
                set(a['cases'])==set(r['cases']),'layout mismatch')
        for k,c in r['cases'].items():
            base=a['cases'][k]
            require(base['seed']==c['seed'],'seed')
            data={arm:dict(passed=all(record['checks'].values()),checks=record['checks'],
                           sat_mm=record['peaks']['sat'][0]*1000,sleep=record['sleep'])
                  for arm,record in [('a',base),('c',c)]}
            data['first_event']=c['first_event']
            result['runs'][k]=data
    for arm in ('a','c'):
        result[arm]=dict(passed=sum(x[arm]['passed']for x in result['runs'].values()),
                         all_geometry=sum(all(x[arm]['checks'][key]for key in ('sat','anchor','floor'))
                                          for x in result['runs'].values()))
    for k in ('h2','h3','h6','h7','i5'):
        r,_,_,events,active,quiet,meta=one(d,k,'cov')
        with (d/(r['label']+'.csv')).open() as f:rows=list(csv.DictReader(f))
        result['observers'][k]=dict(source=meta,events=events,at_300=active[300],at_360=active[360],
                bodies={b:body(quiet,b)for b in active[300]},
                selected={t:dict(mm=float(rows[t-1]['oracle_max_overlap_m'])*1000,
                                 pair=[int(rows[t-1]['oracle_body_'+q])for q in 'ab'])
                          for t in (31,34,36,37)})
    return result

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    a=p.parse_args()
    print(json.dumps(summarize(a.folder.resolve()),sort_keys=True,indent=2,allow_nan=False))
