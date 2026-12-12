#!/usr/bin/env python3
"""Independent parser for the W2 tape. No access to runtime state, no timing."""
from collections import Counter,deque
import argparse
import struct
from observe import DIR,LOCK,Path,load,read,require,utc,fcntl,tape_check,json,sha

HEADER=struct.Struct('<4Q3dQ')
WORDS=struct.Struct('<23Q')
ROWS=struct.Struct('<12Q')
C=0.57735026918962576451
DIRECTIONS=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1),
            (C,C,C),(C,C,-C),(C,-C,C),(C,-C,-C),(-C,C,C),(-C,C,-C),(-C,-C,C),(-C,-C,-C))


def rows(fin,n):
    b=fin.read(96*n)
    require(len(b)==96*n,'short tape')
    return tuple(ROWS.iter_unpack(b))


def sources(v):
    return tuple((q[10],q[3:6] if q[10]>>63 else q[:3]) for q in v)


def classify(q,margin):
    x,y,z,s=struct.unpack('<4d',struct.pack('<4Q',*q[6:10]))
    scores=[x*i+y*j+z*k for i,j,k in DIRECTIONS]
    return scores.index(max(scores)),0 if s<0 else 1 if s<=margin else 2


def same_groups(a,b,p,q):
    return all(classify(x,p)==classify(y,q) for x,y in zip(a,b,strict=True))


def follow(calls,witnesses):
    memories={}
    stats=[Counter() for _ in range(360)]
    cached,allocated,entries=0,0,0
    while (h:=calls.read(64)):
        tick,sub,i,j,radius,priority,_,n=HEADER.unpack(h)
        calls.seek(112+96*n,1)
        sem=WORDS.unpack(calls.read(184))
        calls.seek(96,1)
        count,=struct.unpack('<Q',calls.read(8))
        kept=rows(calls,count)
        if not i:continue
        require(priority<=radius,'priority clamp matters')
        raw=rows(witnesses,sem[0])
        t=stats[tick-1]
        k=tuple(q[10] for q in kept)
        x=tuple(q[10] for q in raw)
        pair=i,j
        seen=pair in memories
        past,old,outcomes,last,ring,margin=memories.get(pair,((),(),None,-5,deque(maxlen=4),None))
        before=tuple(q[10] for q in past)
        y=tuple(q[10] for q in old)
        state=(tick-1)*4+sub
        require(last<state and i<j,'ordering')
        oldset,prev,keys=set(old),set(past),set(before)
        ordered=seen and before==k
        rawmatch=seen and y==x
        name_agree=ordered and rawmatch
        recent=set(k).issubset({idx for entries0 in ring for idx in entries0})
        ka=ordered and sources(past)==sources(kept)
        rb=rawmatch and sources(raw)==sources(old)
        uniform=name_agree and sem==outcomes
        groups=name_agree and same_groups(raw,old,priority,margin)
        t.update(dict(all=1,raw=len(raw),kept=count,raw_exact=sum(row in oldset for row in raw),
            kept_exact=sum(row in prev for row in kept),kept_named=sum(tag in keys for tag in k),
            ordered_raw_change=ordered and not rawmatch,empty_reduced=not k,seen=seen,adjacent=last+1==state,
            exact=raw==old and kept==past and sem==outcomes,same_reduced=seen and kept==past,
            same_raw_names=rawmatch,same_keys=name_agree,ordered=ordered,
            permutation=seen and sorted(k)==sorted(before),last=set(k)<=keys,four=recent,
            prior_raw=set(k)<=set(y),four_and_raw_names=recent and rawmatch,
            kept_points=ka,raw_points=rb,key_semantics=uniform,key_classes=groups,
            full_template=ka and rb and uniform and groups))
        entries+=1
        cached+=len(raw)-len(old)
        allocated+=len(k)-(len(ring[0]) if len(ring)==4 else 0)
        ring.append(k)
        memories[pair]=(kept,raw,sem,state,ring,priority)
        t['pairs']=len(memories)
        t['raw_history']=max(t['raw_history'],cached)
        t['kept_history']=max(t['kept_history'],allocated)
    require(entries==52337 and not witnesses.read(1),'unconsumed tape')
    return stats


def verify_stats(tape,table):
    header=load(table/'history.json')
    require(sha(table/'history.csv')==header['counts'],'changed labels')
    data=read(table/'history.csv')
    require(len(data)==1440,'rows missing')
    totals=0
    with (tape/'calls.bin').open('rb') as x,(tape/'witnesses.bin').open('rb') as y:
        counts=follow(x,y)
    for i,row in enumerate(data):
        tick=i%360
        require(int(row['run'])==i//360 and int(row['tick'])==tick+1,'out of order')
        for name,value in row.items():
            if name in ('tick','run') or name.endswith('_ns'):continue
            require(int(value)==counts[tick][name],f'{tick+1}/{name} got {counts[tick][name]} expected {value}')
            totals+=1
    return dict(cells=totals,rows=len(data),counts_sha=header['counts'],pairs=sum(t['all'] for t in counts),
                dynamic_raw=sum(t['raw'] for t in counts),dynamic_kept=sum(t['kept'] for t in counts))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('tape',type=Path)
    p.add_argument('--data',type=Path,default=DIR)
    opts=p.parse_args()
    with LOCK.open('a') as g:
        fcntl.flock(g,fcntl.LOCK_SH)
        start=utc()
        tape_check(opts.tape)
        v=verify_stats(opts.tape,opts.data)
        print(json.dumps(dict(start=start,end=utc(),script=sha(Path(__file__)),**v),sort_keys=True,indent=2))
