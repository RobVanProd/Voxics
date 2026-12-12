#!/usr/bin/env python3
"""Independent sparse native pair controls: same raw words, no-raw and failure cases."""
import argparse
import json
from pathlib import Path
import subprocess as sp
from lattice import COLS,OBJ,BINARY_O,ROOT,sha,load,require
from jobs import once,utc


def run(build,d):
    d.mkdir(parents=True)
    old=load(ROOT/'reports/prp02/r7c-address.json')['checks']
    obj=[OBJ/(k+'.o') for k in BINARY_O]
    flags=['-Iinclude','-Itests','-Isrc','-Ireports/gate1-columns','-DVOXICS_PRP02_FIXED_WORK=1',
           '-DVOXICS_PRP03_IMPACT_FRONT=1','-std=c++20','-DNDEBUG','-O3','-ffp-contract=off','-pthread']
    src=COLS/'pair_falsify.cpp'
    alt=once(src.read_text(),'.05*h,&w,hints);','.05*h,nullptr,hints);')
    alt=once(alt,'if(!reverse)hist.previous=m;','demand(w.empty(),"unexpected raw");if(!reverse)hist.previous=m;')
    (d/'no-raw.cpp').write_text(alt)
    records={'start':utc(),'flags':flags,'modes':{}}
    for mode in ('lower','rank'):
        folder=build/mode
        out=records['modes'][mode]={}
        require(all(sha(folder/k)==v for k,v in load(folder/'reason.json')['inputs'].items()),'source pin')
        sp.run(['g++',*flags,'-include',folder/'lattice.hpp','-c',folder/'queries.cpp',
                '-o',d/(mode+'.o')],cwd=ROOT,check=True)
        for name,source in (('contacts',src),('suppressed',d/'no-raw.cpp')):
            exe=d/(mode+'-'+name)
            sp.run(['g++',*flags,source,d/(mode+'.o'),*obj,'-o',exe],cwd=ROOT,check=True)
            out[name]=dict(stdout=sp.check_output([exe,exe.with_suffix('.bin')],text=True).strip(),
                           result=sha(exe.with_suffix('.bin')),binary=sha(exe))
            require(out[name]['result']==old[name],'archive mismatch '+mode+' '+name)
            print(mode,name,out[name]['stdout'],flush=True)
    records['end']=utc()
    (d/'checks.json').write_text(json.dumps(records,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('out',type=Path)
    a=p.parse_args()
    run(a.build.resolve(),a.out.resolve())
