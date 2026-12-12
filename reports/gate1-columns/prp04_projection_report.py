"""Audit one-step projected interventions; distinguish native A prefix from discarded alternatives."""
import argparse
import csv
import json
import math
from pathlib import Path
from prp03_live import collect
from live_gate import CONTROL
from fixed_runs import require,sha

def analyze(path,base):
    record=json.loads(path.with_suffix('.json').read_bytes())
    cfg,hashes=collect(base,record['case'],4,'rub',False,True,run=False)
    require(record['receipt']==sha(path) and record["binary"]==sha(path.with_name('project')),"integrity")
    modes={}
    native=[]
    with path.open()as f:
        for r in csv.reader(f):
            tag,*data=r
            if tag=='H':native.append(data[1])
            elif tag=='M':
                mode=int(data[0])
                require(mode not in modes,"duplicate")
                modes[mode]=m=dict(sharp=[],blind=[],poses={},impulses=[],changed={})
            elif tag=='P':
                step,stage,peak,a,b,local,k,u=data
                name=step+stage
                require(name not in m["poses"],"pose")
                m['poses'][name]=dict(peak=float(peak),pair=[int(a),int(b)],target=float(local),
                                      kinetic=float(k),potential=float(u))
            elif tag in ('E','B'):m['sharp' if tag=='E' else 'blind'].append(list(map(int,data)))
            elif tag=='D':m['changed'][data[0]]=list(map(float,data[1:]))
            elif tag=='J':
                step,kind,key,gap,j,f,speed=data
                if int(step)==3 or int(kind)==3:
                    impulse,friction=float(j),float(f)
                    require(impulse>=0 and friction<=.7*impulse+1.e-8,'impulse outside disk')
                    m['impulses'].append([int(step),int(kind),key,float(gap),impulse,friction,float(speed)])
            elif tag=='Z':
                motion,translation,envelope,trials,accepts=map(float,data)
                # Match live_gate.guard: reach allocation is telemetry and
                # suppresses sleep, not the per-body two-voxel travel cap.
                require(0<=motion<=CONTROL["max_motion_voxels_per_substep"] and 0<=translation<=.005+1.e-12 and
                        math.isfinite(envelope) and 0<=accepts<=trials,"guards")
                m['caps']=[motion,translation,envelope]
                m['alerts']=[int(trials),int(accepts)]
            else:raise RuntimeError("stray data")
    require(native==record['native_prefix']==hashes[:record['tick']+1],'state identity')
    require(not modes[0]['changed'] and not modes[0]['blind'] and not modes[0]['sharp'],'null mode')
    if record['tick']==cfg['peaks']['sat'][1]:
        require(abs(modes[0]['poses']['3C']['peak']-cfg['peaks']['sat'][0])<=1.e-12,'oracle')
    record['last']=native[-1]
    record.pop('native_prefix')
    original=modes[0]['poses']
    for mode,m in modes.items():
        require(len(m['poses'])==16 and 'caps' in m,'truncated')
        changes=m['sharp']+m['blind']
        if not changes:
            require(not m['changed'] and m['poses']==original,'unexplained shift')
        elif mode:
            first=min(x[0] for x in changes)
            for key,p in m['poses'].items():
                if int(key[0])<first or key==str(first)+'S':
                    require(p==original[key],'early change')
        frames=m.pop('poses')
        m['peak_m']=frames['3C']['peak']
        m['peak_pair']=frames['3C']['pair']
        m['target_m']=frames['3C']['target']
        m['integrated_m']=frames['3I']['target']
        m['peak_all_substeps_m']=max(p['peak'] for p in frames.values())
        m['work_j']=sum(frames['3C'][k]-frames['0S'][k]for k in ('kinetic','potential'))
        m['impact_work_j']=sum(frames['3C'][k]-frames['3S'][k]for k in ('kinetic','potential'))
        m['last_substep_velocity_work_j']=frames['3V']['kinetic']-frames['3S']['kinetic']
        require(math.isfinite(m['work_j']),"finite")
    record['arms']=modes
    return record

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('base',type=Path)
    a=p.parse_args()
    result={path.stem:analyze(path,a.base)for path in sorted(a.folder.glob('*.csv'))}
    require(len({entry['binary'] for entry in result.values()})==1,'mixed executable')
    print(json.dumps(result,sort_keys=True,indent=2,allow_nan=False))
