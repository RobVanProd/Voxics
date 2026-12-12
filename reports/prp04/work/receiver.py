#!/usr/bin/env python3
"""Generate detached W1 variants from the pinned A2 translation unit. No live switch."""
from observe import ROOT,A2,FLAGS,OBJ,COLS,DIR,sha,once,sp,require,checked,utc,Path,load,json,LOCK,fcntl
import argparse
from lattice_clock import normalize

ARMS=('A','B','C','D')
CACHE=(ROOT/'src/research/fixed/exit_cell.hpp').read_text()
CODE=(ROOT/'src/collision.cpp').read_text()
PREFIX='''
#if W1_TRACE
#include <cstdio>
namespace w1 {
struct Counts {
    unsigned long long tests{},hits{},virtuals{},finals{},packed{},accepted{},declines{},cells{},maps{},memory{},bytes{};
    ~Counts(){std::fprintf(stderr,"counts %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu\\n",
        tests,hits,virtuals,finals,packed,accepted,declines,cells,maps,memory,bytes);}
};
inline Counts counts;
}
#define W1_STAT(k,n) ::w1::counts.k+=(n)
#else
#define W1_STAT(k,n) ((void)0)
#endif
'''
REBUILD='''
    // Six spare bits on an immutable valid atlas cell. Same boundary tile,
    // same halo and sign predicates as the scalar exit proof. If the cell
    // is ineligible, or its certificate is not present, execute A2 instead.
    if(bank_.size()==4096) {
        W1_STAT(maps,1);
        const auto cached=[&](unsigned i,int plane,int j,int k){return hasBoundaryTile(i,plane,j,k);};
        for(int z=0;z<2*dimensions_.z;++z)for(int y=0;y<2*dimensions_.y;++y)
            for(int x=0;x<2*dimensions_.x;++x){
                IVec3 c{x,y,z};
                auto& word=bank_[std::size_t(819+x+16*y+256*z)];
                if(!(word&atlas::validBit))continue;
                // Only cells incident to a zero face can succeed. Early test of
                // a nonzero node is optional: the full certificate still runs.
                for(unsigned i=0;i<3;++i)for(int sign:{-1,1}) {
                    const int plane=c[i]+(sign>0);
                    if(fixed_work::certified(c,i,sign,plane,table_dimensions_,sdf_bricks_,sdf_table_,cached)){
                        word|=std::uint64_t{1}<<(56+2*i+unsigned(sign>0));
                        W1_STAT(cells,1);
                    }
                }
            }
    }
    W1_STAT(memory,memoryBytes());
'''
FAST='''
    ++attempts;
    W1_STAT(tests,1);
    // The tests above bound all coordinates to this atlas when present.
    // Only the geometry half is cached; every p/n test runs unchanged.
    bool proved=false;
    if(words.size()==4096) {
        auto word=words[std::size_t(819+c.x+16*c.y+256*c.z)];
        proved=bool((word>>(56+2*i+unsigned(sign>0)))&1);
        if(proved)W1_STAT(hits,1);
    }
    if(!proved && !certified(c,i,sign,plane,table,bricks,owners,cached))return false;
'''
QUEUE='''
        // The final projection always starts at relative.apply(position),
        // never at the rounded endpoint used by the minimizer. A mask miss
        // invokes A2's scalar query at that exact point. An uncertified
        // receiver never stages such lookups.
        std::array<SurfaceSample,8> staged{};
        atlas::Samples packet;
        const auto drain=[&] {
            if(!packet.size)return;
            const auto active=atlas::sample(packet,grid.bank_,grid.h_,grid.field_spacing_);
            W1_STAT(packed,packet.size);
            stats.sdf_queries+=packet.size;stats.full_field_probes+=packet.size;
            for(unsigned j=0;j<packet.size;++j) {
                const auto p=packet.at(j);
                if(active&(1u<<j)) { W1_STAT(accepted,1); emit(staged[j],p,packet.get(j)); }
                else { W1_STAT(declines,1); emit(staged[j],p,query(p)); }
            }
            packet.size=0;
        };
        W1_STAT(bytes,sizeof(staged)+sizeof(packet));
'''
COPY='''
        // A2 already identifies these aliases. The earlier row is guaranteed
        // to win only when its numeric feature is smaller. The raw output
        // remains ordered and complete, including aliases, if requested.
        const auto copy_known=[&](Vec3 position,std::uint64_t key,std::uint64_t id,std::uint8_t mask) {
            const auto entry=aliases.index[key&(fixed_work::SampleAliases::slots-1)];
            if(!entry || (entry>>24)!=mask)return false;
            const auto slot=(entry&fixed_work::SampleAliases::limit)-1;
            const auto& old=candidates[slot];
            if(!fixed_work::SampleAliases::identical(reverse?old.local_b:old.local_a,position))return false;
            const auto name=id|(reverse?(std::uint64_t{1}<<63):0);
            const bool prior=old.feature_id<name;
            if(!prior || candidates_out) {
                W1_DRAIN
                // Draining may reallocate the vector: look the original up again.
                auto alias=candidates[slot];alias.feature_id=name;
                if(candidates_out)audit.push_back(alias);
                if(!prior)candidates.push_back(alias);
            }
            if(prior){++virtual_rows;W1_STAT(virtuals,1);}
            return true;
        };
'''


