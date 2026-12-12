"""Independent point-force tests on the single moving tip. No solver input.
A permitted wrench is not proof of a support equilibrium of the entire column."""
from argparse import ArgumentParser
from pathlib import Path
from collections import defaultdict,Counter
import csv,json,math,resource
import numpy as np
from fixed_runs import require,sha
from prp04_live import collect
from prp04_tip_tape import TOP
from load_cone import controls,certificate
from load_tap import MU,G,Point,scatter

def capture(d,k,m):
    cfg,h=collect(d,k,4,m,True,True,run=False)
    out=d/'tip'
    path=out/(cfg['label']+'.csv')
    meta=json.loads(path.with_suffix('.json').read_bytes())
    require(meta['target']==TOP[k]and sha(path)==meta['file']and meta['states']==cfg['states']and
            sha(out/'observe')==meta['binary'],'tape receipt')
    seq=[]
    buckets=defaultdict(lambda:defaultdict(list))
    for row in csv.reader(path.open()):
        tag=row[0]
        if tag=='I':seq.append(row[1]);continue
        if tag=='H':seq.append(row[2]);continue
        if tag=='R':continue
        require(tag in ('B','V','J','U'),'unknown tag')
        buckets[int(row[1]),int(row[2])][tag].append(row[3:])
    require(h==seq and set(buckets)=={(t,s)for t in range(201,361)for s in range(4)},'trajectory')
    return meta,buckets

def points(rows,neighbors):
    ps=[]
    for row in rows:
        other,feature,gap,kind,*parts=row
        data=np.asarray(parts,dtype=float)
        require(len(data)==10 and np.isfinite(data).all(),'point')
        normal,arm=data[:3],data[3:6]
        lam,tan=float(data[6]),data[7:]
        require(abs(np.linalg.norm(normal)-1)<1.e-8 and lam>=0 and np.linalg.norm(tan)<=MU*lam+1.e-7
                and abs(normal@tan)<1.e-7,'cone')
        neighbors.add(int(other))
        ps.append(Point(1,0,int(feature),float(gap),0.,normal,arm,np.zeros(3),None,normal*lam+tan))
    return ps

def check(tape,maximum=360):
    stats=defaultdict(lambda:defaultdict(list))
    traces={}
    mins=[]
    errors=[]
    worst=0.
    start=resource.getrusage(resource.RUSAGE_SELF)
    neighbors=set()
    def test(rows,g):
        if not rows:return 'E'
        code,_,gap,_=certificate([1],rows,g)
        if code=='P':errors.append(gap)
        if code=='D':mins.append(gap)
        return code
    for (t,s),data in sorted(tape.items()):
        if t>maximum:continue
        require(len(data['B'])==len(data['V'])==1,'body traces')
        before,after=(np.array(data[q][0],dtype=float)for q in ('B','V'))
        require(len(before)==len(after)==14 and np.isfinite([before,after]).all()and
                np.array_equal(before[:5],after[:5])and not before[1] and before[0]>0,'pose')
        pts=points(data.get('J',()),neighbors)
        raw=points(data.get('U',()),neighbors)
        mass=before[0]
        actual=scatter([1],pts,[r.actual for r in pts])
        obs=np.r_[mass*(after[5:8]-before[5:8]),after[11:14]-before[11:14]]
        err=np.max(abs(actual[0]-obs))
        require(err<1e-6,('force/torque ledger',t,s,err))
        worst=max(worst,float(err))
        closed=[p for p in pts if p.gap<=0]
        goal=np.array([np.r_[-mass*G,np.zeros(3)]])
        arrest=np.array([np.r_[-mass*before[5:8],-before[11:14]]])
        # F = retained closed sufficient. G = speculative retained sufficient
        # but not closed. R = old rows insufficient, raw plus kept closed
        # sufficient. S = only the wider speculative set suffices. X =
        # even adding all available rows cannot supply the target wrench.
        def classify(g):
            a=test(closed,g)
            if a=='P':return 'F'
            b=a if len(closed)==len(pts)else test(pts,g)
            if b=='P':return 'G'if a!='?'else '?'
            z=closed+[r for r in raw if r.gap<=0]
            c=a if len(z)==len(closed)else test(z,g)
            if c=='P':return 'R' if b!='?'else '?'
            e=b if not raw else(c if len(z)==len(pts)+len(raw)else test(pts+raw,g))
            if e in ('E','D'):return 'X'
            if e=='P'and b!='?'and c!='?':return 'S'
            return '?'
        gcode=classify(goal)
        acode=classify(arrest)
        z=np.linalg.norm(after[5:8])
        w=np.linalg.norm(after[8:11])
        real='!' if max(z,w)>=.05 else '.'
        for key in ('all','201-276' if t<=276 else '277-300' if t<=300 else '301-360'):
            group=stats[key]
            group['gravity'].append(gcode)
            group['arrest'].append(acode)
            group['speed'].append(real)
            group['linear_m_s'].append((float(z),t,s))
            group['angular_rad_s'].append((float(w),t,s))
            group['rows'].append(len(pts))
            group['raw'].append(len(raw))
            group['y'].append(float(before[3]))
        if t in (201,220,240,260,276,280,290,300,304,310,320,330,339,340,350,360)and s==0:
            traces[t]=[float(before[3]),float(z),float(w),gcode,acode,len(pts),len(raw)]
    elapsed=resource.getrusage(resource.RUSAGE_SELF)
    summary={}
    for key,v in stats.items():
        result=dict(n=len(v['gravity']),vertical_m=v['y'][-1]-v['y'][0],rows=sum(v['rows']),raw=sum(v['raw']))
        result.update({name:dict(Counter(v[name]))for name in ('gravity','arrest','speed')})
        result.update({name:max(v[name])for name in ('linear_m_s','angular_rad_s')})
        result['moving_gravity']=dict(Counter(x for x,mark in zip(v['gravity'],v['speed'])if mark=='!'))
        result['moving_arrest']=dict(Counter(x for x,mark in zip(v['arrest'],v['speed'])if mark=='!'))
        summary[key]=result
    return dict(summary=summary,neighbors=sorted(neighbors),max_wrench_reconstruction=worst,
                maximum_primal_error=max(errors,default=None),minimum_dual_margin=min(mins,default=None),
                cpu_s=elapsed.ru_utime+elapsed.ru_stime-start.ru_utime-start.ru_stime,examples=traces,
                codes={k:''.join(stats['all'][k])for k in ('arrest','gravity','speed')})

def run(d,k):
    c,tape=capture(d,k,'cov')
    out=dict(c=c,candidate=check(tape))
    if k!='h2':
        a,tapa=capture(d,k,'rub')
        out['a']=a
        out['same_tape']=all(tap==tape[f]for f,tap in tapa.items())
        if not out['same_tape']:out['baseline']=check(tapa)
    return out

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('keys',nargs='+',choices=TOP)
    args=p.parse_args()
    res=dict(controls=controls(),cases={k:run(args.folder.resolve(),k)for k in args.keys},
             code_order='ticks 201..360, substeps 0..3', examples=['pre_y_m','after_v_m_s','after_w_rad_s','gravity','arrest','rows','raw'])
    print(json.dumps(res,sort_keys=True,allow_nan=False,separators=(',',':')))
