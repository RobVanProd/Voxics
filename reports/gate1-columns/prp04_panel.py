"""C4 blinded-to-label transfer predicate. Impulse and motion always use the original admission limits."""
from pathlib import Path
from argparse import ArgumentParser
import csv
import json
from fixed_runs import sha,require
from prp03_live import CASES,collect
from prp04_projection_report import analyze

def panel(d):
    rock=d/'rock'
    lead=d/'lead'
    early=d/'early'
    base=d/'baseline'
    result={}
    for k in CASES:
        record=json.loads((rock/(k+'.json')).read_bytes())
        require(record['file']==sha(rock/(k+'.csv')) and record['binary']==sha(rock/'rock'),'unbound rock')
        cfg,history=collect(base,k,4,'rub',False,True,run=False)
        require(cfg["states"]==record["states"],'source history')
        events=record.pop('arrivals')
        positive=[x for x in events if x[4] and x[7]>=-.0015 and x[11]>0]
        ticks=sorted({34,*[x[0] for x in positive],*([36]if k=='h6' else [])})
        record.update(compact=len(events),mixed=sum(x[4]for x in events),positive=positive,projected={})
        for tick in ticks:
            trial=analyze(early/f'{k}-{tick}.csv',base)
            arms=trial['arms']
            require(list(arms)==[0,1,2,3],"arm order")
            first=arms[0]
            top=arms[3]
            require(arms[0]['peak_m']<=.025 or k in ('h2','h3','h6'),'unanticipated failure')
            # The intervention does not interact with the other branch
            # in this detached panel. Do not assume this for longer tests.
            if any(arms[i]['sharp']for i in arms):
                require(arms[0]==arms[2] and arms[1]==arms[3],'sharp interaction')
            else:
                require(arms[0]==arms[1] and arms[2]==arms[3],'early interaction')
            for part,i,j in top['blind']:
                # New activations could be induced by a prior event in a
                # disposable tick. The *first* must be in the A census.
                if part==top['blind'][0][0]:
                    require(any(x[:4]==[tick,part,i,j]for x in positive),'first exposure')
            selected=['peak_m','peak_pair','target_m','peak_all_substeps_m','work_j','caps','alerts']
            record['projected'][tick]=dict(source=trial['binary'],receipt=trial['receipt'],
                     within_cap=top["peak_m"]<=.025,
                     cpu_s=trial['cpu_s'],last=trial['last'],events=top['blind'],edge=top['sharp'],
                     changed=sorted(map(int,top['changed'])),a={q:first[q]for q in selected},
                     both={q:top[q]for q in selected})
        result[k]=record
    return result

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    a=p.parse_args()
    print(json.dumps(panel(a.folder),sort_keys=True,allow_nan=False))
