#!/usr/bin/env python3
"""Verify detached executables, independent sparse & exception controls and counter audit."""
import argparse
from pathlib import Path
import subprocess as sp
import json
from clocks import ROOT,HERE,sha,load,require,read,WINDOWS
from jobs import once,utc
from lattice import COLS,BINARY_O
from lattice_clock import normalize


def check_image(path,folder='fast'):
    r=load(path/folder/'reason.json')
    require(all(sha(path/name)==v for name,v in r['inputs'].items()) and
            r['binary']==sha(path/folder/'bench') and r['objects']['collision.o']==sha(path/folder/'collision.o') and
            all(sha(path/'build/impact-front'/(n+'.o'))==r['objects'][n+'.o'] for n in BINARY_O) and
            r['digest']==sha(path/folder/'raw.log'),'source, object, image, or raw mismatch')
    return r


def held_out(d,path):
    d.mkdir(parents=True)
    r=check_image(path)
    old=load(ROOT/'reports/prp02/r7c-address.json')['checks']
    src=path/'reports/gate1-columns/pair_falsify.cpp'
    require(sha(src)==sha(COLS/src.name),'archive input')
    alt=once(src.read_text(),'.05*h,&w,hints);','.05*h,nullptr,hints);')
    alt=once(alt,'if(!reverse)hist.previous=m;','demand(w.empty(),"unexpected raw");if(!reverse)hist.previous=m;')
    (d/'no-raw.cpp').write_text(alt)
    shutil_target=path/'reports/gate1-columns/sample_alias.hpp'
    shutil_target.write_bytes((COLS/'sample_alias.hpp').read_bytes())
    facts={}
    for code,s in [('contacts',src),('suppressed',d/'no-raw.cpp')]:
        exe=d/code
        obj=[path/'build/impact-front'/(name+'.o') for name in BINARY_O]
        sp.run(['g++',*r['flags'],s,path/'fast/collision.o',*obj,'-o',exe],check=True,cwd=path)
        text=sp.check_output([exe,exe.with_suffix('.bin')],text=True).strip()
        h=sha(exe.with_suffix('.bin'))
        require(h==old[code],'wrong independent '+code+' reference')
        facts[code]=dict(binary=sha(exe),reference=h,result=text)
        print(text,flush=True)
    return facts


def check(work,plus,output,base):
    output.mkdir(parents=True)
    info={'start':utc()}
    original=normalize(base/'raw.log')[0]
    passive=check_image(work,'counter')
    require(normalize(work/'counter/raw.log')[0]==normalize(work/'fast/raw.log')[0],'counter changed work')
    numbers=('patches','movers','started','trials','fallbacks','limits','packets','rounds','uncertain','missing')
    data=passive['probe'].split()
    require(data[0]=='atlas','missing passive study')
    counts=dict(zip(numbers,map(int,data[1:]),strict=True))
    prior=load(HERE/'p1-atlas.json')['full']
    for k,v in [('patches','patches'),('movers','hotmoves'),('trials','hottrials'),('packets','groups8'),('rounds','rounds8')]:
        require(counts[k]==prior[v],'work model '+k)
    require(not counts['uncertain'] and counts['missing']==counts['fallbacks']==prior['patches']-prior['hot'],'fallback proof')
    info.update(passive=passive,coverage=counts)
    for name,source in [('W',work),('S',plus)]:
        h=held_out(output/name,source)
        raw=normalize(source/'fast/raw.log')[0]
        require(all(t[:8]==r[:8] and t[11:]==r[11:] and int(t[8])==int(t[9])+int(t[10])
                for t,r in zip(raw,original,strict=True)),'wrong coverage')
        windows={}
        for tag,w in WINDOWS.items():
            windows[tag]=dict(original=sum(int(u[8]) for u in original[w]),actual=sum(int(u[8]) for u in raw[w]),
                 full=sum(int(u[10]) for u in raw[w]),scalar=sum(int(u[9]) for u in raw[w]))
        info[name]=dict(independent=h,counts=windows,build=check_image(source))
    info.update(end=utc())
    (output/'atlas-checks.json').write_text(json.dumps(info,sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('work','plus','out','base'):p.add_argument(n,type=Path)
    a=p.parse_args()
    check(a.work.resolve(),a.plus.resolve(),a.out.resolve(),a.base.resolve())
