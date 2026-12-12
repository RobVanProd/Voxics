#!/usr/bin/env python3
"""Qualify the atlas's accepted results against scalar words on adversarial data."""
import argparse,json,os
from pathlib import Path
import subprocess as sp
from jobs import utc
from clocks import HERE,sha,require
from lattice import BINARY_O
from atlas_checks import check_image


def main(src,d,asan):
    d.mkdir(parents=True)
    data=check_image(src)
    for name in ('atlas.hpp','atlas_samples.hpp'):
        require(sha(src/'src'/name)==sha(HERE/name),'changed header '+name)
    prog=HERE/'atlas_challenge.cpp'
    flags=[*data['flags'],'-fstack-usage']
    flags.remove('-DPRP_ALTERNATIVE_WORK')
    obj=[src/'fast/collision.o',*[src/'build/impact-front'/(key+'.o') for key in BINARY_O]]
    if asan:
        flags.remove('-O3')
        flags+=['-O1','-g1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer',
                '-no-pie','-D_GLIBCXX_ASSERTIONS']
        obj=[src/'src'/(n+'.cpp') for n in ['collision','brickmap','narrowphase_executor','manifold']]
    env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
    r=dict(start=utc(),source=sha(prog),flags=flags,asan=asan)
    exe=d/'challenge'
    sp.run(['g++',*flags,prog,*obj,'-o',exe],check=True,cwd=src)
    s=sp.run([exe],env=env,capture_output=True,text=True)
    print(s.stdout.strip(),s.stderr.strip(),flush=True)
    require(s.returncode==0 and not s.stderr and s.stdout.startswith('samples '),'word challenge')
    r.update(end=utc(),result=s.stdout.strip(),binary=sha(exe))
    (d/'receipt.json').write_text(json.dumps(r,sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('src',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--asan',action='store_true')
    a=p.parse_args()
    main(a.src.resolve(),a.out.resolve(),a.asan)
