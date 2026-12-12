#pragma once
// Detached, deliberately non-causal W3 schedule. Not an engine interface.
// Stores the current source point and provenance only. No target anchor,
// normals, depths, category, output membership among direct rows or impulses.
#include "voxics/collision.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace work_oracle {
using namespace voxics;
using Word=std::uint64_t;
static_assert(std::endian::native==std::endian::little);
inline void check(bool good,const char* message) {if(!good)throw std::logic_error(message);}
struct Alias {std::uint32_t at,source;Word name;};
struct Plan {
    std::vector<SurfaceSample> direct[2];
    std::vector<Alias> copies;
    void note(const std::vector<Contact>& contacts,std::size_t slot) {
        const auto at=contacts.size()-1;
        check(at<(1u<<30) && slot<at && contacts[slot].feature_id<contacts.back().feature_id,
              "canonical order not certified");
        copies.push_back({std::uint32_t(at),std::uint32_t(slot),contacts.back().feature_id});
    }
    void expand(const std::vector<Contact>& rows,std::vector<Contact>& full)const {
        full.clear();full.reserve(rows.size()+copies.size());
        std::size_t a=0,i=0;
        while(full.size()<rows.size()+copies.size()) {
            if(a<copies.size() && copies[a].at==full.size()) {
                auto info=copies[a++];
                check(info.source<full.size() && full[info.source].feature_id<info.name,"bad alias");
                auto row=full[info.source];row.feature_id=info.name;
                full.push_back(row);
            }else full.push_back(rows.at(i++));
        }
        check(a==copies.size() && i==rows.size(),"extra aliases or samples");
    }
};
inline std::vector<Plan> plans;
inline std::size_t cursor=0;
inline std::string filename;
constexpr Word format=0x5352435f504c4e31ULL;
inline Plan& next(){
#if RECORD
    return plans.emplace_back();
#else
    return plans.at(cursor++);
#endif
}
template<std::size_t N> inline void put(std::ostream& out,std::array<Word,N> a) {
    out.write(reinterpret_cast<const char*>(a.data()),sizeof(Word)*N);
}
template<std::size_t N> inline auto get(std::istream& in){
    std::array<Word,N> a{};
    in.read(reinterpret_cast<char*>(a.data()),sizeof(Word)*N);
    return a;
}
inline void start(const char* path) {
    filename=path;
#if RECORD
    plans.reserve(54000);
#else
    std::ifstream in(path,std::ios::binary);
    in.exceptions(std::ios::failbit|std::ios::badbit);
    auto [id,size]=get<2>(in);
    check(id==format && size<=64000,"unexpected input");
    plans.resize(size);
    Word budget=10000000;
    for(auto& p:plans) {
        auto [a,b,n]=get<3>(in);
        check(a<=100000 && b<=100000 && n<=100000 && a+b+n<=budget,"unbounded schedule");
        budget-=a+b+n;
        p.direct[0].resize(a);p.direct[1].resize(b);p.copies.resize(n);
        for(auto& dir:p.direct)for(auto& x:dir) {
            auto [i,j,k,name,bits]=get<5>(in);
            x={{std::bit_cast<double>(i),std::bit_cast<double>(j),std::bit_cast<double>(k)},
                name,std::uint8_t(bits),bool(bits>>8)};
        }
        for(auto& q:p.copies) {
            auto [indices,name]=get<2>(in);
            q={std::uint32_t(indices>>32),std::uint32_t(indices),name};
        }
    }
    check(in.peek()==std::char_traits<char>::eof(),"trailing schedule");
#endif
}
inline void finish() {
#if RECORD
    std::ofstream out(filename,std::ios::binary);
    out.exceptions(std::ios::failbit|std::ios::badbit);
    put<2>(out,{format,plans.size()});
    for(auto& p:plans) {
        put<3>(out,{p.direct[0].size(),p.direct[1].size(),p.copies.size()});
        for(auto& dir:p.direct)for(auto& x:dir){
            auto [a,b,c]=x.local_position;
            put<5>(out,{std::bit_cast<Word>(a),std::bit_cast<Word>(b),std::bit_cast<Word>(c),
                        x.feature_id,Word(x.incident_normal_mask)|(Word(x.is_corner)<<8)});
        }
        for(auto& q:p.copies)put<2>(out,{(Word(q.at)<<32)|q.source,q.name});
    }
    out.flush();
#else
    check(cursor==plans.size(),"unconsumed schedule");
#endif
    Word retained=plans.capacity()*sizeof(Plan);
    Word samples=0,patches=0,aliases=0;
    for(const auto& p:plans) {
        for(auto& dir:p.direct) {
            retained+=dir.capacity()*sizeof(SurfaceSample);
            for(auto& row:dir)if(row.feature_id&(Word(1)<<62))++patches;else ++samples;
        }
        aliases+=p.copies.size();
        retained+=p.copies.capacity()*sizeof(Alias);
    }
    std::cerr<<"program "<<plans.size()<<' '<<samples<<' '<<patches<<' '<<aliases<<' '<<retained<<'\n';
}
}
