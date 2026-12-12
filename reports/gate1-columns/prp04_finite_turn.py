"""C6 passive screen. Only A is applied; each full history must equal native A."""
from argparse import ArgumentParser
from pathlib import Path
from hashlib import sha256
import csv,json,math,os,resource,subprocess
from pair_capture import ROOT,HERE,FLAGS,OBJECTS,replace
from prp04_controls import CASES9,HOLDOUT
from prp04_live import CASES,collect
from fixed_runs import sha,require
from prp04_origin import WORLD

SHOW=r"""
            if(output.rolling) {
                for(unsigned j=0;j<manifold.count;++j){
                    const Contact& p=manifold.contacts[j];
                    const auto ra=rotate(a.orientation,p.local_a-a.local_com);
                    const auto rb=rotate(b.orientation,p.local_b-b.local_com);
                    const auto qa=integrateOrientation(a.orientation,a.angular_velocity,h);
                    const auto qb=integrateOrientation(b.orientation,b.angular_velocity,h);
                    const auto ua=rotate(qa,p.local_a-a.local_com);
                    const auto ub=rotate(qb,p.local_b-b.local_com);
                    const auto na=rotate(qa,inverseRotate(a.orientation,p.normal));
                    const auto nb=rotate(qb,inverseRotate(b.orientation,p.normal));
                    const auto free=h*(a.linear_velocity-b.linear_velocity)+(ua-ra)-(ub-rb);
                    const auto r0=(a.position-b.position)+ra-rb;
                    const auto r1=r0+free;
                    const auto bend=[&](const Body& b0,Vec3 r) {
                        return length(cross(b0.angular_velocity,cross(b0.angular_velocity,r)));
                    };
                    const auto err=(h*h*.5)*(bend(a,ra)+bend(b,rb));
                    const double x=dot(r0,p.normal);
                    std::cout<<"W,"<<tick_+1<<','<<substep<<','<<a.id<<','<<b.id<<','<<j
                             <<','<<p.separation<<','<<x<<','<<h*linked_dispatch::speed(a,b,p)
                             <<','<<dot(free,p.normal)<<','<<err<<','<<dot(r1,na)-x<<','<<dot(r1,nb)-x<<'\n';
                }
            }
"""

def seeds():
    new=[int.from_bytes(sha256(('Voxics/PRP-04/Collision/Verification/'+str(i)).encode('ascii')).digest()[:4],'big')for i in range(8)]
    require(len(set(new+list(CASES.values())))==33,'new seeds must be unique')
    return new

def build(out):
    out.mkdir(parents=True)
    src=ROOT/'src/world.cpp'
    require(sha(src)==WORLD,'bad observer base')
    w=replace(src.read_text(),'            coverage::Receipt observed;',
              '            coverage::Receipt observed;bool rolling{};')
    a='                    output.alert_heap=raw.capacity()*sizeof(Contact);'
    w=replace(w,a,a+"""
                    if(inspect)output.rolling=coverage::front(a,b,margin,quantum,h,
                        config_.penetration_slop_m,raw,manifold);""")
    k="            addStats(output.stats);"
    w=replace(w,k,SHOW+k)
    (out/'world.cpp').write_text('#include <iostream>\n'+w)
    libs=[name.replace('build/','build/fixed-work/')for name in OBJECTS]
    subprocess.run([*FLAGS,"-DVOXICS_PRP02_FIXED_WORK=1",out/'world.cpp',
                    out.parent/'origin'/'driver.cpp',*libs,'-o',out/'observe'],cwd=ROOT,check=True)

def run(d,key):
    out=d/'turn'
    r,h=collect(d,key,4,'rub',False,True,run=False)
    env={k:v for k,v in os.environ.items()if not k.startswith('ORIGIN_')}
    env['ORIGIN_SEED']=str(CASES[key])
    f=out/(key+'.csv')
    b=resource.getrusage(resource.RUSAGE_CHILDREN)
    with f.open('xb')as writer:
        subprocess.run([out/'observe','full','4','--research-load-horizon'],stdout=writer,cwd=ROOT,env=env,check=True)
    e=resource.getrusage(resource.RUSAGE_CHILDREN)
    meta=dict(binary=sha(out/'observe'),file=sha(f),states=r['states'],
              cpu_s=e.ru_utime+e.ru_stime-b.ru_utime-b.ru_stime)
    f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    print(key,len(read(d,key)['events']),flush=True)

def read(d,key):
    out=d/'turn'
    r,h=collect(d,key,4,'rub',False,True,run=False)
    f=out/(key+'.csv')
    m=json.loads(f.with_suffix('.json').read_bytes())
    require(m['file']==sha(f)and m['binary']==sha(out/'observe')and m['states']==r['states'],'manifest')
    frames={}
    states=[]
    for row in csv.reader(f.open()):
        if row[0]in ('I','H'):states.append(row[1 if row[0]=='I'else 2])
        if row[0]!='W':continue
        t,s,a,b,j=map(int,row[1:6])
        values=list(map(float,row[6:]))
        require(len(values)==7 and all(map(math.isfinite,values)),'bad witness')
        gap,x,v,y,e,na,nb=values
        require(e>=0 and abs(y-v)<=e+1.e-12,'free rotation outside bound')
        rec=frames.setdefault((t,s,a,b),[])
        require(j==len(rec),'missing row')
        rec.append(values)
    require(states==h,'trajectory changed')
    prior=json.loads((ROOT/'reports/prp04/coverage/c5-patch.json').read_bytes())[key]
    require([list(k)for k in frames]==[x[:4]for x in prior['triggers']if x[5]],'C5 disagreement')
    events=[]
    for k,obs in frames.items():
        require(len(obs)==4,'not 4 rows')
        tests={a:True for a in ('linear','finite','bound','both')}
        for sign in (1,-1):
            tests['linear']&=any(sign*v>0 for _,_,v,*_ in obs)
            tests['finite']&=any(min(sign*v,sign*y)>0 for _,_,v,y,*_ in obs)
            tests['bound']&=any(sign*v>e for _,_,v,_,e,*_ in obs)
            tests['both']&=any(min(sign*v,sign*y,sign*na,sign*nb)>0 for _,_,v,y,_,na,nb in obs)
        require(tests['linear'] and(not tests['bound'] or tests['finite']),'inconsistent signs')
        events.append(dict(at=k,tests=tests,observations=obs))
    return dict(meta=m,events=events)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('action',choices=['compile','report',*CASES9,*HOLDOUT])
    a=p.parse_args()
    d=a.folder.resolve()
    new=seeds()
    if a.action=='compile':build(d/'turn')
    elif a.action=='report':
        cases={k:read(d,k)for k in CASES9+HOLDOUT}
        result=dict(verification_seeds_unobserved=new,cases=cases,units='meters',
                    data=['gap','anchor_gap','linear','finite','remainder_bound','transport_a','transport_b'])
        print(json.dumps(result,sort_keys=True,separators=(',',':'),allow_nan=False))
    else:run(d,a.action)
