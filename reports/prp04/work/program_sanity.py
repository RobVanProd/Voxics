#!/usr/bin/env python3
"""Checked W3 nearest-mode replay. This run is excluded from all timing claims."""
from receiver_sanity import SAN
from program_check import *
ARGS=SAN+['-DPRP_ALTERNATIVE_WORK','-DRECORD=0','-Ireports/prp04/work','-ffunction-sections','-fdata-sections']
EXTRA=['-Wl,--gc-sections']


def build_checked(d,out):
    out.mkdir(parents=True)
    start=utc();checked()
    paths={s:ROOT/'src'/(s+'.cpp') for s in ['brickmap','manifold','plane','narrowphase_executor']}
    paths.update(X=d/'X.cpp',work=d/'work.cpp')
    with LOCK.open('a') as g:
        for tag,path in paths.items():
            fcntl.flock(g,fcntl.LOCK_SH)
            sp.run(['g++',*ARGS,'-c',path,'-o',out/(tag+'.o')],cwd=ROOT,check=True)
            print(tag,utc(),flush=True)
            fcntl.flock(g,fcntl.LOCK_UN)
        fcntl.flock(g,fcntl.LOCK_SH)
        sp.run(['g++',*ARGS,*EXTRA,*[out/(k+'.o') for k in paths],'-o',out/'checked'],cwd=ROOT,check=True)
    v=dict(start=start,end=utc(),sources={k:sha(p) for k,p in paths.items()},flags=ARGS,link=EXTRA,
           image=sha(out/'checked'),reference=check(d))
    with (out/'build.json').open('x') as f:json.dump(v,f,sort_keys=True,indent=2);f.write('\n')


def test(d,tape,out):
    env=dict(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
    with LOCK.open('a') as g:
        fcntl.flock(g,fcntl.LOCK_SH)
        checked();tape_check(tape)
        image=load(out/'build.json');ref=load(d/'proof.json')
        require(image['image']==sha(out/'checked') and image['reference']==ref['build']==check(d) and
                digest(d/'primary.bin')==ref['program']['sha'],'checked image drift')
        log=out/'raw.log'
        err=out/'raw.err'
        start=utc()
        with log.open('x') as f,err.open('x') as e:
            p=sp.run([out/'checked',tape,'raw',d/'primary.bin'],env={**os.environ,**env},cwd=out,stdout=f,stderr=e)
        stop=utc()
        require(p.returncode==0,'checked driver failed')
        received=counts(err.read_text())
        table,ns=normalize(log)
        require(table==normalize(d/'X-raw.log')[0] and received==ref['runs']['X-raw']['capture'],
                'changed work or diagnostics')
        data=dict(start=start,end=stop,build=image,code=p.returncode,env=env,log=sha(log),stderr=err.read_text(),
                  compared=len(table),counts=received,program=ref['program'],tapes=PINS)
        with (out/'program-sanity.json').open('x') as f:json.dump(data,f,sort_keys=True,indent=2);f.write('\n')
        print('checked',start,stop,len(table))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path);p.add_argument('out',type=Path)
    p.add_argument('--test',type=Path)
    a=p.parse_args()
    if a.test:test(a.build.resolve(),a.test.resolve(),a.out.resolve())
    else:build_checked(a.build.resolve(),a.out.resolve())
