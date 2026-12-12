#!/usr/bin/env python3
"""A2 semantic, boundary and new stale-receiver challenges against all W1 images."""
from receiver_checks import *
import hashlib

# Original exercise misses most eligible sizes. Keep it as one control and
# drive changed geometry through the same live receiver in a second one.
EXTRA=r'''
    unsigned calls=0,miss=0,inside=0,outside=0,edits=0,refills=0,rounds=0,top=0;
    for(int side=2;side<=6;++side) {
        const double h=std::array<double,5>{.0625,.1,.03,.075,.125}[side-2];
        IVec3 dims{side,side,side};
        BrickMap ma(dims,h),mb(dims,h);
        for(int x=0;x<side;++x)for(int y=0;y<side;++y)for(int z=0;z<side;++z) {
            ma.setVoxel({x,y,z},1);mb.setVoxel({x,y,z},1);
        }
        CollisionShape a(ma),b(mb);
        for(int version=0;version<6;++version) {
            if(version==4) {
                BrickMap huge({7,2,3},h);
                for(int x=0;x<7;++x)for(int z=0;z<3;++z)huge.setVoxel({x,0,z},1);
                b.rebuild(huge);++refills;
            } else if(version) {
                for(int x=0;x<side;++x)for(int y=0;y<side;++y)for(int z=0;z<side;++z) {
                    bool remove=version==1?(x+y+z)%3==0:version==2?x&&y&&z&&x+1<side&&y+1<side&&z+1<side:
                                version==3?x+y+z>side+1:version==5?false:bool(rng()%2);
                    mb.setVoxel({x,y,z},remove?0:1);
                }
                b.rebuild(mb);++edits;
            }
            for(int n=0;n<96;++n) {
                const auto spin=n%5?axisAngle({1,-1,2},rng.centered()*.18):Quat{};
                const double k=n%8;
                const double edge=side*h;
                const double level=k==0?edge*3:k==1?edge:k==2?std::nextafter(edge,INFINITY):
                     k==3?std::nextafter(edge,-INFINITY):edge-h*(.23+.32*rng.centered());
                const double dx=n%3?rng.centered()*h:0, dz=n%2?rng.centered()*h:0;
                const Transform base=n%4?Transform{}:Transform{{1.25,-9,13},axisAngle({-1,3,1},.075)};
                const Transform tb{base.apply({dx,level,dz}),base.rotation*spin};
                const int mode=n%11==0?FE_DOWNWARD:n%13==0?FE_UPWARD:FE_TONEAREST;
                demand(std::fesetround(mode)==0,"rounding unavailable");rounds+=mode!=FE_TONEAREST;
                const double margin=n%3==0?0:(n%3==1?.05:1.05)*h;
                for(bool rev:{false,true}) {
                    CollisionBodyView va{&a,base},vb{&b,tb};
                    NarrowphaseStats stats{};
                    std::vector<Contact> w;
                    const auto result=audit.snapshot(stats,w,[&]{
                        return collide(rev?vb:va,rev?va:vb,margin,stats,std::min(.05*h,margin),RAW_PTR,nullptr);
                    });
                    ++calls;miss+=!stats.candidate_contacts;
                    if(k==0)demand(!stats.candidate_contacts && !result.count,"far control");
                    for(unsigned j=0;j<result.count;++j) {
                        if(result.contacts[j].separation<0)++inside;else ++outside;
                    }
                    if(result.count==8)++top;
                }
                demand(std::fesetround(FE_TONEAREST)==0,"round reset");
            }
        }
    }
    demand(calls==5760 && miss && inside && outside && edits==20 && refills==5 && rounds && top,"coverage");
    std::cout<<"extra "<<calls<<" miss "<<miss<<" penetration_rows "<<inside<<" separating_rows "<<outside
             <<" edits "<<edits<<" ineligible "<<refills<<" rounding_pairs "<<2*rounds<<" cap "<<top<<'\n';
'''


def tests():
    initial=(COLS/'pair_falsify.cpp').read_text()
    no=once(initial,'.05*h,&w,hints);','.05*h,nullptr,hints);')
    no=once(no,'if(!reverse)hist.previous=m;','demand(w.empty(),"unexpected raw");if(!reverse)hist.previous=m;')
    out=dict(contacts=initial,suppressed=no)
    for n,ptr in [('dense','&w'),('hidden','nullptr')]:
        p=initial.index('    for(int i=0;i<6;++i) {',initial.index('int main('))
        q=initial.index('    audit.ties(rng);',p)
        out[n]='#include <cfenv>\n'+initial[:p]+EXTRA.replace('RAW_PTR',ptr)+initial[q:]
    return out


def build_and_run(dest,d,extra=''):
    previous=load(ROOT/'reports/prp02/r7c-address.json')['checks']
    result={}
    for tag,txt in tests().items():
        prefix=dest/tag
        compiler=['g++',*FLAGS,'-I'+str(COLS),'-c',dest/(tag+'.cpp'),'-o',prefix.with_suffix('.o')]
        if not prefix.with_suffix('.o').exists():
            prefix.with_suffix('.cpp').write_text(txt)
            sp.run(compiler,cwd=ROOT,check=True)
        require(prefix.with_suffix('.cpp').read_text()==txt,'challenge changed')
        exe=dest/(tag+'-'+d.name+extra)
        out=exe.with_suffix('.bin')
        sp.run(['g++',*FLAGS,prefix.with_suffix('.o'),obj(d),*OBJ,'-o',exe],cwd=ROOT,check=True)
        line=sp.check_output([exe,out],cwd=dest,text=True).strip()
        received=digest(out)
        expected=previous[tag] if tag in ('contacts','suppressed') else digest(dest/(tag+'-A.bin'))
        require(received==expected,'adversary '+tag+' '+d.name+' changed '+received)
        result[tag]=dict(driver=sha(prefix.with_suffix('.cpp')),binary=sha(exe),size=out.stat().st_size,
                         output=received,coverage=line)
        print(d.name,tag,utc(),line.splitlines()[0],flush=True)
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path);p.add_argument('output',type=Path)
    p.add_argument('arms',nargs='+',choices=ARMS)
    a=p.parse_args();o=a.output.resolve();o.mkdir(exist_ok=True,parents=True)
    with LOCK.open('a') as f:
        for key in a.arms:
            fcntl.flock(f,fcntl.LOCK_SH)
            d=a.root.resolve()/key
            v=image(d)
            result=dict(start=utc(),image=v,checks=build_and_run(o,d),end=utc())
            with (o/(key+'.json')).open('x') as g:json.dump(result,g,sort_keys=True,indent=2)
            fcntl.flock(f,fcntl.LOCK_UN)
