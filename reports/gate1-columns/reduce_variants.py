#!/usr/bin/env python3
"""Build detached variants of exact SDF manifold reduction, preserving ordered history."""
import argparse
from pathlib import Path
import subprocess

from pair_capture import FLAGS, HERE, ROOT, require, replace
from pair_report import sha
from pair_exact import MANIFOLD_PIN

FAST_BUCKET=r"""    if(finite(n)) {
        // Of the first six directions, choose the first largest absolute
        // component. Among the last eight, matching each sign maximizes
        // each term, hence the rounded sum. Tiny terms can disappear in
        // that sum: greedily clear high sign bits whenever the optimum is
        // still attainable. This retains the first *rounded* maximum.
        constexpr auto d=bucketDirections();
        const double x=std::abs(n.x),y=std::abs(n.y),z=std::abs(n.z);
        unsigned face=n.x<0;
        double best=x;
        if(y>best){face=2+unsigned(n.y<0);best=y;}
        if(z>best){face=4+unsigned(n.z<0);best=z;}
        unsigned signs=4*unsigned(n.x<0)+2*unsigned(n.y<0)+unsigned(n.z<0);
        const double s=dot(n,d[6+signs]);
        if(s<=best)return static_cast<int>(face);
        for(unsigned bit:{4U,2U,1U}) {
            if((signs&bit) && dot(n,d[6+signs-bit])==s)signs-=bit;
        }
        return static_cast<int>(6+signs);
    }
"""

COARSE=r"""            // A hash chooses a starting slot only; compare all fields
            // on hits. Normalize both signs of zero. The coarse key is
            // confined to the bounded run, not the large unordered table.
            const auto word=[](double x) {
                const auto b=std::bit_cast<std::uint64_t>(x);
                return (b<<1)==0?std::uint64_t{}:b;
            };
            const auto& q=contact.local_a;
            const auto h=(word(q.x)^std::rotl(word(q.y),21)^std::rotl(word(q.z),41))*0x9e3779b97f4a7c15ULL;"""

LABELS=r"""    std::array<std::uint8_t,256> small_labels;
    std::vector<std::uint8_t> spill_labels;
    if(candidates.size()>small_labels.size())spill_labels.resize(candidates.size());
    auto* labels=spill_labels.empty()?small_labels.data():spill_labels.data();
"""

GROUPS=r"""    std::array<std::array<std::size_t,3>,14> sizes{};
    for(std::size_t i=0;i<candidates.size();++i) {
        const auto& contact=candidates[i];
        const unsigned category=priorityClass(contact.separation,priority_margin);
        const auto bucket=static_cast<std::size_t>(normalBucket(contact.normal));
        labels[i]=static_cast<std::uint8_t>((bucket<<2)|category);
        ++sizes[bucket][category];++class_counts[category];
    }
    std::array<std::size_t,256> local_order;
    std::vector<std::size_t> spill_order;
    if(candidates.size()>local_order.size())spill_order.resize(candidates.size());
    auto* next=spill_order.empty()?local_order.data():spill_order.data();
    for(auto& g:groups)for(unsigned c=0;c<3;++c) {
        auto& n=sizes[g.bucket][c];
        g.classes[c]=std::span<std::size_t>{next,n};
        next+=n;n=0;
    }
    for(std::size_t i=0;i<candidates.size();++i) {
        const auto bucket=labels[i]>>2,category=labels[i]&3;
        groups[bucket].classes[category][sizes[bucket][category]++]=i;
    }
"""

POINTS=r"""    std::array<std::array<double,2>,256> local_plane;
    std::vector<std::array<double,2>> spill_plane;
    if(candidates.size()>local_plane.size())spill_plane.resize(candidates.size());
    auto* projected=spill_plane.empty()?local_plane.data():spill_plane.data();
"""
TRANSFORM=r"""            // Each candidate belongs to exactly one bucket/class.
            // Its basis uses the immutable first anchor of this bucket,
            // including when later classes add more support points.
            for(auto index:indices) {
                const Vec3 point=ta.apply(candidates[index].local_a);
                projected[index]={dot(point,u),dot(point,v)};
            }
            const auto plane_point=[&](std::size_t index) {
                return Point2{projected[index][0],projected[index][1]};
            };"""

