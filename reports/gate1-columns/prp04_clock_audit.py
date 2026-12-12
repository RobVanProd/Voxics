"""Audit every caller clock including spikes; verify the interleave and raw per-run summaries."""
from argparse import ArgumentParser
import csv,json,math
from pathlib import Path
from statistics import fmean,median
from prp04_clocks import FIELDS,COUNT,stats
from fixed_runs import require,sha

def audit(root):
    folder=root/'clock'
    d=json.loads((folder/'clocks.json').read_bytes())
    m=d['pairs']
    require(len(m)==8 and d['crowded_ticks']==[36,65]and d['timing_threshold_ms']==4.5,'panel')
    modes=['rub','cov']
    whole={arm:[]for arm in modes}
    mixes={arm:[]for arm in modes}
    busy={arm:[]for arm in modes}
    costs={arm:[]for arm in modes}
    source={}
    last=''
    for pair in range(1,9):
        obj=m[str(pair)]
        order=modes if pair%2 else modes[::-1]
        path=folder/f'pair{pair}.csv'
        require(obj['order']==order and sha(path)==obj['raw'],'raw or order')
        rows=list(csv.DictReader(path.open()))
        require(len(rows)==720,'row count')
        for i,arm in enumerate(order):
            rec=obj[arm]
            require(rec['utc']>=last,'non-monotone start time')
            last=rec['utc']
            token=rec['label']
            local=folder/(token+'.csv')
            meta=json.loads((folder/(token+'.manifest.json')).read_bytes())
            require(meta['start_utc']==rec['utc']and meta['threads_including_caller']==8 and
                    meta['binary_sha256']==source.setdefault('binary',meta['binary_sha256'])and
                    meta['source_commit']==source.setdefault('git',meta['source_commit'])
                    and meta['build_flags']==source.setdefault('flags',meta['build_flags']),'process identity')
            require(sha(local)==rec['inputs']['.csv'],'raw source mismatch')
            json_file=folder/(token+'.json')
            check=json.loads(json_file.read_bytes())
            require(sha(json_file)==rec['inputs']['.json'] and
                    rec['peak_memory']==check['peak_engine_memory_bytes'] and
                    rec['peak_rss_bytes']==check['peak_process_rss_bytes'] and
                    rec['peak_rss_bytes']>0,'memory')
            raw=list(csv.DictReader(local.open()))
            data=rows[i*360:(i+1)*360]
            for t,x in enumerate(data,1):
                require(x['mode']==arm and int(x['tick'])==t and
                        all(raw[t-1][k]==x[k]for k in (*FIELDS,*COUNT,'tick')),'raw sample')
                require(float(x['step_return_ms'])>=float(x['physics_ms']),'caller underflow')
            for scope,selected in [('all',data),('crowded',data[35:65])]:
                for field in FIELDS:
                    require(stats([float(x[field])for x in selected])==rec[scope][field],'incorrect '+field)
            require(rec['exit']==int(rec['all']['physics_ms']['misses']>0),'inconsistent timing exit')
            require(rec['tick34']=={k:float(data[33][k])for k in FIELDS},'tick 34')
            whole[arm].extend(data)
            busy[arm].extend(data[35:65])
            mixes[arm].append(data[33])
            costs[arm].append(rec['cpu_s'])
    out={'processes':16,'source':source,'windows':{'all':[1,360],'crowded':[36,65],'tick34':[34,34]},
         'quantile':'nearest rank; median is midpoint','units':'ms unless count or explicitly noted'}
    for arm in modes:
        o=dict(child_cpu_s=sum(costs[arm]),peak_rss_bytes=max(obj[arm]['peak_rss_bytes']for obj in m.values()))
        for scope,src in [('all',whole),('crowded',busy),('tick34',mixes)]:
            rows=src[arm]
            o[scope]={k:stats([float(x[k])for x in rows])for k in FIELDS}
            o[scope]['work']={k:dict(median=median(int(x[k])for x in rows),
                                 maximum=max(int(x[k])for x in rows),
                                 total=sum(int(x[k])for x in rows)if k not in ('active','sleeping','memory_bytes')else None)
                              for k in COUNT}
        out[arm]=o
    def delta(xs):
        return dict(values_ms=xs,negative=sum(x<0 for x in xs),median_ms=median(xs),
                    mean_ms=fmean(xs),first_order_median_ms=median(xs[::2]),reverse_order_median_ms=median(xs[1::2]))
    out['paired_c_minus_a']={}
    for k in FIELDS:
        t=[m[str(i)]for i in range(1,9)]
        out['paired_c_minus_a'][k]=dict(tick34=delta([x['cov']['tick34'][k]-x['rub']['tick34'][k]for x in t]),
            crowded=delta([x['cov']['crowded'][k]['mean']-x['rub']['crowded'][k]['mean']for x in t]))
    return out
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    d=p.parse_args().folder.resolve()
    print(json.dumps(audit(d),sort_keys=True,indent=2,allow_nan=False))
