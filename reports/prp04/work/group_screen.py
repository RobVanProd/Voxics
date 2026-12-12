#!/usr/bin/env python3
"""Potential savings on the exact A2 tape; time is serial diagnostic elapsed, not live latency."""
from collections import Counter,defaultdict
from statistics import median
from observe import DIR,REF,PINS,sha,read,load,require,json,Path,sys
from clocks import WINDOWS


def one(data):
    rows=defaultdict(Counter)
    for d in data:
        for k,v in d.items():
            rows[k].update(v)
    def total(*parts,key='ns'):
        return sum(rows[k][key] for k in parts)
    pairs=rows['pair']['ns']
    def share(*parts,key='ns'):
        return total(*parts,key=key)/pairs
    # Each composition below consists of disjoint stages. For the group ceiling
    # use independent pair/direction/packet screens, not their sum as a speedup.
    screen={}
    for kind,parts in {'pair':('pair',),'dir':('dir',),'packet':('sample_packet','patch_packet')}.items():
        for mode in ('empty','inert'):
            screen[kind+'_'+mode]=share(*parts,key=mode+'_ns')
    # A union bound deliberately counts nested spans more than once.
    for mode in ('empty','inert'):
        screen['union_upper_'+mode]=sum(screen[k+'_'+mode] for k in ('pair','dir','packet'))
    phase={k:share(k) for k in rows}
    phase['other']=1-sum(phase[k] for k in ('samples','patches','reduce'))
    phase['dispatch']=phase['samples']+phase['patches']-phase['sample_packet']-phase['patch_packet']
    require(min(phase.values())>=0,'scope totals')
    phase['all_packets']=share('sample_packet','patch_packet')
    phase['patch_and_reduce']=share('patches','reduce')
    phase['sample_and_reduce']=share('samples','reduce')
    total_ns={p:r['ns'] for p,r in rows.items()}
    counts={p:{k:n for k,n in r.items() if not k.endswith('ns')} for p,r in rows.items()}
    return dict(share=phase,screen=screen,serial_ms={k:n/1e6 for k,n in total_ns.items()}),counts


def process(folder):
    csv=folder/'profile.csv';meta=load(folder/'profile.json')
    require(meta['profile']==sha(csv) and meta['reference']==REF['binary_sha256'] and
            meta['tape']==PINS and len(meta['receipts'])==4 and
            all(r['binary']==meta['oracle']['binary'] and r['rows_verified']==360 and
                r['cpu']==meta['oracle']['cpu'] for r in meta['receipts']),'profile identity')
    lines=read(csv)
    require(len(lines)==4*360*9,'profile length')
    runs=[[{} for _ in range(360)] for _ in range(4)]
    for i,row in enumerate(lines):
        n,tick,part=int(row.pop('run')),int(row.pop('tick')),row.pop('part')
        require(n==i//(9*360) and tick==1+(i//9)%360 and part not in runs[n][tick-1],'record order')
        values={k:int(v) for k,v in row.items()}
        require(min(values.values())>=0 and values['calls']>=values['empty']>=values['inert'] and
                values['ns']>=values['empty_ns']>=values['inert_ns'] and
                values['emits']==values['positive']+values['negative'],'ordering')
        runs[n][tick-1][part]=values
    for n in range(4):
        for d,r in zip(runs[n],runs[0],strict=True):
            for part in d:
                require(all(v==r[part][k] for k,v in d[part].items() if not k.endswith('ns')),'unstable')
    result={}
    for name,s in WINDOWS.items():
        points=[one(run[s]) for run in runs]
        measured=[m for m,c in points]
        result[name]=dict(ordered=measured,counts=points[0][1],
                  median={k:{j:median(row[k][j] for row in measured) for j in v}
                          for k,v in measured[0].items()})
    return dict(scope='A2 profiling; serial elapsed fractions of dynamic calls; no live comparison.',
                receipt=sha(folder/'profile.json'),by_window=result)


if __name__=='__main__':
    print(json.dumps(process(Path(sys.argv[1]) if len(sys.argv)>1 else DIR),sort_keys=True,indent=2))
