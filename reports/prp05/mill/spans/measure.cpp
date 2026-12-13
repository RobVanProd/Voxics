// c++ -O3 -std=c++20 -Iinclude reports/prp05/mill/spans/measure.cpp -o build/measure_spans
#include "voxics/lab/publish/word_span.hpp"
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

using Table=std::vector<std::uint64_t>;
using namespace voxics::lab::publish;
constexpr std::size_t capacity=(1u<<20)+3;
struct Edit { std::size_t first,count; bool set; };

template<bool Range>
double update(Table& table,const std::vector<Edit>& edits) {
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    for(auto e:edits) {
        if constexpr(Range) {
            if(!assignBits(table,capacity,e.first,e.count,e.set))
                throw std::runtime_error("bad range");
        } else {
            for(auto j=e.first;j<e.first+e.count;++j) {
                const auto mask=std::uint64_t{1}<<(j&63);
                if(e.set) table[j/64]|=mask;
                else table[j/64]&=~mask;
            }
        }
    }
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}

int main() {
    std::cout<<"trial,first,count,scalar_ms,range_ms\n";
    for(int i=0;i<24;++i) {
        std::size_t start=(19*i+3)%64;
        std::size_t count=capacity-start;
        std::vector<Edit> edits{{start,count,true},{start+5,count/3,false},
                                {start+count/2,count/2,false},{capacity-52,52,true}};
        Table a(capacity/64+2,0x42ba51a312ef8c4bULL+std::uint64_t(i)),b=a;
        double scalar=0,range=0;
        if(i%2) range=update<true>(b,edits);
        scalar=update<false>(a,edits);
        if(i%2==0) range=update<true>(b,edits);
        if(a!=b) throw std::runtime_error("ownership mismatch");
        std::cout<<i<<','<<start<<','<<count<<','<<scalar<<','<<range<<'\n';
    }
}
