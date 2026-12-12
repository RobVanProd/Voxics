"""Single C13 shadow. Only the C5 A world is live. No seed search."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import json
from fixed_runs import require,sha
from row_capture import replace,ROOT
import prp04_projection as sim
from prp04_projection_report import analyze
from prp04_turn_projection import cases

FILES=Path(__file__).resolve().parent
REQUEST=r"""
                    if(mode && ((inspect && p4::front(a,b,margin,quantum,h,
                         config_.penetration_slop_m,raw,manifold)) ||
                         (!plane && !history_view && manifold.count==3 &&
                          p4::firstPatch(a,b,margin,quantum,h,manifold)))){
                        output.blind=true;
                        if(mode==1)std::cout<<"B,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
                    if(mode>=2)for(const auto& p:raw)raw_samples.push_back({a.id,b.id,p});
"""
AUDIT=r"""
        std::uint64_t hash=14695981039346656037ULL;
        for(const auto& b:bodies_){
            hashWord(hash,b.id);hashWord(hash,b.sleeping);
            hashVec(hash,b.position);hashQuat(hash,b.orientation);
            hashVec(hash,b.linear_velocity);hashVec(hash,b.angular_velocity);
        }
        for(const auto& r:constraints) {
            if(!(r.normal_impulse>=0 && length(r.tangent)<=config_.friction*r.normal_impulse+1.e-8))
                throw std::runtime_error("invalid impulse");
            hashWord(hash,r.key.a);hashWord(hash,r.key.b);hashWord(hash,r.contact.feature_id);
            hashDouble(hash,r.normal_impulse);hashVec(hash,r.tangent);
        }
        std::cout<<"X,"<<mode<<','<<substep<<','<<hash<<'\n';
"""
END=r"""
        // Oracle evaluation is strictly after the entire arm and cannot
        // alter the simulated state or any of the admission decisions.
        static std::vector<Body> reference;
        if(mode==0)reference=bodies_;
        for(const auto& group:groups_seen){
            std::vector<Body> ordinary,shadow;
            for(auto id:group.ids){
                ordinary.push_back(reference.at(id));shadow.push_back(bodies_.at(id));
            }
            const auto a=reportOnly(ordinary),c=reportOnly(shadow);
            std::cout<<"Y,"<<mode<<','<<group.step<<','<<group.ids.front()<<','
                     <<a.max_overlap<<','<<c.max_overlap<<'\n';
        }
"""

def build(out):
    sim.CHALLENGE=sim.CHALLENGE[:sim.CHALLENGE.index('                    if(inspect')].replace('(mode&1U)','mode')+REQUEST
    source=sim.generate()
    discover='    const auto discover=[&](unsigned substep) {'
    source=replace(source,discover,r'''
    std::vector<c13::Sample> raw_samples;
    std::vector<c13::Request> requests;
    std::vector<c13::Audit> groups_seen;
'''+discover+'\n        raw_samples.clear();requests.clear();')
    source=replace(source,'if(entry.blind || (entry.hidden',
                         '''if(mode>=2 && entry.blind)requests.push_back({a.id,b.id});
            if((mode==1 && entry.blind) || (entry.hidden''')
    marker='        if(fixed_work::enabled && config_.research_contact_blocks) {'
    source=replace(source,marker,(FILES/'prp04_component.inc').read_text()+marker)
    marker="        pose('C');"
    source=replace(source,marker,marker+AUDIT)
    marker='        if(metrics.geometry_refreshes!=4'
    source=replace(source,marker,END+marker)
    sim.generate=lambda:(FILES/'prp04_component.hpp').read_text()+source
    sim.build(out)
    print(json.dumps(dict(binary=sha(out/'project'),generated=sha(out/'p4_shadow_generated.hpp'),
        world=sha(ROOT/'src/world.cpp'),world_object=sha(ROOT/'build/fixed-work/world.o'))))

def trial(args):
    out,base,key,tick=args
    sim.run(out,base,key,tick)
    f=out/f'{key}-{tick}.csv'
    # Strip C13-only data for C5's unmodified parser; retain both receipts.
    data=f.read_bytes().splitlines(keepends=True)
    meta=json.loads(f.with_suffix('.json').read_bytes())
    require(meta['receipt']==sha(f),'original receipt')
    records=[line.startswith((b'U,',b'X,',b'Y,')) for line in data]
    f.with_suffix('.all').write_bytes(b''.join(data))
    f.with_suffix('.extra').write_bytes(b''.join(l for l,v in zip(data,records) if v))
    f.write_bytes(b''.join(l for l,v in zip(data,records) if not v))
    meta['raw_receipt']=meta['receipt']
    meta['receipt']=sha(f)
    meta['extra']=sha(f.with_suffix('.extra'))
    f.with_suffix('.json').write_text(json.dumps(meta,sort_keys=True)+'\n')
    return meta['cpu_s']

def audit(path,record,arms):
    import csv
    require(record['raw_receipt']==sha(path.with_suffix('.all')) and
            record['extra']==sha(path.with_suffix('.extra')),'untrusted replay')
    digests={n:[] for n in range(4)}
    groups={2:{},3:{}}
    with path.with_suffix('.extra').open() as f:
        for tag,mode,step,*items in csv.reader(f):
            mode,step=int(mode),int(step)
            if tag=='X':
                require(len(items)==1 and len(digests[mode])==step,'order')
                digests[mode].append(items[0])
            elif tag=='U':
                root,r,x,admit,*points,edges,bodies=items
                p=[float(z) for z in points]
                edge_pairs=[list(map(int,v.split(':'))) for v in edges[:-1].split(';')]
                support=dict(v.split(':') for v in bodies[:-1].split(';'))
                key=(step,int(root))
                require(key not in groups[mode] and min(map(int,support))==int(root),'component')
                require(all(len(v)==5 and set(v)<=set('01') for v in support.values()),'support')
                require(len(p)==4 and int(admit)==(max(p)>.025),'threshold')
                require(all(str(i) in support for e in edge_pairs for i in e),'missing members')
                groups[mode][key]=dict(step=step,root=int(root),kept=int(r),raw=int(x),
                    risk=bool(int(admit)),pred_m=p,requested=edge_pairs,support=support)
            elif tag=='Y':
                root,x,y=items
                entry=groups[mode][step,int(root)]
                require('oracle_m' not in entry,'duplicate')
                entry['oracle_m']=[float(x),float(y)]
            else:raise RuntimeError('unrecognized row')
    for mode in (2,3):
        g=list(groups[mode].values())
        require(all('oracle_m' in r for r in g),'incomplete')
        active=[[r['step'],a,b] for r in g if mode==3 or r['risk'] for a,b in r['requested']]
        require(sorted(active)==sorted(arms[mode]['blind']),'request ledger')
    require(all(len(r)==4 for r in digests.values()) and digests[1]==digests[3],'preview leakage')
    if not arms[2]['blind'] and not arms[2]['sharp']:
        require(digests[2]==digests[0],'unrequested motion')
    return list(groups[2].values()),digests

def report(out,base,tests,anchors):
    rows=[]
    old=json.loads(anchors.read_bytes())
    nulls=[]
    identities={(z['case'],z['tick']) for z in tests}
    for x in old['runs']:
        k,t=x['case'],x['tick']
        if (k,t) in identities: continue
        a,c=x['arms'][0],x['arms'][2]
        require(a==c and not c[7] and not c[8],'not null')
        nulls.append([k,t,x['start_m'],a[0],a[2]])
    require(len(nulls)==31 and len(identities)==26,'scope')
    for x in tests:
        k,t=x['case'],x['tick']
        f=out/f'{k}-{t}.csv'
        obj=analyze(f,base)
        arms=obj['arms']
        require(len(arms)==4 and obj['last']==x['last'] and arms[1]==arms[3],'restore arm drift')
        groups,digests=audit(f,obj,arms)
        block=[]
        for i,m in arms.items():
            row=[m['peak_m'],m['peak_pair'],m['peak_all_substeps_m'],m['work_j'],
                 m['caps'],m['alerts'],len(m['changed']),m['blind'],m['sharp']]
            if i<2:
                require(row==x['arms'][2*i],f'prior arm drift {k} {t} {i}')
            if i<3: block.append(row)
        rows.append(dict(case=k,tick=t,receipt=obj['receipt'],full_sha=obj['raw_receipt'],cpu_s=obj['cpu_s'],
                         last=obj['last'],start_m=x['start_m'],groups=groups,hashes=digests,
                         changed_ids=sorted(map(int,arms[2]['changed'])),arms=block))
    bad=[f"{z['case']}:{z['tick']}" for z in rows if
         (z['arms'][2][0]>.025 or (z['arms'][0][0]<=.025 and z['changed_ids']))]
    return dict(runs=rows,binary=sha(out/'project'),order=['A','C01','screen'],
                columns=old['columns'],predecessor_sha=sha(anchors),nulls=nulls,failures=bad,
                null_columns=['case','tick','start_m','peak_m','peak_all_substeps_m'],
                hashes='post-correction body state and current impulses: A/C01/screen/unconditional preview',
                oracle_m='end-tick, internal to current group only: A/screen',
                support='footprint covers COM at 0,h,2h,3h,4h by dry projected loaded anchors',
                all_fresh=not bad and all(z[3]<=.025 or z[2]>.025 for z in nulls))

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
    if a.action=='compile': build(out)
    elif a.action=='run':
        with ProcessPoolExecutor(max_workers=4) as pool:
            values=list(pool.map(trial,[(out,base,z['case'],z['tick']) for z in tests]))
        print('total_child_cpu_s',sum(values),flush=True)
    else:
        print(json.dumps(report(out,base,tests,a.old.resolve()),sort_keys=True,separators=(',',':'),allow_nan=False))
