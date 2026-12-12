#!/usr/bin/env python3
"""A2 versus W1-D build tax. Separate from all discovery clocks."""
from receiver_score import *
from observe import digest

BLOCKS=['AD','DA','DA','AD']


def compile_driver(d,build):
    d.mkdir(parents=True)
    for k in 'AD':
        require(image(build/k)==load(DIR/'receiver-ready.json')['arms'][k]['exact']['build'],'wrong object')
    driver=d/'shape.o'
    sp.run(['g++',*FLAGS,'-Isrc','-c',DIR/'receiver_shapes.cpp','-o',driver],cwd=ROOT,check=True)
    for k in 'AD':
        sp.run(['g++',*FLAGS,driver,obj(build/k),*OBJ,'-o',d/k],cwd=ROOT,check=True)


def run(d,b,k):
    begin=utc()
    dest=d/(str(b)+k+'.log')
    with dest.open('x') as f:sp.run([d/k],cwd=d,stdout=f,check=True)
    lines=dest.read_text().splitlines()
    s=lines[0].split()
    cols=['collision_shape','queue_rows','queue_packet','audit_vector','contact']
    sizes=dict(zip(cols,map(int,s[1:]),strict=True))
    vals=[tuple(map(int,r.split())) for r in lines[1:]]
    require(s[0]=='sizes' and [x[0] for x in vals]==list(range(1,217)) and
            sum(r[1] for r in vals)==64734528,'constructor checks')
    r=dict(start=begin,end=utc(),binary=sha(d/k),log=sha(dest),sizes=sizes,bytes=sum(z[1] for z in vals),
           shape_ns=[r[-1] for r in vals],sum_ns=sum(r[-1] for r in vals))
    print(b,k,r['end'],r['sum_ns'],flush=True)
    return r,[z[:-1] for z in vals]


def verify(r):
    require(r['input']==sha(DIR/'receiver_shapes.cpp') and r['order']==BLOCKS and
            len(r['sets'])==len(BLOCKS),'recipe changed')
    for i,order in enumerate(BLOCKS):
        for k in order:
            data=r['sets'][i][k]
            ns=data['shape_ns']
            begin='sizes '+' '.join(str(data['sizes'][x]) for x in
                ['collision_shape','queue_rows','queue_packet','audit_vector','contact'])+'\n'
            body=''.join(f'{a} {b} {c} {v}\n' for (a,b,c),v in zip(r['shapes'],ns,strict=True))
            require(sha_bytes((begin+body).encode())==data['log'] and len(ns)==216 and
                    sum(ns)==data['sum_ns'],'inconsistent shape output')
    print('A2 / W1-D medians and paired delta (ns)',
          *[median(block[k]['sum_ns'] for block in r['sets']) for k in 'AD'],
          median(v['D']['sum_ns']-v['A']['sum_ns'] for v in r['sets']))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('--build',type=Path)
    a=p.parse_args();d=a.folder.resolve()
    if a.build:
        result=dict(input=sha(DIR/'receiver_shapes.cpp'),order=BLOCKS,sets=[])
        with LOCK.open('a') as f:
            fcntl.flock(f,fcntl.LOCK_SH)
            checked();compile_driver(d,a.build.resolve())
            fcntl.flock(f,fcntl.LOCK_UN)
            for i,block in enumerate(BLOCKS):
                entries={}
                fcntl.flock(f,fcntl.LOCK_EX)
                for k in block:
                    entries[k],table=run(d,i,k)
                    require(result.setdefault('shapes',table)==table,'shape sizes changed')
                result['sets'].append(entries)
                fcntl.flock(f,fcntl.LOCK_UN)
        with (d/'receiver-shapes.json').open('x') as g:json.dump(result,g,sort_keys=True,indent=1);g.write('\n')
    verify(load(d/'receiver-shapes.json'))
