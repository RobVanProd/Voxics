#!/usr/bin/env python3
"""Offline C13 receipt check. No simulator, selected-seed access or external packages."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import json,sys

def require(ok,reason):
    if not ok:raise RuntimeError(reason)

def verdict(path):
    old=path/'c5-compare.json'
    data=json.loads((path/'c13-report.json').read_bytes())
    compile_record=json.loads((path/'c13-compile.json').read_bytes())
    require(compile_record['binary']==data['binary'],'binary')
    require(sha256(old.read_bytes()).hexdigest()==data['predecessor_sha']==
            'f9fbb708678c00690e0a325ba7e5dc118cee9fc8fbf672ea40017f2744db17c3','C5')
    fixed=json.loads(old.read_bytes())['runs']
    active={(x['case'],x['tick']):x for x in data['runs']}
    nulls={(k,t):(s,a,b) for k,t,s,a,b in data['nulls']}
    require(len(active)==26 and len(nulls)==31 and not set(active).intersection(nulls) and
            set(active).union(nulls)=={(x['case'],x['tick'])for x in fixed},'partition')
    matrix=Counter()
    support=Counter()
    onset=Counter()
    violations=[]
    rescued=[]
    unequal=0
    cpu=0
    components=[]
    for z in fixed:
        case,t=z['case'],z['tick']
        a,c=z['arms'][0],z['arms'][2]
        if (case,t) in nulls:
            require(not c[7] and not c[8] and a==c and
                    nulls[case,t]==(z['start_m'],a[0],a[2]),'null')
            if a[0]>.025:require(z['start_m']>.025,'missed null')
            continue
        r=active[case,t]
        cpu+=r['cpu_s']
        require(r['last']==z['last'] and r['start_m']==z['start_m'] and
                r['arms'][:2]==[a,c],'reference')
        require(all(len(v)==4 for v in r['hashes'].values()) and
                r['hashes']['1']==r['hashes']['3'],'restore')
        b=r['arms'][2]
        require(b[6]==len(set(r['changed_ids'])),'body count')
        if a[0]>.025 and b[0]<=.025:rescued.append([case,t,a[0],b[0]])
        if b[0]>.025 or (a[0]<=.025 and b[6]):violations.append(f'{case}:{t}')
        if a[0]<=.025:unequal+=b[6]
        grants=[]
        for g in r['groups']:
            first=next((i for i,u in enumerate(g['pred_m'],1) if u>.025),0)
            require(g['risk']==bool(first),'admission')
            if first:grants.extend([[g['step'],*edge] for edge in g['requested']])
            actual=g['oracle_m'][0]>.025
            matrix['flag' if first else 'decline','cross' if actual else 'safe']+=1
            support.update(g['support'].values())
            onset[first]+=1
            components.append((max(g['pred_m']),actual,case,t,g['requested'],g['oracle_m'][0]))
        require(sorted(b[7])==sorted(grants),'grant trace')
    require(data['failures']==violations and data['all_fresh']==(not violations),'verdict')
    low=min(g for g in components if g[1])
    high=max(g for g in components if not g[1])
    return dict(rescued=rescued,violations=violations,changed_on_sound_starts=unequal,
                group_matrix={a+'_'+b:v for (a,b),v in matrix.items()},footprint=support,
                first_exceeds_h=onset,min_crossing_score=low,max_safe_score=high,
                scalar_high_cutoff_separates=high[0]<low[0],cpu_s=cpu,
                prior_failure=[(k,t,s,a) for (k,t),(s,a,b) in nulls.items() if a>.025],
                pass_screen=data['all_fresh'])

if __name__=='__main__':
    location=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'prp04'/'coverage'
    print(json.dumps(verdict(location),sort_keys=True,indent=2,allow_nan=False))
