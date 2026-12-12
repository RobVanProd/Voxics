"""Audit committed C01 summaries, not a substitute for rerunning simulation.
Python stdlib. Check roster, input identities, effect cross-references, numerical
scores and paired outcomes. Raw per-tick parity is checked by prp04_controls;
summary hashes alone cannot establish it."""
from hashlib import sha256
from copy import deepcopy
import json
from math import fsum,isfinite
from pathlib import Path
from re import fullmatch
import sys


def check(ok,msg):
    if not ok:raise ValueError(msg)


def roster():
    groups={'nine':{'mandatory':0x564f5849},'transfer':{},'fresh':{}}
    for group,letter,name in [('nine','i','02/R6F'),('transfer','h','03/Physics'),('fresh','c','04/Collision/Coverage')]:
        for n in range(8):
            key=f'Voxics/PRP-{name}/{n}'
            groups[group][letter+str(n)]=int.from_bytes(sha256(key.encode('ascii')).digest()[:4],'big')
    return groups


def digest(h):
    return bool(fullmatch('[0-9a-f]{64}',h))


def inspect(case,effect,awake,mode,cid,seed,manifests):
    ref=effect['c' if mode=='cov' else 'a']
    check(case['seed']==seed and digest(case['states']) and digest(case['observations']),'case '+cid)
    check(set(case['runs'])=={'1','2','4','8'},'workers '+cid)
    for field,key in [('states','states'),('sleep','sleeping'),('peaks','peaks'),
                      ('wakes','all_wakes'),('tail','residual_301_360')]:
        check(case[field]==ref[key],'effect '+cid+' '+key)
    peak=case['peaks']
    corners=case['corners']
    for q,key in [('sat','depth'),('floor','floor')]:
        check(abs(corners[key+'_m']-peak[q][0])<1.e-10 and corners[q+'_tick']==peak[q][1],
              'peak '+q+' '+cid)
    check(corners['sat_pair']==sorted(peak['pair'])and corners['axes']==15,'corner '+cid)
    residual=case['tail']
    check(set(residual)=={'max_angular_rad_s','max_linear_m_s'}and
          all(isfinite(x)and x>=0 and 301<=t<=360 for x,t in residual.values()),'tail '+cid)
    expected=dict(guard=True,interaction=True)
    for rule,q in [('anchor','solver'),('floor','floor'),('sat','sat')]:
        depth,tick=peak[q]
        check(0<=depth and 1<=tick<=360,'depth '+cid)
        expected[rule]=depth<=.025
    if awake:
        check(case['sleep']==[-1,0,0],'sleep in diagnostic '+cid)
        expected['late_speed']=all(x<.05 for x,t in residual.values())
    else:
        first,a,b=case['sleep']
        # Necessary endpoints only; the native reader checks every intermediate tick.
        expected['sleep']=0<first<=300 and a==b==216
    check(case['checks']==expected,'checks '+cid)
    check(ref['physical']==(not awake and all(expected.values())),'ordinary status '+cid)
    if mode=='cov':
        event=case['first_event']
        check(case['coverage']==effect['coverage']and event==effect['first_event'],'event '+cid)
        first=effect['first_state_delta']
        check((first is None or (event and first>=event[0])) and
              effect['shared_physical_prefix']==(event[0]-1 if event else 360),'prefix '+cid)
    else:
        check(not case['coverage']and case['first_event']is None,'opt out '+cid)
    for r in case['runs'].values():
        check(r['replay']==360 and r['cpu_s']>0 and r['wall_s']>0 and r['exit']==1
              and r['timing_unisolated_ms']['max']>=4.5 and r['over']>0,'not a timing sample '+cid)
        hashes=r['sha256']
        check(set(hashes)=={'.log','.json','.manifest.json','.csv','-peak-sat.json','-peak-floor.json'}
              and all(map(digest,hashes.values())),'raw identities '+cid)
        label=hashes['.manifest.json']
        check(label not in manifests,'duplicate manifest '+cid)
        manifests.add(label)
    return dict(geometry=all(expected[q]for q in ('sat','floor','anchor')),
                motion=expected['late_speed' if awake else 'sleep'],all=all(expected.values()))


