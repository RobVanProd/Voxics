#!/usr/bin/env python3
"""Projection isolation: no new query is used by World::step."""
import argparse
from pathlib import Path
import subprocess

from pair_capture import FLAGS, HERE, ROOT, require, replace
from pair_detached import kernel
from pair_report import sha

BASE=["alias","table","select","address","central","patch"]
COLLISION_PIN="78a44eef661f102639a45c1c0dc1396a34b3f84631678c30c784c09fea183bff"
MANIFOLD_PIN="0ec85f508e6cc2a6d198333ef27017e4de147468d46cf85edafe9985296ca9c4"

SINGLE=r"""    // Strict fast path: the radius ball touches just one half-grid
    // plane, in the interior of one tile. Use exactly the certified tile
    // from the existing cache; don't infer an exposed face from occupancy.
    const auto isolated=[&]() {
        const unsigned bits=unsigned(last[0]-first[0]==4)
            |(unsigned(last[1]-first[1]==4)<<1)|(unsigned(last[2]-first[2]==4)<<2);
        if(!std::has_single_bit(bits))return false;
        const unsigned axis=std::countr_zero(bits),u=(axis+1)%3,v=(axis+2)%3;
        if(last[u]-first[u]!=3 || last[v]-first[v]!=3)return false;
        for(unsigned i=0;i<3;++i) {
            const double lo=(first[i]+1)*field_spacing_-p[i];
            const double hi=(last[i]-1)*field_spacing_-p[i];
            if(!(lo<0 && hi>0 && lo*lo>radius_squared && hi*hi>radius_squared))return false;
        }
        const int plane=first[axis]+2,j=first[u]+1,k=first[v]+1;
        Vec3 point=p;point[axis]=plane*field_spacing_;
        const double d2=lengthSquared(point-p);
        if(!(d2>0 && d2<=radius_squared))return false;
        const auto& planes=projection_planes_[axis];
        const auto pi=std::lower_bound(planes.begin(),planes.end(),plane,
            [](const ProjectionPlane& e,int a){return e.plane<a;});
        if(pi==planes.end() || pi->plane!=plane)return false;
        const auto& tiles=projection_tiles_[axis];
        const auto begin=tiles.begin()+static_cast<std::ptrdiff_t>(pi->first);
        const auto end=begin+static_cast<std::ptrdiff_t>(pi->count);
        const auto it=std::lower_bound(begin,end,std::pair{j,k},[](const ProjectionTile& e,auto key){
            return e.j<key.first || (e.j==key.first && e.k<key.second);
        });
        if(it==end || it->j!=j || it->k!=k || it->kind!=ProjectionTileKind::Boundary)return false;
        ++result.projection_face_tests;
        closest=point;best_squared=d2;found=true;
        return true;
    };
    if(!isolated())
"""

AXIAL=r"""    // A strictly axial ray visits one boundary sequence. Still sample
    // the snapped crossing, inspect the next open interval, and separately
    // check the emitted point unless it has exactly the crossing words.
    const auto axial=[&]() {
        const unsigned bits=unsigned(normal.x!=0)|(unsigned(normal.y!=0)<<1)|(unsigned(normal.z!=0)<<2);
        if(!std::has_single_bit(bits))return false;
        const unsigned i=std::countr_zero(bits);
        const int sign=normal[i]>0?1:-1;
        const double coordinate=p[i]/field_spacing_;
        int boundary=sign>0?static_cast<int>(std::floor(coordinate))+1
                           :static_cast<int>(std::ceil(coordinate))-1;
        double t=(boundary*field_spacing_-p[i])/normal[i];
        if(t<=0) {
            boundary+=sign;
            t=(boundary*field_spacing_-p[i])/normal[i];
        }
        const double limit=reliable_band_voxels*h_,zero=1e-12*h_;
        if(!(t>0 && t<=limit && std::abs(distance-t)<=tolerance))return false;
        Vec3 cross=p+normal*t;
        cross[i]=boundary*field_spacing_;
        const double end=std::min(limit,((boundary+sign)*field_spacing_-p[i])/normal[i]);
        if(!(end>t))return false;
        const auto on=probe(cross);
        if(!scalar_available(on) || !(std::abs(on.field_value)<=zero))return false;
        const auto after=probe(p+normal*((t+end)*0.5));
        if(!scalar_available(after) || !(after.field_value>zero))return false;
        const Vec3 emitted=p+normal*distance;
        if(!fixed_work::SampleAliases::identical(emitted,cross)) {
            const auto q=probe(emitted);
            if(!scalar_available(q) || !(std::abs(q.field_value)<=tolerance))return false;
        }
        return true;
    };
"""

