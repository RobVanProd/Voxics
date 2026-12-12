#!/usr/bin/env python3
"""Condense W1 clocks, verify each original stdout from common work and both time series."""
from receiver_clock import *
import csv
from statistics import median
from math import ceil

COMPARISONS=('BA','CB','DC','CA','DA')
FORMS=['A','D'] # A/B/C: same physical and work counters; D: charged retries


def base(arm):
    return 'D' if arm=='D' else 'A'


def archive(build,out,where):
    rows={k:normalize(build/k/'bench-raw.log')[0] for k in FORMS}
    with (where/'receiver-work.csv').open('x') as g:
        w=csv.writer(g,lineterminator='\n')
        w.writerow(['form','tick','sdf','planes','raw_sdf','raw_planes','kept','duplicates',
                    'queries','scalar','full','patches']+['projection_probes','projection_faces','projection_pruned_planes','projection_pruned_rows','patch_limits','boundary_normals','analytic','analytic_refresh'])
        for key,r in rows.items():
            for x in r:w.writerow([key,*x[1:]])
    logs=sorted(out.glob('*-*.json'))
    require(len(logs)==len(ORDERS)*4,'extra clocks')
    rr=dict(specification=sha(where/'receiver-ready.json'),lock=LOCK.name,
            blocks=[load(out/(str(i)+'.json')) for i in range(len(ORDERS))],children={})
    with (where/'receiver-time.csv').open('x') as g:
        w=csv.writer(g,lineterminator='\n')
        w.writerow(['id','tick',*CLOCKS])
        for i,order in enumerate(ORDERS):
            for k in order:
                key=f'{i}-{k}'
                r=load(out/(key+'.json'))
                p=out/(key+'.log')
                observed,ns=normalize(p)
                require(sha(p)==r['log'] and observed==rows[base(k)],'changed output')
                for j,row in enumerate(ns,1):w.writerow([key,j,*row])
                rr['children'][key]=r
    rr.update(timing=sha(where/'receiver-time.csv'),work=sha(where/'receiver-work.csv'))
    with (where/'receiver-runs.json').open('x') as g:json.dump(rr,g,indent=2,sort_keys=True);g.write('\n')


def validated(where):
    r=load(where/'receiver-runs.json')
    h=load(where/'receiver-ready.json')
    require(sha(where/'receiver-ready.json')==r['specification'] and h['orders']==list(ORDERS) and
            sha(where/'receiver-time.csv')==r['timing'] and sha(where/'receiver-work.csv')==r['work'],'changed source')
    common={k:[] for k in FORMS}
    raw={k:[] for k in r['children']}
    with (where/'receiver-work.csv').open() as f:
        for k,*fields in list(csv.reader(f))[1:]:
            require(int(fields[0])==len(common[k])+1,'counter order')
            common[k].append(['F',*fields])
    with (where/'receiver-time.csv').open() as f:
        for k,t,a,b in list(csv.reader(f))[1:]:
            require(int(t)==len(raw[k])+1 and min(int(a),int(b))>=0,'clock order')
            raw[k].append((int(a),int(b)))
    require(len(raw)==len(ORDERS)*4 and len(r['blocks'])==len(ORDERS),'unpaired blocks')
    blocks=[]
    for i,order in enumerate(ORDERS):
        block=r['blocks'][i]
        prev=block['acquired']
        require(block['order']==order and block['request']<=prev,'lock order')
        arm_rows={}
        for k in order:
            tag=f'{i}-{k}'
            child=r['children'][tag]
            require(prev<=child['start']<=child['end']<=block['end'] and
                    child['image']==h['arms'][k]['exact']['build']['image'] and child['arm']==k and
                    child['block']==i and len(raw[tag])==360 and
                    sha_bytes(records(common[base(k)],raw[tag]))==child['log'],'invalid process '+tag)
            arm_rows[k]=raw[tag]
            prev=child['end']
        blocks.append(arm_rows)
    return blocks


def stats(xs):
    s=sorted(xs)
    return dict(min=s[0],median=median(xs),p95=s[ceil(.95*len(s))-1],p99=s[ceil(.99*len(s))-1],max=s[-1])


def score(blocks):
    result={}
    for c,key in enumerate(CLOCKS):
        data={}
        for region,w in WINDOWS.items():
            series={k:[[pair[c] for pair in b[k][w]] for b in blocks] for k in ARMS}
            sums={k:list(map(sum,r)) for k,r in series.items()}
            avgs={k:[sum(row)/len(row) for row in rows] for k,rows in series.items()}
            flat={k:[v for row in rows for v in row] for k,rows in series.items()}
            ab={}
            for h,l in COMPARISONS:
                ratios=[a/b for a,b in zip(sums[h],sums[l],strict=True) if b]
                if ratios:
                    require(len(ratios)==len(blocks),'mixed denominator')
                    ab[h+l]=dict(ratios=ratios,summary=stats(ratios),wins=sum(z<1 for z in ratios))
            data[region]=dict(run_sums=sums,run_mean={k:stats(xs) for k,xs in avgs.items()},
                              pooled={k:stats(xs) for k,xs in flat.items()},pairs=ab)
        result[key]=data
    s=result['dynamic_ns']
    decision={}
    for k in 'BCD':
        wins=sum(x<=.75 and y<=.75 for x,y in zip(s['crowded']['pairs'][k+'A']['ratios'],
                                                  s['full']['pairs'][k+'A']['ratios'],strict=True))
        peak=s['tick34']['pairs'][k+'A']['summary']['median']
        decision[k]=dict(joint_25=wins,tick34_median_ratio=peak,continue_staged=wins>=6 and peak<=1)
    result['screens']=decision
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode',choices=['archive','verify'])
    parser.add_argument('--build',type=Path)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    if args.mode=='archive':archive(args.build,args.output,DIR)
    res=score(validated(DIR))
    dst=DIR/'receiver-score.json'
    if args.mode=='archive':
        with dst.open('x') as g:json.dump(res,g,indent=2,sort_keys=True);g.write('\n')
    require(load(dst)==res,'changed decisions')
    print('Validated',len(ORDERS)*4,'complete detached replays.',res['screens'])
