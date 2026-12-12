"""C01 coverage ablation only. Eight interleaved same-binary A/C pairs;
run after correctness, without diagnostic copies, in an isolated clock slot."""
from argparse import ArgumentParser
import csv
import json
import math
from pathlib import Path
from statistics import fmean,median
from prp04_live import collect
from prp04_effect import rows
from fixed_runs import require,sha
from live_gate import physical_records
FIELDS=('step_return_ms','physics_ms','solver_ms','narrowphase_ms','broadphase_ms')
COUNT=('active','sleeping','narrowphase_pair_calls','sdf_queries','total_contact_rows','memory_bytes')

def stats(xs):
    s=sorted(xs)
    require(len(s) and all(math.isfinite(x) and x>=0 for x in xs),'missing clock')
    return dict(n=len(xs),mean=fmean(xs),median=median(xs),p95=s[math.ceil(.95*len(s))-1],
                p99=s[math.ceil(.99*len(s))-1],maximum=s[-1],misses=sum(x>=4.5 for x in xs))

def trial(d,out,i,mode,run):
    trial0,h=collect(d,'mandatory',8,mode,False,True,run=False)
    r,g=collect(out,'mandatory',8,mode,False,True,run=run,tag='clock'+str(i))
    data=rows(out,r)
    require(h==g and physical_records(rows(d,trial0))==physical_records(data),'trajectory changed during timing')
    for k in ('source','tree','binary'):require(r['cost'][k]==trial0['cost'][k],k)
    phases={name:dict()for name in ('all','crowded')}
    raw=[]
    for t,row in enumerate(data,1):
        require(int(row['tick'])==t,'clock order')
        raw.append([mode,t,*[row[k]for k in (*FIELDS,*COUNT)]])
        require(float(row['step_return_ms'])>=float(row['physics_ms']),'caller clock')
    for k in FIELDS:
        xs=[float(row[k])for row in data]
        phases['all'][k]=stats(xs)
        phases['crowded'][k]=stats(xs[35:65])
    native=json.loads((out/(r['label']+'.json')).read_bytes())
    return dict(peak_rss_bytes=native['peak_process_rss_bytes'],label=r['label'],states=r["states"],utc=r["utc"],cpu_s=r['cost']['cpu_s'],
                exit=r['real_gate_exit'],inputs=r['cost']['hashes'],all=phases['all'],
                crowded=phases['crowded'],peak_memory=max(int(x['memory_bytes'])for x in data),
                tick34={k:float(data[33][k])for k in FIELDS},
                max_caller_tick=max(range(1,361),key=lambda t:float(data[t-1]['step_return_ms']))),raw

def panel(d,run):
    out=d/'clock'
    pairrecords={}
    for i in range(1,9):
        order=['rub','cov'] if i%2 else ['cov','rub']
        record={'order':order}
        raw=[]
        for k in order:
            rec,xs=trial(d,out,i,k,run)
            record[k]=rec
            raw.extend(xs)
            print(i,k,rec['utc'],rec['tick34']['step_return_ms'],flush=True)
        if not run:
            path=out/f'pair{i}.csv'
            with path.open('w')as fd:
                writer=csv.writer(fd,lineterminator='\n')
                writer.writerow(('mode','tick',*FIELDS,*COUNT))
                writer.writerows(raw)
            record['raw']=sha(path)
        pairrecords[i]=record
    if not run:
        result={'pairs':pairrecords,'units':'milliseconds','crowded_ticks':[36,65],
                'timing_threshold_ms':4.5,'misses_note':'4.5 ms bound is on the complete tick, not each phase.'}
        (out/'clocks.json').write_text(json.dumps(result,sort_keys=True,separators=(',',':'),allow_nan=False)+'\n')

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--run",action='store_true')
    args=p.parse_args()
    panel(args.folder.resolve(),args.run)