def source(arm):
    require(arm in ARMS,'unknown arm')
    if arm=='A':return CODE,CACHE
    a=CACHE.index('    const auto base=[&]')
    b=CACHE.index('    out=raw;',a)
    cert='''template<class Bricks,class Lookup>
inline bool certified(IVec3 c,unsigned i,int sign,int plane,const IVec3& table,
                      const Bricks& bricks,const std::vector<std::int32_t>& owners,Lookup&& cached) {
    const unsigned u=(i+1)%3,v=(i+2)%3;
'''+once(CACHE[a:b],'    ++attempts;','')+'''    return true;
}

'''
    k='template<class Bricks, class Lookup>\ninline bool exitCell'
    cache=once(CACHE[:a]+FAST+CACHE[b:],k,cert+k)
    cache=once(cache,'unsigned& attempts) {','unsigned& attempts,const std::vector<std::uint64_t>& words) {')
    c=once(CODE,'#include "research/fixed/exit_cell.hpp"','#include "compiled.hpp"')
    c=once(c,'sdf_table_,cached,attempted))','sdf_table_,cached,attempted,bank_))')
    k='h_>=0x1p-16 && h_<=0x1p16 && nearest_binary64_field_ && atlas::supported());'
    c=once(c,k,k+REBUILD)
    if arm in ('C','D'):
        q=arm=='D'
        c=once(c,'    candidates.reserve(64);','''    candidates.reserve(64);
    std::vector<Contact> audit;
    if(candidates_out)audit.reserve(64);
    std::uint64_t virtual_rows=0;''')
        c=once(c,'            candidates.push_back(contact);','''            candidates.push_back(contact);
            if(candidates_out)audit.push_back(contact);''')
        k='        const auto consume=[&](const SurfacePatch& patch'
        c=once(c,k,(QUEUE if q else '')+COPY.replace('W1_DRAIN','drain();' if q else '')+k)
        for id in ('key','patch.feature_id'):
            c=once(c,'aliases.copy(candidates,reverse,position,'+id+',id,mask))return;',
                   'copy_known(position,'+id+',id,mask))return;')
        c=once(c,'    stats.candidate_contacts+=candidates.size();\n    if(candidates_out)*candidates_out=candidates;',
        '''    stats.candidate_contacts+=candidates.size()+virtual_rows;
    stats.duplicate_contacts+=virtual_rows;
    if(candidates_out)*candidates_out=audit;''')
        k='            emit({position,id,mask},target_point,query(target_point));'
        if q:
            c=once(c,k,'''            W1_STAT(finals,1);
            if(can_sample) {
                auto& s=staged[packet.size];s={position,id,mask};
                packet.add(s,target_point);
                if(packet.size==8)drain();
            } else emit({position,id,mask},target_point,query(target_point));''')
            c=once(c,'        flush();\n#else','        flush();\n        drain();\n#else')
        else:c=once(c,k,'            W1_STAT(finals,1);\n'+k)
    return PREFIX+c,cache


def build(d,arm):
    d.mkdir(parents=True)
    src,cache=source(arm)
    (d/'collision.cpp').write_text(src)
    (d/'compiled.hpp').write_text(cache)
    if arm=='A':
        obj=A2/'collision.o'
    else:
        obj=d/'collision.o'
        for trace,out in [(0,obj),(1,d/'measured.o')]:
            sp.run(['g++',*FLAGS,'-Isrc','-Isrc/research/fixed',f'-DW1_TRACE={trace}','-c',d/'collision.cpp','-o',out],
                   cwd=ROOT,check=True)
    for key,image in [('bench',obj)]+([('measured',d/'measured.o')] if arm!='A' else []):
        sp.run(['g++',*FLAGS,'-DPRP_ALTERNATIVE_WORK',COLS/'pair_replay.cpp',image,*OBJ,'-o',d/key],
               cwd=ROOT,check=True)
    return dict(source=sha(d/'collision.cpp'),header=sha(d/'compiled.hpp'),object=sha(obj),
                image=sha(d/'bench'),trace=sha(d/'measured') if arm!='A' else None)


def build_all(dest,arms):
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_SH)
        checked()
        for key in arms:
            d=dest/key
            print('build',key,utc(),flush=True)
            result=build(d,key)
            (d/'build.json').write_text(json.dumps(result,sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path);p.add_argument('arms',nargs='+',choices=ARMS)
    a=p.parse_args();build_all(a.root.resolve(),a.arms)
