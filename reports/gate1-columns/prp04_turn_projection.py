"""Disposable C6 event replay. Physics A is the only live world.
Replay the 26 C5 snapshots with a C01 admission. The proposed filters
are subsets; they cannot change any other C5 snapshot before admission."""
from argparse import ArgumentParser
from pathlib import Path
import json
from fixed_runs import require,sha
import prp04_projection as sim
from prp04_projection_report import analyze
from prp04_front_proxy import PRE,REQUEST

def build(out):
    sim.CHALLENGE=sim.CHALLENGE[:sim.CHALLENGE.index('                    if(inspect')].replace('(mode&1U)','mode')+REQUEST
    g=sim.generate
    sim.generate=lambda:PRE+g()
    sim.build(out)

def cases(path):
    require(sha(path)=='f9fbb708678c00690e0a325ba7e5dc118cee9fc8fbf672ea40017f2744db17c3','predecessor')
    x=json.loads(path.read_bytes())
    rows=[z for z in x['runs'] if z['arms'][2][7] or z['arms'][2][8]]
    require(len(x['runs'])==57 and len(rows)==26,'selection')
    return rows

def report(out,base,tests):
    res=[]
    for x in tests:
        k,t=x['case'],x['tick']
        obj=analyze(out/f'{k}-{t}.csv',base)
        arms=obj['arms']
        require(len(arms)==4 and obj['last']==x['last'],'reference mismatch')
        block=[]
        for i,m in arms.items():
            row=[m['peak_m'],m['peak_pair'],m['peak_all_substeps_m'],m['work_j'],
                 m['caps'],m['alerts'],len(m['changed']),m['blind'],m['sharp']]
            if i<2:
                require(row==x['arms'][2*i],f'prior arm drift {k} {t} {i}')
            block.append(row)
        res.append(dict(case=k,tick=t,receipt=obj['receipt'],cpu_s=obj['cpu_s'],last=obj['last'],
                        changed_ids_c01=sorted(map(int,arms[1]['changed'])),
                        changed_ids_bound=sorted(map(int,arms[2]['changed'])),arms=block))
    return dict(runs=res,binary=sha(out/'project'),order=['A','C01','bound','finite'],
                columns=['peak_m','peak_pair','peak_all_substeps_m','work_J','caps','alerts',
                         'changed_count','requests','edge'])
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('base',type=Path)
    p.add_argument('old',type=Path)
    p.add_argument('action',choices=['compile','run','report'])
    a=p.parse_args()
    out=a.folder.resolve()
    base=a.base.resolve()
    tests=cases(a.old.resolve())
    if a.action=='compile':build(out)
    elif a.action=='run':
        for m in tests:sim.run(out,base,m['case'],m['tick'])
    else:print(json.dumps(report(out,base,tests),sort_keys=True,separators=(',',':'),allow_nan=False))
