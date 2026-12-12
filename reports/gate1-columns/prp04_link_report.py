"""Audit body propagation and late motion. A path is not unique causal attribution."""
from argparse import ArgumentParser
from pathlib import Path
from collections import defaultdict
import math,csv,json
from fixed_runs import require,sha
from prp04_live import collect

def read(d,k,mode):
    r,history=collect(d,k,4,mode,False,True,run=False)
    path=d/'link'/(r['label']+'.csv')
    meta=json.loads(path.with_suffix('.json').read_bytes())
    require(meta['file']==sha(path)and meta['binary']==sha(d/'link'/'observe') and
            meta['states']==r['states'],'unbound observer')
    seen=[]
    edge,pose,energy=defaultdict(dict),defaultdict(dict),{}
    with path.open()as f:
        for row in csv.reader(f):
            kind=row[0]
            if kind=='I':seen.append(row[1]);continue
            if kind=='H':seen.append(row[2]);continue
            if kind=='R':continue
            t,s=map(int,row[1:3])
            if kind=='D':
                b=int(row[3])
                require(b not in pose[t,s],'duplicate body')
                pose[t,s][b]=int(row[4])
            elif kind=='X':
                pair=tuple(map(int,row[3:5]))
                n,pos=map(int,row[5:7])
                j,f=map(float,row[7:])
                require(pair not in edge[t,s] and 0<=pos<=n and j>=0 and 0<=f<=.7*j+1.e-7,'invalid contact')
                edge[t,s][pair]=(n,pos,j,f)
            elif kind=='E':
                key=t,s,row[3]
                require(key not in energy,'duplicate stage')
                energy[key]=tuple(map(float,row[4:]))
            else:raise ValueError(kind)
    require(seen==history,'gate identity')
    return meta,pose,edge,energy

def accounting(d,k):
    left=read(d,k,'rub')
    right=read(d,k,'cov')
    require(not left[1] and not right[1],'unexpected propagation')
    def stats(stream):
        meta,_,edges,energy=stream
        logs=[]
        start=energy[301,0,'B']
        last=start
        work={q:[]for q in 'GVIPA'}
        for t in range(301,361):
            for s in range(4):
                require(last==energy[t,s,'B'],'unaccounted change')
                for label in 'GVIP':
                    now=energy[t,s,label]
                    work[label].append(math.fsum(a-b for a,b in zip(now,last)))
                    last=now
            now=energy[t,4,'A']
            work['A'].append(math.fsum(a-b for a,b in zip(now,last)))
            last=now
        require(len(energy)==1260,'missing stage')
        delta=[x-y for x,y in zip(last,start)]
        budget={phase:math.fsum(w)for phase,w in work.items()}
        residual=math.fsum([*delta,*[-v for v in budget.values()]])
        require(abs(residual)<1.e-8,'work sum')
        cross=[x for entry in edges.values()for x in entry.values()]
        return dict(start_kinetic_potential_J=start,end_kinetic_potential_J=last,
                    delta_kinetic_potential_J=delta,change_J=sum(delta),budget_J=budget,closure_J=residual,
                    outside_dynamic_rows=sum(x[0]for x in cross),outside_dynamic_positive=sum(x[1]for x in cross),
                    outside_dynamic_normal_Ns=math.fsum(x[2]for x in cross))
    same=left[3]==right[3] and left[2]==right[2]
    return dict(a=left[0],c=right[0],all_energy_and_crossing_records_identical=same,
                a_work=stats(left),c_work=stats(right))

def propagation(d):
    left=read(d,'i5','rub')
    right=read(d,'i5','cov')
    require(not left[3] and not right[3],'unexpected stage')
    times=[(t,s)for t in range(33,59)for s in range(4)]
    require(list(left[1])==list(right[1])==times,'coverage')
    last=set()
    ledger=[]
    first={}
    for z in times:
        a,c=left[1][z],right[1][z]
        require(set(a)==set(c)==set(range(1,217)),'body population')
        diff={b for b in a if a[b]!=c[b]}
        new=sorted(diff-first.keys())
        old,left_edges=last,left[2].get(z,{})
        right_edges=right[2].get(z,{})
        all_pairs=left_edges.keys()|right_edges.keys()
        via=[]
        for b in new:
            local=[pair for pair in sorted(all_pairs) if b in pair and any(y in old for y in pair)]
            for pair in local:
                via.append(dict(body=b,pair=pair,a=left_edges.get(pair),c=right_edges.get(pair)))
            first[b]=z
        if new:
            ledger.append(dict(frame=z,new=new,direct_neighbors=via))
        last=diff
    when=first[213]
    require(when[0]==58,'onset mismatch')
    def neighbors(obs):
        return [[*pair,*data] for pair,data in obs[2][when].items()if 213 in pair]
    return dict(a=left[0],c=right[0],changed_through_58=len(first),episodes=ledger,
                first213=when,contacts_a=neighbors(left),contacts_c=neighbors(right))

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    a=p.parse_args()
    d=a.folder.resolve()
    print(json.dumps(dict(i5=propagation(d),h6=accounting(d,'h6'),h7=accounting(d,'h7')),
                     indent=2,sort_keys=True,allow_nan=False))
