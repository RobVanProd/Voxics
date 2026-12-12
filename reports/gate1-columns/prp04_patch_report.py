"""A replay basin: identify first touch, then screen whole-tick projected work.
The held-out c family is not generated here. Every start comes from A."""
from pathlib import Path
from argparse import ArgumentParser
import csv
import json
from fixed_runs import sha,require
from prp03_live import CASES,collect
from prp04_projection_report import analyze

def local(d):
    other=d/"other"
    path=other/"h6-extra.csv"
    r,history=collect(d/"baseline","h6",4,'rub',False,True,run=False)
    rows=list(csv.reader(path.open()))
    require([x[1 if x[0]=='I' else 2] for x in rows if x[0] in ('I','H')]==history,'observer drift')
    patch=[x for x in rows if x[:4]==['R','34','0','1']]
    solve=[x for x in rows if x[:3]==['J','34','0']]
    require(len(patch)==len(solve)==3 and all(x[3:5]==['129','165'] for x in solve),'first patch')
    result=dict(capture=sha(path),capture_program=sha(d/'probe'/'observe'),states=r['states'],
                patch=patch,solved=solve)
    for test in ('early','lead'):
        path=other/('h6-34-'+test+'.csv')
        data=list(csv.reader(path.open()))
        require([x[2]for x in data if x[0]=='H']==history[:35],"prefix")
        out=[x for x in data if x[:3]==['P','3','C']]
        require(len(out)==4 and [x[1]for x in data if x[0]=='M']==list("0123"),'projection arms')
        result[test]=dict(capture=sha(path),program=sha(d/test/'project'),
                          peak_m=[float(x[3]) for x in out],local_m=[float(x[6]) for x in out])
    return result

def panel(d):
    root=d/'patch'
    base=d/'baseline'
    previous=json.loads((d/'c4-panel.json').read_bytes())
    records=json.loads((d/'c5-patch.json').read_bytes())
    require(set(records)==set(CASES),'case mix')
    table=[]
    for k in CASES:
        record=records[k]
        cfg,history=collect(base,k,4,'rub',False,True,run=False)
        require(record['file']==sha(root/(k+'.csv')) and record['binary']==sha(root/'observer') and
                record['source']==sha(Path(__file__).with_name('prp04_patch.hpp')) and
                record['states']==cfg['states'],'passive capture')
        hits=record['triggers']
        require(all(bool(x[4])!=bool(x[5]) for x in hits),'touch status')
        frames={34,*[x[0] for x in hits]}
        if k=='h6':frames.add(36)
        for t in sorted(frames):
            trial=analyze(d/'transfer'/f'{k}-{t}.csv',base)
            arms=trial['arms']
            require(list(arms)==[0,1,2,3],"arm order")
            prior=previous[k]['projected'].get(str(t))
            if prior:
                require(all(prior['both'][key]==arms[1][key] for key in prior['both']) and
                        prior['events']==arms[1]['blind'] and prior['edge']==arms[1]['sharp'] and
                        prior["changed"]==sorted(map(int,arms[1]["changed"])),"C4 baseline")
            else:
                require(not arms[1]['changed'] and not arms[1]['blind'] and not arms[1]['sharp'],'unexpected C4')
            projected=[]
            for i,m in arms.items():
                if m['blind']:
                    step=min(x[0]for x in m['blind'])
                    expect=[x[1:4]for x in hits if x[0]==t and (x[5] or i==3 or (i==2 and x[6]==3))]
                    require(expect and min(x[0]for x in expect)==step and
                            sorted(x for x in m['blind'] if x[0]==step)==sorted(x for x in expect if x[0]==step),
                            ('onset',k,t,i))
                projected.append([m['peak_m'],m['peak_pair'],m['peak_all_substeps_m'],m['work_j'],
                                  m['caps'],m['alerts'],len(m['changed']),m['blind'],m['sharp']])
            with (d/'transfer'/f'{k}-{t}.csv').open() as f:
                start=next(row for row in csv.reader(f)if row[:3]==['P','0','S'])
            table.append(dict(case=k,tick=t,cpu_s=trial['cpu_s'],file=trial['receipt'],last=trial['last'],
                              start_m=float(start[3]),start_pair=list(map(int,start[4:6])),arms=projected))
    return dict(local=local(d),patch_manifest=sha(d/'c5-patch.json'),binary=sha(d/'transfer'/'project'),
                columns=['peak_m','peak_pair','peak_all_substeps_m','work_j','caps','alerts','changed_count',
                         'requests','edge'],runs=table)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    a=p.parse_args()
    print(json.dumps(panel(a.root),sort_keys=True,separators=(',',':'),allow_nan=False))
