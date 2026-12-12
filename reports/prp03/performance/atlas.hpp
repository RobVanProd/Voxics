#pragma once
// Detached proof of concept. One immutable 16^3 stencil bank per eligible
// target. Each query lane either completes the original search or declines it;
// a declined search is rerun from its original seeds, not an approximate state.
#include "voxics/collision.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <immintrin.h>

namespace voxics::atlas {

using Word=std::uint64_t;
using Bank=std::vector<Word>;
constexpr Word validBit=Word(1)<<63;
constexpr unsigned capacity=64;
constexpr int stride[3]={1,12,144};
inline Word compile(const std::int8_t* cell) {
    unsigned pos[3]{},neg[3]{};
    Word values=0;
    for(unsigned i=0;i<8;++i) {
        const unsigned k=(i&1)+12*((i>>1)&1)+144*(i>>2);
        const int v=cell[k];
        if(v<=-32 || v>=32)return 0;
        values|=(Word(v)&63)<<(6*i);
        for(unsigned j=0;j<3;++j) {
            const int d=cell[int(k)+stride[j]]-cell[int(k)-stride[j]];
            pos[j]|=unsigned(d>0)<<i;
            neg[j]|=unsigned(d<0)<<i;
        }
    }
    unsigned witness=0;
    for(unsigned i=0;i<3;++i) {
        if(!neg[i])witness|=pos[i];
        if(!pos[i])witness|=neg[i];
    }
    return validBit|values|(Word(witness)<<48);
}

template<class Bricks>
void rebuild(Bank& data,IVec3 d,IVec3 table,const Bricks& bricks,
             const std::vector<std::int32_t>& owners,bool eligible) {
    data.clear();
    if(!eligible||std::max({d.x,d.y,d.z})>6||std::min({d.x,d.y,d.z})<1)return;
    data.resize(4096);
    for(int z=-3;z<13;++z)for(int y=-3;y<13;++y)for(int x=-3;x<13;++x) {
        auto& word=data[std::size_t(x+3+16*(y+3+16*(z+3)))];
        const IVec3 b{(x>>3)+2,(y>>3)+2,(z>>3)+2};
        if(b.x>=table.x||b.y>=table.y||b.z>=table.z)continue;
        const auto id=owners[std::size_t(b.x+table.x*(b.y+table.y*b.z))];
        if(id<0)continue;
        const auto* nodes=bricks[std::size_t(id)].values.data()+
                         (x&7)+2+12*((y&7)+2+12*((z&7)+2));
        word=compile(nodes);
    }
}

struct alignas(64) Request {
    double cols[9][capacity];
    double u[capacity],v[capacity];
    const SurfacePatch* source[capacity];
    unsigned count=0;
    void push(const SurfacePatch& p,Vec3 o,Vec3 a,Vec3 b) {
        for(int j=0;j<3;++j) {
            cols[j][count]=o[j];
            cols[j+3][count]=a[j];
            cols[j+6][count]=b[j];
        }
        source[count++]=&p;
    }
    Vec3 at(unsigned j,unsigned i)const {
        return {cols[j][i],cols[j+1][i],cols[j+2][i]};
    }
};
struct alignas(64) Motion {
    double cols[14][capacity];
    Word id[capacity];
    unsigned count=0;
};

#if defined(PRP_ATLAS_COUNT)
struct Census {
    std::uint64_t patches{},movers{},starts{},trials{},fallbacks{},limits{},groups{},rounds{},unsafe{},missing{};
};
inline Census survey;
#define ATLAS_COUNT(statement) do {statement;} while(0)
#else
#define ATLAS_COUNT(statement) do {} while(0)
#endif

#define ATLAS_TARGET __attribute__((target("avx512f,avx512dq,avx512vl")))
#define ATLAS_INLINE ATLAS_TARGET __attribute__((always_inline)) inline
using V=__m512d;
using I=__m512i;
using M=__mmask8;

ATLAS_INLINE V splat(double x) {return _mm512_set1_pd(x);}
ATLAS_INLINE I repeat(Word n){return _mm512_set1_epi64(static_cast<long long>(n));}
ATLAS_INLINE M lower(V x,V y){return _mm512_cmp_pd_mask(x,y,_CMP_LT_OQ);}
ATLAS_INLINE M ge(V x,V y){return _mm512_cmp_pd_mask(x,y,_CMP_GE_OQ);}
ATLAS_INLINE V select(M m,V a,V b){return _mm512_mask_mov_pd(b,m,a);}
ATLAS_INLINE V clip(V q){return _mm512_min_pd(splat(1),_mm512_max_pd(splat(0),q));}
ATLAS_INLINE M lanes(unsigned n){return M((1u<<std::min(n,8u))-1U);}
ATLAS_INLINE unsigned count(M m){return std::popcount(static_cast<unsigned>(m));}

struct Query {
    V x,y,z,value;
    I cell;
    ATLAS_INLINE void keep(M m,Query q) {
        x=select(m,q.x,x);y=select(m,q.y,y);z=select(m,q.z,z);
        cell=_mm512_mask_mov_epi64(cell,m,q.cell);
        value=select(m,q.value,value);
    }
};
struct Triple {
    V x,y,z;
    ATLAS_INLINE V dot(Triple b)const {return x*b.x+y*b.y+z*b.z;}
    ATLAS_INLINE Triple lerp(Triple a,V u,Triple b,V v)const {
        return {x+a.x*u+b.x*v,y+a.y*u+b.y*v,z+a.z*u+b.z*v};
    }
};
struct Geometry {
    Triple origin,u,v;
    template<class T>
    ATLAS_INLINE void read(const T& b,unsigned offset,M m){
        V values[9];
        for(unsigned i=0;i<9;++i)values[i]=_mm512_maskz_loadu_pd(m,b.cols[i]+offset);
        origin={values[0],values[1],values[2]};
        u={values[3],values[4],values[5]};
        v={values[6],values[7],values[8]};
    }
};

template<int j> ATLAS_INLINE V node(I cell) {
    return _mm512_cvtepi64_pd(_mm512_srai_epi64(_mm512_slli_epi64(cell,58-6*j),58));
}
template<int j> ATLAS_INLINE void scalar(V& value,const Query& q) {
    const V x=(j&1)?q.x:splat(1)-q.x;
    const V y=(j&2)?q.y:splat(1)-q.y;
    const V z=(j&4)?q.z:splat(1)-q.z;
    value+=x*y*z*node<j>(q.cell);
    if constexpr(j<7)scalar<j+1>(value,q);
}
template<int j> ATLAS_INLINE void slope(Triple& g,const Query& q) {
    const V x=(j&1)?q.x:splat(1)-q.x;
    const V y=(j&2)?q.y:splat(1)-q.y;
    const V z=(j&4)?q.z:splat(1)-q.z;
    const V t=node<j>(q.cell);
    g.x+=splat((j&1)?1:-1)*y*z*t;
    g.y+=x*splat((j&2)?1:-1)*z*t;
    g.z+=x*y*splat((j&4)?1:-1)*t;
    if constexpr(j<7)slope<j+1>(g,q);
}
struct Field {
    const Word* words;
    double reciprocal,scale,gscale;
    ATLAS_INLINE Query lookup(Triple p,M& live)const {
        V x=p.x*splat(reciprocal),y=p.y*splat(reciprocal),z=p.z*splat(reciprocal);
        // Mask before any address can be dereferenced. The archived
        // source u=p*(1/spacing) converts floor to integer, then to double.
        const auto valid=(ge(x,splat(-3))&lower(x,splat(13)))&
                         (ge(y,splat(-3))&lower(y,splat(13)))&
                         (ge(z,splat(-3))&lower(z,splat(13)));
        ATLAS_COUNT(survey.missing+=count(live&~valid));
        live&=valid;
        const I a=_mm512_maskz_cvttpd_epi64(live,_mm512_floor_pd(x));
        const I b=_mm512_maskz_cvttpd_epi64(live,_mm512_floor_pd(y));
        const I c=_mm512_maskz_cvttpd_epi64(live,_mm512_floor_pd(z));
        const I index=repeat(819)+a+_mm512_slli_epi64(b,4)+_mm512_slli_epi64(c,8);
        const I cell=_mm512_mask_i64gather_epi64(repeat(0),live,index,words,8);
        const M available=_mm512_movepi64_mask(cell);
        ATLAS_COUNT(survey.missing+=count(live&~available));
        live&=available;
        Query q{x-_mm512_cvtepi64_pd(a),y-_mm512_cvtepi64_pd(b),z-_mm512_cvtepi64_pd(c),splat(0),cell};
        scalar<0>(q.value,q);
        q.value*=splat(scale);
        return q;
    }
    ATLAS_INLINE Triple derive(const Query& q,M& safe)const {
        Triple g{splat(0),splat(0),splat(0)};
        slope<0>(g,q);
        g.x*=splat(gscale);g.y*=splat(gscale);g.z*=splat(gscale);
        M normal=ge(g.dot(g),splat(1e-24));
        // For negative values the reference also checks the symmetric
        // derivative. Index the contributing corners with weights >=2^-33.
        const V tiny=splat(0x1p-11),large=splat(1-0x1p-11);
        I allowed=_mm512_srli_epi64(q.cell,48);
        allowed=_mm512_mask_and_epi64(allowed,lower(q.x,tiny),allowed,repeat(0x55));
        allowed=_mm512_mask_and_epi64(allowed,ge(q.x,large),allowed,repeat(0xaa));
        allowed=_mm512_mask_and_epi64(allowed,lower(q.y,tiny),allowed,repeat(0x33));
        allowed=_mm512_mask_and_epi64(allowed,ge(q.y,large),allowed,repeat(0xcc));
        allowed=_mm512_mask_and_epi64(allowed,lower(q.z,tiny),allowed,repeat(0x0f));
        allowed=_mm512_mask_and_epi64(allowed,ge(q.z,large),allowed,repeat(0xf0));
        normal&=ge(q.value,splat(0))|_mm512_test_epi64_mask(allowed,repeat(255));
        ATLAS_COUNT(survey.unsafe+=count(safe&~normal));
        safe&=normal;
        return g;
    }
};
ATLAS_INLINE M moving(V u,V v,V du,V dv,V alpha,V& nextu,V& nextv,V& descent) {
    nextu=clip(u-alpha*du);nextv=clip(v-alpha*dv);
    const V x=nextu-u,y=nextv-v;
    descent=du*x+dv*y;
    return ge(x*x+y*y,splat(1e-16));
}
ATLAS_INLINE void put(Motion& m,unsigned offset,M valid,const Geometry& a,V u,V v,V value,V du,V dv) {
    const V data[]={a.origin.x,a.origin.y,a.origin.z,a.u.x,a.u.y,a.u.z,a.v.x,a.v.y,a.v.z,
                    u,v,value,du,dv};
    for(unsigned k=0;k<14;++k)_mm512_mask_compressstoreu_pd(m.cols[k]+m.count,valid,data[k]);
    const I ids=repeat(offset)+_mm512_set_epi64(7,6,5,4,3,2,1,0);
    _mm512_mask_compressstoreu_epi64(m.id+m.count,valid,ids);
    m.count+=count(valid);
}

ATLAS_INLINE void start(const Field& field,Request& a,Motion& m,unsigned offset,V alpha,NarrowphaseStats& stats) {
    const M present=lanes(a.count-offset);
    M live=present;
    Geometry geo;
    geo.read(a,offset,present);
    V u=splat(.5),v=splat(.5);
    Query best=field.lookup(geo.origin.lerp(geo.u,u,geo.v,v),live);
    unsigned probes=count(present);
    for(unsigned j=0;j<4;++j) {
        const V x=splat((j&1)?1:0),y=splat((j&2)?1:0);
        probes+=count(live);
        auto q=field.lookup(geo.origin.lerp(geo.u,x,geo.v,y),live);
        const M win=lower(q.value,best.value);
        best.keep(win,q);u=select(win,x,u);v=select(win,y,v);
    }
    const unsigned slopes=count(live);
    stats.sdf_queries+=probes+slopes;
    stats.scalar_field_probes+=probes;
    stats.full_field_probes+=slopes;
    const auto g=field.derive(best,live);
    const auto du=g.dot(geo.u),dv=g.dot(geo.v);
    V x,y,desc;
    const M advance=live&moving(u,v,du,dv,alpha,x,y,desc);
    _mm512_mask_storeu_pd(a.u+offset,present,select(live,u,splat(-1)));
    _mm512_mask_storeu_pd(a.v+offset,present,v);
    if(advance)put(m,offset,advance,geo,u,v,best.value,du,dv);
    ATLAS_COUNT(survey.starts+=probes+slopes);
    ATLAS_COUNT(survey.fallbacks+=count(present&~live));
}
ATLAS_INLINE void advance(const Field& field,Request& a,const Motion& m,unsigned offset,
                          V original,NarrowphaseStats& stats) {
    const M present=lanes(m.count-offset);
    M live=present,invalid=0;
    Geometry g;
    g.read(m,offset,present);
    V u=_mm512_maskz_loadu_pd(live,m.cols[9]+offset);
    V v=_mm512_maskz_loadu_pd(live,m.cols[10]+offset);
    V value=_mm512_maskz_loadu_pd(live,m.cols[11]+offset);
    V du=_mm512_maskz_loadu_pd(live,m.cols[12]+offset);
    V dv=_mm512_maskz_loadu_pd(live,m.cols[13]+offset);
    V alpha=original;
    I moves=repeat(0),back=repeat(0);
    unsigned probes=0;
    while(live) {
        V nextu,nextv,desc;
        live&=moving(u,v,du,dv,alpha,nextu,nextv,desc);
        if(!live)break;
        ATLAS_COUNT(++survey.rounds);
        const M before=live;
        probes+=count(live);
        const Query q=field.lookup(g.origin.lerp(g.u,nextu,g.v,nextv),live);
        const M accept=live&~lower(value+splat(1e-4)*desc,q.value);
        M valid=accept;
        const auto gradient=field.derive(q,valid);
        live&=~(accept&~valid);
        invalid|=before&~live;
        u=select(valid,nextu,u);v=select(valid,nextv,v);
        value=select(valid,q.value,value);
        du=select(valid,gradient.dot(g.u),du);
        dv=select(valid,gradient.dot(g.v),dv);
        moves=_mm512_mask_add_epi64(moves,valid,moves,repeat(1));
        back=_mm512_maskz_add_epi64(live&~accept,back,repeat(1));
        alpha=select(valid,original,alpha*splat(.5));
        const M done=live&(_mm512_cmpeq_epi64_mask(moves,repeat(8))|_mm512_cmpeq_epi64_mask(back,repeat(8)));
        stats.patch_search_limit_hits+=count(done);
        ATLAS_COUNT(survey.limits+=count(done));
        live&=~done;
    }
    stats.sdf_queries+=probes;stats.full_field_probes+=probes;
    const auto ids=_mm512_maskz_loadu_epi64(present,m.id+offset);
    _mm512_mask_i64scatter_pd(a.u,present,ids,select(invalid,splat(-1),u),8);
    _mm512_mask_i64scatter_pd(a.v,present,ids,v,8);
    ATLAS_COUNT(survey.fallbacks+=count(invalid));
    ATLAS_COUNT(survey.trials+=probes);
    ATLAS_COUNT(++survey.groups);
}
ATLAS_TARGET inline void solve(Request& work,const Bank& bank,double h,double spacing,double inverse_h,
                               NarrowphaseStats& stats) {
    const Field field{bank.data(),1./spacing,.25*h,.25*h/spacing};
    Motion motion;
    for(unsigned i=0;i<work.count;i+=8)start(field,work,motion,i,splat(inverse_h),stats);
    ATLAS_COUNT(survey.patches+=work.count);
    ATLAS_COUNT(survey.movers+=motion.count);
    for(unsigned i=0;i<motion.count;i+=8)advance(field,work,motion,i,splat(inverse_h),stats);
}
inline bool supported() {
    return __builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512vl")&&__builtin_cpu_supports("avx512dq");
}
#undef ATLAS_COUNT
#undef ATLAS_INLINE
#undef ATLAS_TARGET
}
