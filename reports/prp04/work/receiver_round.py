#!/usr/bin/env python3
"""Cross link the original and checked dense challenge drivers with A2 kernels.
No timing, driver edits, rounding changes or live execution.
"""
import argparse
from collections import Counter
from itertools import combinations
import os
import struct
from receiver_sanity import SAN
from observe import ROOT,DIR,A2,LOCK,fcntl,load,sha,digest,Path,sp,checked,require,utc,json

COUNT=5760
PAIRS=('RR','RC','CR','CC')
TAGS=('dense','hidden')


def parse(p):
    blob=p.read_bytes()
    at=0
    for j in range(COUNT):
        begin=at
        msg,=struct.unpack_from('<Q',blob,at)
        at+=8+msg
        # Physical [23] + history budget [1], first invalid [7],
        # searchLimitHits/optimizedPatches [2] and two sizes [2].
        words=struct.unpack_from('<35Q',blob,at)
        n,w=words[33:]
        at+=280
        m=at
        at+=96*(n+w)
        require(n<=8 and at<=len(blob),'bad snapshot')
        yield (blob[begin:m],blob[m:m+96*n],blob[m+96*n:at],words)
    require(at<len(blob),'missing ties')
    yield blob[at:]


def compare(left,right):
    counts=Counter()
    modes=Counter()
    first=None
    x,y=parse(left),parse(right)
    for j in range(COUNT):
        n=j//2%96
        mode='down' if n%11==0 else 'up' if n%13==0 else 'nearest'
        modes[mode]+=1
        a,b=next(x),next(y)
        if a[:3]!=b[:3]:
            if first is None:first=dict(call=j,side=2+j//(2*96*6),version=j//(2*96)%6,
                                        n=n,reverse=bool(j%2),mode=mode)
            counts[mode]+=1
            for k,f in enumerate(('status_counts','kept','raw')):
                counts[f]+=int(a[k]!=b[k])
            counts['kept_count']+=int(a[3][-2]!=b[3][-2])
            counts['raw_count']+=int(a[3][-1]!=b[3][-1])
    return dict(equal_ties=next(x)==next(y),cases=dict(modes),changed=dict(counts),first=first)


def run(rel,chk,objects,dst):
    checked()
    dst.mkdir(parents=True)
    info=load(DIR/'receiver-checked.json')
    fresh=load(DIR/'receiver-ready.json')['arms']['A']['adversary']['checks']
    result=dict(start=utc(),flags=SAN,inputs={},tags={})
    require(SAN==info['flags'],'different sanitizer')
    used=['brickmap','manifold','narrowphase_executor']
    cores={'R':[A2/(f+'.o') for f in ['collision',*used]],'C':[objects/(f+'.o') for f in ['A',*used]]}
    for filename,signature in info['objects'].items():
        require(sha(objects/(filename+'.o'))==signature,'checked object changed')
    for mode,files in cores.items():
        result['inputs'][mode]={f.name:sha(f) for f in files}
    with LOCK.open('a') as lock:
        for tag in TAGS:
            reference=info['images'][tag+'-A']
            sources={'R':rel/(tag+'.o'),'C':objects/(tag+'.o')}
            require(all(sha(p/(tag+'.cpp'))==fresh[tag]['driver'] for p in (rel,objects)),'changed driver')
            table=dict(objects={k:sha(p) for k,p in sources.items()},executions={})
            files={'RR':rel/(tag+'-A.bin'),'CC':chk/(tag+'-A.bin')}
            require(digest(files['RR'])==fresh[tag]['output'] and digest(files['CC'])==reference['binary_output'],
                    'bad reference')
            for mode in ('RC','CR'):
                fcntl.flock(lock,fcntl.LOCK_SH)
                out=dst/(tag+'-'+mode)
                sp.run(['g++',*SAN,sources[mode[0]],*cores[mode[1]],'-o',out],cwd=ROOT,check=True)
                files[mode]=out.with_suffix('.bin')
                p=sp.run([out,files[mode]],cwd=dst,stdout=sp.PIPE,stderr=sp.PIPE,text=True,
                         env={**os.environ,**info['environment']})
                require(not p.returncode and not p.stderr,'cross-linked execution failed: '+p.stderr[:300])
                table['executions'][mode]=dict(image=sha(out),end=utc(),coverage=p.stdout.strip(),
                                               length=files[mode].stat().st_size)
                print(tag,mode,utc(),flush=True)
                fcntl.flock(lock,fcntl.LOCK_UN)
            fcntl.flock(lock,fcntl.LOCK_SH)
            table['outputs']={k:digest(p) for k,p in files.items()}
            table['comparison']={a+'_'+b:compare(files[a],files[b]) for a,b in combinations(PAIRS,2)}
            fcntl.flock(lock,fcntl.LOCK_UN)
            result['tags'][tag]=table
            for k,row in table['comparison'].items():print(tag,k,row['changed'],flush=True)
    result['end']=utc()
    with (dst/'round.json').open('x') as f:json.dump(result,f,sort_keys=True,indent=2);f.write('\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('release','checked','objects','out'):p.add_argument(k,type=Path)
    args=p.parse_args()
    run(args.release.resolve(),args.checked.resolve(),args.objects.resolve(),args.out.resolve())
