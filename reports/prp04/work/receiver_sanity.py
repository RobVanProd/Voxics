#!/usr/bin/env python3
"""Compare checked W1 D to checked A and record every release discrepancy."""
from receiver_falsify import *

SAN=[x for x in FLAGS if x!='-O3']+['-O1','-g1','-D_GLIBCXX_ASSERTIONS','-fno-sanitize-recover=all',
                                   '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie',
                                   '-DW1_TRACE=0','-Isrc','-Isrc/research/fixed','-Ireports/gate1-columns']


def audit(build,out,reuse=None):
    checked()
    start=utc()
    receipts=load(DIR/'receiver-ready.json')
    sanitizer=dict(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
    for arm in 'AD':
        require(image(build/arm)==receipts['arms'][arm]['exact']['build'],'unfrozen candidate')
    out.mkdir(parents=True)
    common=['brickmap','manifold','narrowphase_executor']
    sources={k:ROOT/'src'/(k+'.cpp') for k in common}
    for k,v in tests().items():
        sources[k]=out/(k+'.cpp')
        sources[k].write_text(v)
    sources.update(A=ROOT/'src/collision.cpp',D=build/'D/collision.cpp')
    r=dict(start=start,flags=SAN,environment=sanitizer,sources={k:sha(p) for k,p in sources.items()},images={})
    with LOCK.open('a') as f:
        for k,p in sources.items():
            if reuse:
                if k in tests():require(p.read_text()==(reuse/p.name).read_text(),'different tests')
                continue
            fcntl.flock(f,fcntl.LOCK_SH)
            sp.run(['g++',*SAN,'-c',p,'-o',out/(k+'.o')],cwd=ROOT,check=True)
            fcntl.flock(f,fcntl.LOCK_UN)
            print(k,utc(),flush=True)
        objects=out if not reuse else reuse
        r['objects']={k:sha(objects/(k+'.o')) for k in sources}
        for arm in 'AD':
            for tag in tests():
                name=tag+'-'+arm
                exe=out/name
                dst=exe.with_suffix('.bin')
                fcntl.flock(f,fcntl.LOCK_SH)
                sp.run(['g++',*SAN,*[objects/(s+'.o') for s in (tag,arm,*common)],'-o',exe],cwd=ROOT,check=True)
                p=sp.run([exe,dst],stdout=sp.PIPE,stderr=sp.PIPE,env={**os.environ,**sanitizer},text=True)
                fcntl.flock(f,fcntl.LOCK_UN)
                result=digest(dst) if dst.exists() else None
                x=receipts['arms'][arm]['adversary']['checks'][tag]
                require(not p.returncode and not p.stderr and result is not None,
                        name+' failed '+repr((p.returncode,p.stderr[:800],result,x['output'])))
                r['images'][name]=dict(image=sha(exe),stdout=p.stdout.strip(),binary_output=result,stderr=p.stderr,
                                      exit=p.returncode,end=utc(),release_output_matches=result==x['output'],
                                      release_coverage_matches=p.stdout.strip()==x['coverage'],size=dst.stat().st_size)
                print(name,utc(),flush=True)
    for tag in tests():
        a,b=[r['images'][tag+'-'+arm] for arm in 'AD']
        require(all(a[k]==b[k] for k in ('binary_output','stdout','stderr','exit','size')),'checked A/D mismatch: '+tag)
    r['end']=utc()
    with (out/'checks.json').open('x') as g:json.dump(r,g,sort_keys=True,indent=2);g.write('\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--reuse',type=Path)
    a=p.parse_args()
    audit(a.build.resolve(),a.out.resolve(),a.reuse.resolve() if a.reuse else None)
