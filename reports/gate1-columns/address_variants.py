#!/usr/bin/env python3
"""Check portable address reuse against exact fractions and frozen R4B work."""
import argparse
from pathlib import Path
import json
import subprocess
from pair_capture import ROOT,HERE,FLAGS,replace,require
from pair_matrix import matrix,parse
from pair_exact import link
from pair_transfer import transfer
from alias_variants import test
from pair_report import sha,PINS
from spatial_census import BASE,TAPE

ORDER=("base","bias","cell","brick")
TRAIL="""
struct Trail {
    Vec3 cell;
    const std::int8_t* base{};
};
"""
BIAS="""        const auto unpack=[](double x) {
            constexpr double bias=0x1.8p52;
            const double shifted=bias+x,nearest=shifted-bias;
            const int i=static_cast<int>(std::bit_cast<std::int64_t>(shifted)-std::bit_cast<std::int64_t>(bias));
            const int lower=x<nearest;
            struct Part {int cell;double fraction;};
            return Part{i-lower,x-(nearest-double(lower))};
        };
        const auto sx=unpack(u.x),sy=unpack(u.y),sz=unpack(u.z);
        const IVec3 cell{sx.cell,sy.cell,sz.cell};"""


def generate(txt,mode):
    cell="        const IVec3 cell{integer(u.x),integer(u.y),integer(u.z)};"
    base="        const auto* base=nodes.data()+(cell.x&7)+2+12*((cell.y&7)+2+12*((cell.z&7)+2));"
    fraction="        const Vec3 f{u.x-cell.x,u.y-cell.y,u.z-cell.z};"
    start=txt.index(cell)
    end=txt.index("        double value=0;",start)
    path=txt[start:end]
    before=txt[:start]
    after=txt[end:]
    if mode=="bias":
        return before+replace(replace(path,cell,BIAS),fraction,"        const Vec3 f{sx.fraction,sy.fraction,sz.fraction};")+after
    if mode=="cell":
        before=replace(before,"template<class Bricks>",TRAIL+"\ntemplate<class Bricks>")
        before=replace(before,"Trial scalar(Vec3 p,NarrowphaseStats& stats,F&& fallback)const",
                       "Trial scalar(Vec3 p,NarrowphaseStats& stats,F&& fallback,Trail* trail=nullptr)const")
        begin="""        const std::int8_t* base=trail?trail->base:nullptr;
        Vec3 f=base?u-trail->cell:Vec3{};
        if(!base || !(f.x>=0 && f.x<1 && f.y>=0 && f.y<1 && f.z>=0 && f.z<1)) {
"""
        path=path.replace("const auto* base=nodes","base=nodes")
        path=replace(path,fraction,"""        const Vec3 address{double(cell.x),double(cell.y),double(cell.z)};
        f=u-address;
        if(trail)*trail={address,base};""")
        path=begin+"".join("    "+q+"\n"for q in path.splitlines())+"        }\n"
        txt=before+path+after
        anchor="            auto best=field.slope(best_point,seed,stats,query);"
        txt=replace(txt,anchor,anchor+"\n            fixed_work::Trail trail{};")
        mark="                    const auto q=field.scalar(point,stats,scalar_query);"
        return replace(txt,mark,mark.replace("_query);","_query,&trail);"))
    if mode=="brick":
        before=replace(before,"    bool eligible;","""    bool eligible;
    mutable IVec3 last{-1,-1,-1};
    mutable const std::int8_t* owner{};""")
        i=path.index("        if(b.x>=table.x")
        j=path.index(base)
        hit=path[i:j]
        block="        if(b!=last){\n"+"".join("    "+q+"\n"for q in hit.splitlines())+"""            owner=nodes.data();
            last=b;
        }
"""
        return before+path[:i]+block+path[j:].replace("base=nodes.data()+","base=owner+")+after
    require(mode=="base","bad variant")
    return txt


def build(d):
    d.mkdir(parents=True)
    require(sha(BASE/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "expected lookup")
    src=(BASE/"collision.cpp").read_text()
    for mode in ORDER:
        p=d/mode
        text=generate(src,mode)
        link(p,text if mode!="base" else None,BASE)
        check=(HERE/"address_probe.cpp").read_text()
        setup="fixed_work::Trail trail{};" if mode=="cell" else ""
        probe="field.scalar(p,stats,fallback"+(",&trail)"if mode=="cell"else ")")
        test_src=text[:text.index('#include "sample_alias.hpp"')]+check
        (p/"test.cpp").write_text(test_src.replace("R7_ADDRESS_SETUP",setup).replace("R7_ADDRESS_TEST",probe))
        subprocess.run([*FLAGS,p/"test.cpp","-o",p/"test"],check=True,cwd=ROOT)
        data=subprocess.check_output([p/"test"],text=True)
        (p/"addresses.out").write_text(data)
        print(mode,data.strip(),flush=True)
        if mode=="base":ref=data
        require(data==ref,"test counts")


def check(d):
    require(all(sha(TAPE/(k+".bin"))==v for k,v in PINS.items()),"tape")
    for mode in ORDER:
        p=d/mode
        with (p/"raw.out").open("x")as f:
            if mode=="base":f.write((BASE/"raw.out").read_text())
            else:subprocess.run([p/"run",TAPE,"raw"],check=True,stdout=f)
        print(mode,"raw",flush=True)
    transfer(d,ORDER)
    test(d,ORDER)


def measure(d):
    matrix(d,TAPE,ORDER,2)


def report(d):
    results={}
    base=parse(BASE/"raw.out")
    for mode in ORDER:
        p=d/mode
        info=dict(contacts=sha(p/"challenge.bin"),suppressed=sha(p/"no_raw.bin"),address_tests=(p/"addresses.out").read_text().strip())
        if mode=="base":reference=info
        require(info==reference,"differential checks")
        elapsed=[]
        for file in ("raw.out","measure1.out","measure2.out"):
            rows=parse(p/file)
            for a,b in zip(base,rows,strict=True):
                require(all(x==b[k]for k,x in a.items()if k not in ("sdf_ns","plane_ns")),"work")
            if file!="raw.out":
                elapsed.append(dict(all=sum(r["sdf_ns"]for r in rows),crowded=sum(r["sdf_ns"]for r in rows[35:65])))
        if mode=="base":ref=elapsed
        ratios={k:[round(a[k]/b[k],6)for a,b in zip(elapsed,ref,strict=True)]for k in ("all","crowded")}
        results[mode]=dict(source=sha(p/"collision.cpp"),binary=sha(p/"run"),ns=elapsed,paired=ratios,
                           passes=max(ratios["all"])<=.97 and max(ratios["crowded"])<=1.)
    print(json.dumps(dict(scope="SDF calls only; no World.",checks=info,arms=results),allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=["build","check","measure","report"])
    p.add_argument("folder",type=Path)
    a=p.parse_args()
    globals()[a.action](a.folder.resolve())