def labels(text, packed):
    text=replace(text,"                          const ManifoldHistory& history) {",
                 "                          const ManifoldHistory& history,const std::uint8_t* labels) {")
    old="normalBucket(candidates[i].normal)"
    require(text.count(old)==2,"exactly two history scans")
    text=text.replace(old,"(labels[i]>>2)")
    text=replace(text,"normalBucket(candidates[index].normal)","(labels[index]>>2)")
    text=replace(text,"priorityClass(candidates[i].separation,base_margin)==category",
                 "unsigned(labels[i]&3)==category")
    text=replace(text,"applyManifoldHistory(out,candidates,ta,stats,priority_margin,*history);",
                 "applyManifoldHistory(out,candidates,ta,stats,priority_margin,*history,labels);")
    text=replace(text,"    struct Group {",LABELS+"    struct Group {")
    if not packed:
        return replace(text,"        groups[static_cast<std::size_t>(normalBucket(contact.normal))].classes[category].push_back(i);",
                       """        const auto bucket=static_cast<std::size_t>(normalBucket(contact.normal));
        labels[i]=static_cast<std::uint8_t>((bucket<<2)|category);
        groups[bucket].classes[category].push_back(i);""")
    text=replace(text,"std::array<std::vector<std::size_t>,3> classes;","std::array<std::span<std::size_t>,3> classes;")
    i=text.index("    for(std::size_t i=0;i<candidates.size();++i) {",text.index("    std::array<Group,14> groups;"))
    j=text.index("    const auto depth_order=",i)
    text="#include <span>\n"+text[:i]+GROUPS+text[j:]
    return replace(text,"        std::vector<Group*> active;", """        struct Active {
            std::array<Group*,14> data;
            unsigned n{};
            void push_back(Group* g){data[n++]=g;}
            Group** begin(){return data.data();}
            Group** end(){return data.data()+n;}
        } active;""")


def source(text,modes):
    if "bucket" in modes:
        text=replace(text,"int normalBucket(Vec3 n) {","int normalBucket(Vec3 n) {\n"+FAST_BUCKET)
    if "coarse" in modes:
        text=replace(text,"            const auto h=geometryHash(contact)*0x9e3779b97f4a7c15ULL;",COARSE)
    if "labels" in modes or "groups" in modes:
        text=labels(text,"groups" in modes)
    if "points" in modes:
        text=replace(text,"    std::array<bool,14> represented{};",POINTS+"    std::array<bool,14> represented{};")
        text=replace(text,"""            const auto plane_point=[&](std::size_t index) {
                const Vec3 point=ta.apply(candidates[index].local_a);
                return Point2{dot(point,u),dot(point,v)};
            };""",TRANSFORM)
    return text


def prepare(root):
    root.mkdir(parents=True,exist_ok=True)
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic","-c",HERE/"reduce_replay.cpp",
                    "-o",root/"reducer.o"],cwd=ROOT,check=True)


def build(root,base,target,modes):
    require(sha(base/"manifold.cpp")==MANIFOLD_PIN,"wrong reducer reference")
    folder=root/target
    folder.mkdir(parents=True)
    path=folder/"manifold.cpp"
    path.write_text(source((base/"manifold.cpp").read_text(),modes))
    subprocess.run([*FLAGS,"-Wall","-Wextra","-Wpedantic","-c",path,"-o",folder/"manifold.o"],
                   cwd=ROOT,check=True)
    subprocess.run(["c++",root/"reducer.o",folder/"manifold.o","-o",folder/"reduce"],cwd=ROOT,check=True)
    for name in ["collision.o","collision.cpp"]:
        (folder/name).write_bytes((base/name).read_bytes())


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("variant")
    parser.add_argument("modes",nargs="*")
    parser.add_argument("--base",type=Path,default=Path("build/r5h/base"))
    args=parser.parse_args()
    if args.variant=="prepare":
        prepare(args.root.resolve())
    else:
        require(set(args.modes)<={"bucket","coarse","labels","groups","points"},"unknown mode")
        build(args.root.resolve(),args.base.resolve(),args.variant,args.modes)