COMPACT=r"""    struct SignedProbe {double field_value;SdfStatus status;};
    const auto probe=[&](Vec3 point) -> SignedProbe {
        // Same address checks and same z,y,x scalar summation. The interior
        // exit logic consumes availability and value, never a slope.
        const Vec3 u=point/field_spacing_;
        if(u.x>=-16 && u.y>=-16 && u.z>=-16 && u.x<=2*dimensions_.x+32 &&
           u.y<=2*dimensions_.y+32 && u.z<=2*dimensions_.z+32) {
            const IVec3 c{hotFloor(u.x),hotFloor(u.y),hotFloor(u.z)};
            const IVec3 b{(c.x>>3)+2,(c.y>>3)+2,(c.z>>3)+2};
            if(b.x<table_dimensions_.x && b.y<table_dimensions_.y && b.z<table_dimensions_.z) {
                const auto id=sdf_table_[index3(b,table_dimensions_)];
                if(id>=0) {
                    const auto& nodes=sdf_bricks_[static_cast<std::size_t>(id)].values;
                    const auto* base=nodes.data()+(c.x&7)+2+12*((c.y&7)+2+12*((c.z&7)+2));
                    const Vec3 f{u.x-c.x,u.y-c.y,u.z-c.z};
                    double v=0;
                    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                        const double w=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
                        v+=w*base[x+12*y+144*z];
                    }
                    v*=.25*h_;
                    ++result.field_probes;++result.projection_probes;++result.scalar_field_probes;
                    if(v>-16*h_+1e-12*h_ && v<16*h_-1e-12*h_)return {v,SdfStatus::Valid};
                    const auto q=evaluateField(point);
                    result.field_probes+=q.field_probes;result.projection_probes+=q.field_probes;
                    result.scalar_field_probes+=q.scalar_field_probes;
                    result.full_field_probes+=q.full_field_probes;
                    return {q.field_value,q.status};
                }
            }
        }
        const auto q=evaluateScalar(point);
        result.field_probes+=q.field_probes;result.projection_probes+=q.field_probes;
        result.scalar_field_probes+=q.scalar_field_probes;
        result.full_field_probes+=q.full_field_probes;
        return {q.field_value,q.status};
    };
"""

def isolated(text):
    anchor="    bool found=false;\n    for(unsigned axis=0;axis<3;++axis) {"
    return "#include <bit>\n"+replace(text,anchor,"    bool found=false;\n"+SINGLE+
                                      "    for(unsigned axis=0;axis<3;++axis) {")


def axial(text):
    i=text.index("    SdfQuery verification_input=raw;")
    j=text.index("    result.normal_local=normal;",i)
    fallback="\n".join("    "+line for line in text[i:j].splitlines())
    return ("#include <bit>\n"+text[:i]+AXIAL+"    if(!axial()) {\n"+fallback+"\n    }\n"+text[j:])


def compact(text):
    i=text.index("SdfQuery CollisionShape::traceFirstExit")
    j=text.index("SdfQuery CollisionShape::querySdf")
    code=text[i:j]
    old="""    const auto probe=[&](Vec3 point) {
        const SdfQuery q=evaluateScalar(point);
        result.field_probes+=q.field_probes;result.projection_probes+=q.field_probes;
        result.scalar_field_probes+=q.scalar_field_probes;
        result.full_field_probes+=q.full_field_probes;
        return q;
    };
"""
    require(code.count(old)==2,"both exiting scalar probes")
    code=code.replace(old,COMPACT).replace("const auto scalar_available=[](const SdfQuery&",
                                            "const auto scalar_available=[](const SignedProbe&")
    for name in ("after","at_boundary","boundary"):
        code=replace(code,"const SdfQuery "+name+"=probe(","const auto "+name+"=probe(")
    return text[:i]+code+text[j:]


def link(folder,collision,base,manifold=None,isa=()):
    folder.mkdir(parents=True)
    for name,source in (("collision",collision),("manifold",manifold)):
        inp=folder/(name+".cpp")
        obj=folder/(name+".o")
        if source is None:
            inp.write_bytes((base/inp.name).read_bytes())
            obj.write_bytes((base/obj.name).read_bytes())
        else:
            inp.write_text(source)
            subprocess.run([*FLAGS,*isa,"-c",inp,"-o",obj],cwd=ROOT,check=True)
    objects=["build/"+k+".o" for k in ("brickmap","plane","world","narrowphase_executor")]
    subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",HERE/"pair_replay.cpp",folder/"collision.o",
                    folder/"manifold.o",*objects,"-o",folder/"run"],cwd=ROOT,check=True)


def variant(base,folder,modes):
    if "base" in modes:
        require(modes==["base"] and base==folder,"base address")
        kernel(folder,BASE)
        return
    require(sha(base/"collision.cpp")==COLLISION_PIN and sha(base/"manifold.cpp")==MANIFOLD_PIN,
            "unrecognized control")
    text=(base/"collision.cpp").read_text()
    if "single" in modes:text=isolated(text)
    if "axial" in modes:text=axial(text)
    if "compact" in modes:text=compact(text)
    link(folder,text,base)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("mode")
    p.add_argument("variants",nargs="+",choices=["base","single","axial","compact"])
    a=p.parse_args()
    variant(a.root.resolve()/"base",a.root.resolve()/a.mode,a.variants)
