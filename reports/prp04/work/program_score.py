#!/usr/bin/env python3
"""Pack and independently re-read every detached W3 timing row and frozen threshold."""
from program_clock import *
from receiver_score import CLOCKS
from clocks import read


def pack(dst,out,freeze):
    out=out.resolve()
    require(len(list(out.glob('*.log')))==len(ORDER)*2,'unexpected samples')
    table=dict(order=ORDER,receipt=sha(freeze),locks=load(out/'locks.json'),runs={},
               baseline=sha(DIR/'receiver-work.csv'))
    with (dst/'program-time.csv').open('x') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['id','tick',*CLOCKS])
        alternate=None
        for i,order in enumerate(ORDER):
            for arm in order:
                key=f'{i}{arm}'
                p=out/(key+'.log')
                run=load(out/(key+'.json'))
                table['runs'][key]=run
                full,ns=normalize(p)
                require(sha(p)==run['log']==sha_bytes(records(full,ns)),'modified clock')
                if arm=='A':
                    require(full==normalize_from_reference(),'changed A2')
                else:
                    require(alternate is None or full==alternate,'changed X')
                    alternate=full
                for j,(a,b) in enumerate(ns,1):w.writerow([key,j,a,b])
    header=next(csv.reader((DIR/'receiver-work.csv').read_text().splitlines()[:1]))
    with (dst/'program-work.csv').open('x') as f:
        w=csv.writer(f,lineterminator='\n');w.writerow(header)
        for r in alternate:w.writerow(['X',*r[1:]])
    table['time']=sha(dst/'program-time.csv')
    table['work']=sha(dst/'program-work.csv')
    with (dst/'program-runs.json').open('x') as f:json.dump(table,f,sort_keys=True,indent=2);f.write('\n')


def decode(dst,freeze):
    r=load(dst/'program-runs.json')
    h=load(freeze)
    require(r['receipt']==sha(freeze) and r['time']==sha(dst/'program-time.csv') and
            r['work']==sha(dst/'program-work.csv') and r['baseline']==sha(DIR/'receiver-work.csv'),
            'changed archive')
    require(r['order']==h['orders']==list(ORDER) and len(r['locks'])==len(ORDER)
            and len(r['runs'])==len(ORDER)*2 and h['spec']==sha(SPEC)
            and h['recipes']=={k:sha(DIR/k) for k in RECIPES},'wrong experiment')
    with (dst/'program-work.csv').open() as f:
        work={'A':normalize_from_reference(),'X':[['F',*row[1:]] for row in csv.reader(f) if row[0]=='X']}
    check_table(work['X'],work['A'])
    for w,s in WINDOWS.items():
        for k,j in [('queries',8),('scalar',9),('full',10),('searches',11),('projection',12)]:
            require(sum(int(r[j]) for r in work['X'][s])==h['proof']['charged'][w][k],'changed cost')
    series={k:[] for k in r['runs']}
    for row in read(dst/'program-time.csv'):
        arr=series[row['id']]
        require(len(arr)+1==int(row['tick']),'tick sequence')
        pair=tuple(int(row[k]) for k in CLOCKS)
        require(min(pair)>=0,'negative span')
        arr.append(pair)
    times={k:[] for k in 'AX'}
    prior=h['utc']
    for i,order in enumerate(ORDER):
        lock=r['locks'][i]
        require(lock['order']==order and prior<=lock['request']<=lock['begin'],'bad block order')
        prior=lock['begin']
        for k in order:
            z=f'{i}{k}'
            p=r['runs'][z]
            require(len(series[z])==360 and sha_bytes(records(work[k],series[z]))==p['log'],'output digest')
            require(p['code']==0 and prior<=p['start']<=p['end']<=lock['end'],'child failed')
            require(p['image']==(h['base']['image'] if k=='A' else h['proof']['build']['X']['image']) and
                    p['counts']==(None if k=='A' else h['proof']['runs']['X-raw']['capture']),
                    'image or memory drift')
            prior=p['end'];times[k].append(series[z])
        prior=lock['end']
    return r,times


def ratios(xs,ys):
    values=[x/y for x,y in zip(xs,ys,strict=True) if y]
    require(not values or len(values)==len(ORDER),'partial denominator')
    if not values:return None
    return dict(values=values,summary=stats(values),wins=sum(x<1 for x in values),
                wins55=sum(x<=.45 for x in values))


def analyze(r,times):
    result={}
    for j,label in enumerate(CLOCKS):
        detail={}
        for region,w in WINDOWS.items():
            z={k:[[pair[j] for pair in run[w]] for run in data] for k,data in times.items()}
            flat={k:[x for period in data for x in period] for k,data in z.items()}
            pooled={k:stats(v) for k,v in flat.items()}
            sums={k:[sum(seq) for seq in data] for k,data in z.items()}
            avg={k:stats([sum(seq)/len(seq) for seq in data]) for k,data in z.items()}
            worst={}
            for k,data in times.items():
                span,i,t=max((pair[j],i,h)for i,run in enumerate(data)
                              for h,pair in list(enumerate(run,1))[w])
                worst[k]=dict(ns=span,block=i,tick=t)
            detail[region]=dict(pooled=pooled,sums=sums,paired=ratios(sums['X'],sums['A']),
                                 average=avg,worst=worst)
        result[label]=detail
    c=result['dynamic_ns']['crowded']
    med=c['paired']['summary']['median']
    p99=c['pooled']['X']['p99']/c['pooled']['A']['p99']
    result['screen']=dict(crowded_ratio=med,tail_ratio=p99,within_both=med<=.45 and p99<=.45)
    result['process']={k:dict(rss_kib=stats([r['runs'][str(i)+k]['peak_kib'] for i in range(len(ORDER))]),
                              wall_s=sum(r['runs'][str(i)+k]['wall'] for i in range(len(ORDER))),
                              cpu_s=sum(r['runs'][str(i)+k]['cpu'] for i in range(len(ORDER))))
                       for k in 'AX'}
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--raw',type=Path)
    parser.add_argument('--dst',type=Path,default=DIR)
    parser.add_argument('--receipt',type=Path,default=DIR/'program-ready.json')
    a=parser.parse_args()
    if a.raw:pack(a.dst,a.raw,a.receipt)
    result=analyze(*decode(a.dst,a.receipt))
    target=a.dst/'program-score.json'
    if a.raw:
        with target.open('x') as f:json.dump(result,f,sort_keys=True,indent=2);f.write('\n')
    require(result==load(target),'scores changed')
    print('All program timing streams verified:',result['screen'])
