#!/usr/bin/env python3
"""Read back the W3 source schedule independently of its writer and player."""
import argparse
import struct
from collections import Counter
from observe import DIR,Path,sha,digest,tape_check,load,require,utc,fcntl,LOCK,json
from receiver_history_check import HEADER,WORDS,rows
from clocks import WINDOWS
DIRECTION=1<<63
PATCH=1<<62
SOURCE=struct.Struct('<5Q')
ALIAS=struct.Struct('<2Q')
SIZES=struct.Struct('<3Q')


def validate(calls,witnesses,source):
    magic,n=ALIAS.unpack(source.read(16))
    require(magic==0x5352435f504c4e31 and n==52337,'bad program header')
    out=[Counter() for _ in range(360)]
    total_bytes=16
    while (h:=calls.read(64)):
        tick,sub,i,j,radius,priority,match,old=HEADER.unpack(h)
        calls.seek(112+96*old,1)
        obs=WORDS.unpack(calls.read(184))
        calls.seek(96,1)
        count,=struct.unpack('<Q',calls.read(8))
        calls.seek(96*count,1)
        if i==0:continue
        n-=1
        t=out[tick-1]
        raw=rows(witnesses,obs[0])
        a,b,ncopy=SIZES.unpack(source.read(24))
        payload=24+40*(a+b)+16*ncopy
        total_bytes+=payload
        t.update(dict(calls=1,raw=len(raw),direct=a+b,aliases=ncopy,source_bytes=payload,
                      spec=obs[7],penetrating=obs[8],failed=obs[10],kept=count))
        direct=[]
        for h,d in ((a,0),(b,DIRECTION)):
            for x,y,z,key,mask in SOURCE.iter_unpack(source.read(h*40)):
                require(key<DIRECTION and mask<512,'bad source fields')
                direct.append((key|d,(x,y,z)))
                t['patch' if key&PATCH else 'sample']+=1
        aliases=set()
        for word,name in ALIAS.iter_unpack(source.read(16*ncopy)):
            at=word>>32
            slot=word&0xffffffff
            require(slot<at<len(raw) and slot not in aliases and at not in aliases,'alias references')
            prev,now=raw[slot],raw[at]
            require(prev[10]<name==now[10] and prev[:10]==now[:10] and prev[11]==now[11],
                    'not a raw copy')
            aliases.add(at)
        active=[(r[10],r[3:6] if r[10]&DIRECTION else r[:3]) for idx,r in enumerate(raw) if idx not in aliases]
        cursor=0
        for row in direct:
            if cursor<len(active) and active[cursor]==row:cursor+=1
        require(cursor==len(active),'raw output could not come from these source points')
        discarded=a+b-len(active)
        require(discarded==obs[7]+obs[8]+obs[10],
                f'dispatch discrepancy: {tick}:{sub} {i}/{j} {discarded} and {obs[7:11]}')
        t['rejected']+=discarded
    require(n==0 and not witnesses.read(1) and not source.read(1),'extra schedules')
    require(total_bytes==source.tell(),'wrong bytes')
    return {k:dict(sum(out[window],Counter())) for k,window in WINDOWS.items()}


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('d',type=Path);p.add_argument('tape',type=Path)
    a=p.parse_args()
    with LOCK.open('a') as g:
        fcntl.flock(g,fcntl.LOCK_SH)
        t=utc()
        tape_check(a.tape)
        path=a.d/'primary.bin'
        check=digest(path)
        require(check==load(a.d/'proof.json')['program']['sha'],'program changed')
        with (a.tape/'calls.bin').open('rb') as x,(a.tape/'witnesses.bin').open('rb') as y,path.open('rb') as z:
            record=validate(x,y,z)
        print(json.dumps(dict(begin=t,end=utc(),script=sha(Path(__file__)),schedule=check,windows=record),
                         indent=2,sort_keys=True))