def compare(a,c):
    check(a.keys()==c.keys(),'unpaired layouts')
    result={}
    for k in ('geometry','motion','all'):
        result[k]=dict(A=sum(r[k]for r in a.values()),C01=sum(r[k]for r in c.values()),
             gained=sorted(n for n in a if c[n][k] and not a[n][k]),
             lost=sorted(n for n in a if a[n][k] and not c[n][k]),
             fail_both=sorted(n for n in a if not a[n][k]and not c[n][k]))
    return result


def challenge(case,effect,seed):
    # Deliberately corrupt copies, never the original evidence.
    trials=[('erase i5 failure',('checks','sleep'),True),
            ('wrong panel',('seed',),seed+1),
            ('swap history',('states',),'0'*64),
            ('truncate replay',('runs','2','replay'),359),
            ('drop hash',('runs','8','sha256','.csv'),''),
            ('shift peak',('peaks','sat',0),.026),
            ('claim timing',('runs','4','exit'),0)]
    mutations=[]
    for name,path,value in trials:
        changed=deepcopy(case)
        target=changed
        for key in path[:-1]:target=target[key]
        target[path[-1]]=value
        try:
            inspect(changed,effect,False,'cov','i5',seed,set())
        except ValueError:mutations.append(name)
        else:raise ValueError('accepted damaged copy: '+name)
    return mutations


def audit(d):
    manifests=set()
    out={}
    source=None
    def get(name):
        return json.loads((d/(name+'.json')).read_bytes())
    for awake in (False,True):
        suffix='-awake'if awake else ''
        combined={'rub':{},'cov':{}}
        mixed={}
        for group,seeds in roster().items():
            effects=get('effect'+suffix+('-fresh'if group=='fresh'else ''))
            trials={}
            for mode in combined:
                f=get(mode+suffix+'-'+group)
                if source is None:source=f['source']
                check(source==f['source']and f['flags']==dict(mode=mode,awake=awake,workers=[1,2,4,8]),
                      'mixed executable or settings')
                check(set(f['cases'])==set(seeds) and f['total']==len(seeds)and f['timing_passes']==0,'roster')
                trial=trials[mode]={}
                for k,seed in seeds.items():
                    trial[k]=inspect(f['cases'][k],effects[k],awake,mode,k,seed,manifests)
                    if k=='i5' and mode=='cov' and not awake:
                        out['corrupted_copies_rejected']=challenge(f['cases'][k],effects[k],seed)
                check(f['passed']==sum(x['all']for x in trial.values()),'count '+group)
                cpu=fsum(r['cpu_s']for c in f['cases'].values()for r in c['runs'].values())
                check(abs(cpu-f['cpu_s'])<1.e-6,'time accounting')
                combined[mode].update(trial)
            mixed[group]=compare(trials['rub'],trials['cov'])
        mixed['union']=compare(combined['rub'],combined['cov'])
        out['no_sleep_diagnostic' if awake else 'ordinary_sleep']=mixed
    check(source['binary']=='a46b9bde6ff50300335c79116f44ea270bdf794a5e41ce4858af10af282706d7'and
          source['tree']=='fd7a4dd5bcb868ea61b8d104d6483a6998429b08'and len(manifests)==400,'freeze')
    motion=get('motion')
    for arm in ('rub','cov'):
        check(len(motion[arm])==25,'motion roster')
        for suffix,sub in [('', 'ordinary'),('-awake','no_sleep')]:
            for group in roster():
                data=get(arm+suffix+'-'+group)
                for k,case in data['cases'].items():
                    traces=motion[arm][k][sub]
                    check(traces['states']==case['states']and
                          traces['csv']==case['runs']['4']['sha256']['.csv']and
                          all(traces['late_peaks'][v]==x for v,x in case['tail'].items()),'motion input '+k)
    out['distinct_native_manifests']=len(manifests)
    return out


if __name__=='__main__':
    print(json.dumps(audit(Path(sys.argv[1])if len(sys.argv)>1 else Path('reports/prp04/coverage/c01')),
        indent=2,sort_keys=True))
