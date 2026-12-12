#pragma once
// Observe the dense matrix without changing its layout, arithmetic or pivoting.
#include <array>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <iostream>
namespace profile {
using W=std::uint64_t;
struct Counts {
    W pivot{},band{},updates{},front{},nonzero{},back{},truncated{},jac{},material{},q{},connected{},
      reuse{},prefix{},stationary{},zero{},projected{},touched{},changed{};
};
inline Counts stats{};
inline unsigned reach[72],right[72],prev_size{};
inline W previous[72][72];
inline void reset() {stats={};prev_size=0;}
inline W bits(double d) {return std::bit_cast<W>(d);}
inline void counts(const auto& rows,const auto& nodes,unsigned n) {
    int furthest=0;
    for(unsigned i=0;i<n;++i) {
        const auto& a=rows[i/3];
        unsigned begin=i,end=i+1;
        for(unsigned j=0;j<n;++j) {
            const auto& b=rows[j/3];
            if((nodes[a.a].im>0 && (a.a==b.a || a.a==b.b)) ||
               (nodes[a.b].im>0 && (a.b==b.a || a.b==b.b))) {
                begin=std::min(begin,j);end=std::max(end,j+1);
            }
        }
        furthest=std::max(furthest,int(end));
        reach[i]=furthest;
        stats.connected+=end-begin;
        stats.q+=n;
    }
}
inline void project(const auto& d,unsigned n) {
    stats.projected+=3;
    stats.jac+=3*n;
    if(d(0,0)==0)stats.zero+=3;
    if(d(1,1)==1 && d(2,2)==1)stats.stationary+=3;
}
inline void matrix(const auto& m,unsigned n) {
    unsigned same=n;
    for(unsigned i=0;i<n;++i) {
        right[i]=i+1;
        for(unsigned j=0;j<n;++j) {
            const W a=bits(m[i][j]);
            if(m[i][j]!=0)right[i]=std::max(right[i],j+1);
            if(prev_size!=n || previous[i][j]!=a)same=std::min(same,j);
            previous[i][j]=a;
        }
        stats.material+=n;
    }
    stats.prefix+=same; stats.reuse+=same==n;
    prev_size=n;
}
inline void pivot(unsigned i,unsigned p,unsigned n) {
    if(p>=reach[i])throw std::runtime_error("pivot outside band");
    std::swap(right[i],right[p]);
    stats.pivot+=n-i-1;stats.band+=reach[i]-i-1;
}
inline void update(const auto& m,unsigned i,unsigned j,unsigned n) {
    if(j>=reach[i])throw std::runtime_error("update outside band");
    stats.updates+=n-i-1;
    stats.front+=right[i]-i-1;
    for(unsigned k=i+1;k<n;++k) {
        stats.nonzero+=m[i][k]!=0;
        if(k>=right[i] && bits(m[i][k]))throw std::runtime_error("nonzero right tail");
    }
    ++stats.touched;
    stats.changed+=i+1!=right[i];
    right[j]=std::max(right[j],right[i]);
}
inline void back(unsigned j,unsigned n) {
    stats.back+=n-j-1;
    stats.truncated+=right[j]-j-1;
}
inline void print() {
    auto& x=stats;
    for(auto y:{x.pivot,x.band,x.updates,x.front,x.nonzero,x.back,x.truncated,x.jac,x.material,x.q,
                x.connected,x.reuse,x.prefix,x.stationary,x.zero,x.projected,x.touched,x.changed})
        std::cout<<','<<y;
    std::cout<<'\n';
}
}
