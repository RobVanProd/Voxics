#!/usr/bin/env python3
"""Reconcile passive decisions, actual avoided work and shuffled query timings."""
import argparse
from pathlib import Path
import json
from clocks import require,load,read,sha,encode
from lattice_clock import ARMS,normalize,analyze

MODES=('base','screen','witness','rankproof','compact','zero','rank','lower')


def verify(build,checks,trials,dest):
    q={k:normalize(build/k/'raw.log')[0] for k in MODES}
    p=read(build/'screen/screen.csv')
    a=read(build/'witness/screen.csv')
    b=read(build/'rankproof/screen.csv')
    rows=[]
    for i,(s,w,g) in enumerate(zip(p,a,b,strict=True)):
        m={k:row[i] for k,row in q.items()}
        ref=m['base']
        require(ref==m['rankproof']==m['screen']==m['witness'],'oracle changed observed work')
        require(g['tick']==s['tick']==w['tick']==ref[1] and g['patches']==s['patches']==w['patches']==ref[11],'bad patch counts')
        for k,t in m.items():
            require(t[:8]==ref[:8] and t[11:]==ref[11:] and int(t[8])==int(t[9])+int(t[10]),
                    'unexpected change '+k)
        for k,item in [('compact',s),('lower',w)]:
            expected=4*int(item['decisions'])+2*int(item['stopped'])
            require(int(ref[8])-int(m[k][8])==expected and int(ref[10])-int(m[k][10])==int(item['stopped']),
                    'passive count prediction off '+k)
        require(int(ref[8])-int(m['rank'][8])==4*int(g['decisions']) and not int(g['stopped']),'rank prediction off')
        r=dict(s)
        r.update(bounded=w['decisions'],clamped=w['stopped'],rank_wins=g['decisions'])
        for k in ('base','compact','zero','rank','lower'):
            r[k+'_scalar']=m[k][9]
            r[k+'_full']=m[k][10]
        rows.append(r)
    check=load(checks/'checks.json')
    require(set(check['modes'])=={'lower','rank'} and all(set(arm)=={'contacts','suppressed'} for arm in check['modes'].values()),'holdout modes')
    analyze(build,trials,dest)
    data=load(dest/'lattice-timing.json')
    builds={k:load(build/k/'reason.json') for k in q}
    for arm,key in ARMS.items():
        require(builds[key]==data['builds'][arm],'unmatched build')
    for k,b in builds.items():
        require(b['binary']==sha(build/k/'bench') and b['mode']==k and
                all(sha(build/k/name)==v for name,v in b['inputs'].items()),'changed binary/source')
    target=dest/'lattice-decisions.csv'
    target.write_bytes(encode(rows,list(rows[0])))
    result=dict(decisions=sha(target),holdout=check,builds={k:b for k,b in builds.items() if k not in ARMS.values()})
    (dest/'lattice-census.json').write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('build','checks','trials','dest'):p.add_argument(key,type=Path)
    a=p.parse_args()
    verify(a.build,a.checks,a.trials,a.dest)
