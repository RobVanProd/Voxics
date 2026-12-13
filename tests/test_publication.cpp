#include "voxics/lab/publish/capture.hpp"
#include "voxics/lab/publish/ordinals.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace pub=voxics::lab::publish;
namespace {
void require(bool ok) {
    if(!ok) throw std::runtime_error("publication check failed");
}
template<class F> void rejected(F f) {
    try {f();} catch(const std::invalid_argument&) {return;}
    throw std::runtime_error("invalid event accepted");
}
pub::Layout layout() {
    pub::Layout grid{{13,9,8},{-7,-4,2},.125,3};
    grid.mass[1]=.12;
    grid.mass[255]=4;
    return grid;
}
constexpr int cell(int x,int y,int z) {return x+13*(z+8*y);}
constexpr int start=cell(1,1,1);
constexpr int remote=cell(1,7,5);
constexpr int a=2000000000,b=18;

void malformed() {
    auto grid=layout();
    std::vector<pub::Source> rows={{start,5,1,0},{start+5,4,255,a},{remote,1,1,0}};
    auto test=[&](pub::Source item) {
        auto bad=rows;
        bad.push_back(item);
        rejected([&]{pub::Volume wrong(grid,bad);});
    };
    test({start,1,1,0});
    test({remote-1,1,1,0});
    test({remote+1,11,1,0});
    test({remote+1,1,42,0});
    test({remote+1,1,255,-1});
    test({remote+1,1,0,1});
    test({2147483647,2147483647,1,2});
    auto bad=grid;
    bad.extent.x=2147483647;
    rejected([&]{pub::Volume oversized(bad,rows);});
    rejected([&]{pub::Volume badPool(grid,rows,0);});

    pub::Volume v(grid,rows,3);
    pub::audit(v);
    auto old=v.fixedTree();
    auto far=v.tiles()[5*(1+3*2)];
    require(bool(far));
    auto check=[&](pub::Event e) {
        auto bins=v.inventory();
        auto tree=v.fixedTree();
        auto rev=v.revision();
        auto values=std::vector<int>(v.owners().begin(),v.owners().end());
        rejected([&]{v.apply(e);});
        require(rev==v.revision() && tree==v.fixedTree() && v.inventory()==bins &&
                std::equal(values.begin(),values.end(),v.owners().begin()));
        pub::audit(v);
    };
    check({0,0,{{start,1,0,a}}});
    check({3,4,{{start,1,0,a}}});
    check({0,1,{{start,1,0,0}}});
    check({0,1,{{start,1,0,-1}}});
    check({0,1,{{start,1,0,-2,4}}});
    check({0,1,{{start,1,0,-2,1},{start+2,1,0,-2,2}}});
    check({0,1,{{start,1,0,-2},{start+5,1,a,-2}}});
    check({0,1,{{start,5,0,a},{start+4,1,0,b}}});
    check({0,1,{{start,2,0,a},{start+3,3,0,b}}});
    check({0,1,{{start,12,0,a}}});
    check({0,1,{{start,1,0,b},{remote+1,1,0,a}}});
    pub::Event e{0,5,{{start+8,1,a,b},{start+3,2,0,-900,2},{start,2,0,b},{start+5,1,a,0}}};
    auto result=v.apply(e);
    require(result.transfers==6 && v.members().size()==2 && v.revision()==5 &&
            v.secondary().at(-900).count==2 && v.fixedTree()!=old && v.tiles()[5*(1+3*2)]==far);
    require(v.members().at(b)->cells==std::vector<int>{start,start+1,start+8});
    pub::audit(v);
    check(e);
    check({5,6,{{start,1,b,-900}}});
    auto previous=v.members().at(b);
    v.apply({5,6,{{start+6,2,a,b},{start+8,1,b,-2},{start,1,b,a}}});
    require(v.members().at(b)!=previous && previous->skin->count==3 &&
            v.members().at(b)->skin->count==3);
    pub::audit(v);
    v.apply({6,8,{{start,1,a,b},{start+5,1,0,b},{start+2,1,0,b},{remote,1,0,-4}}});
    require(v.members().size()==1 && v.fixedTree()->local.empty());
    pub::audit(v);
}
void randomized() {
    std::mt19937 rand(6905);
    for(int tile:{1,2,3,4,26}) {
        auto grid=layout();
        grid.tile=tile;
        std::vector<pub::Source> rows;
        for(int y=1;y<8;++y) for(int z=1;z<7;++z)
            rows.push_back({cell(1,y,z),11,(y+z)%3?1:255,0});
        std::reverse(rows.begin(),rows.end());
        pub::Volume v(grid,rows,3);
        std::vector<int> before(v.owners().begin(),v.owners().end());
        int ids[]={0,a,b,1,6,0,0,0};
        int chip=-2;
        for(int k=0;k<80;++k) {
            pub::Event e{v.revision(),v.revision()+7,{}};
            std::vector<bool> used(before.size());
            for(int j=0;j<40;++j) {
                int c=cell(1+int(rand()%11),1+int(rand()%7),1+int(rand()%6));
                if(used[c] || before[c]<0) continue;
                int dest=rand()%19?ids[rand()%std::size(ids)]:chip--;
                if(dest==before[c]) continue;
                used[c]=true;
                e.runs.push_back({c,1,before[c],dest,dest<0?int(rand()%4):0});
                before[c]=dest;
            }
            require(v.apply(e).transfers==int(e.runs.size()));
            require(std::equal(before.begin(),before.end(),v.owners().begin()));
            pub::audit(v);
        }
    }
}
void format() {
    pub::Initial initial{layout(),{{start,3,1,0}}};
    pub::Event e{0,94,{{start,2,0,a}}},copy{};
    std::stringstream s;
    pub::writeInitial(s,initial);
    pub::writeEvent(s,e);
    pub::writeEnd(s,94);
    auto data=pub::readInitial(s);
    pub::Volume v(data.layout,data.sources);
    auto next=[&]{return pub::readEvent(s,copy,v.revision(),data.layout.capacity());};
    require(next());
    v.apply(copy);
    require(!next() && v.revision()==94 && v.owners()[start]==a);
    pub::audit(v);
    for(auto text:{"","event 94 -4 1","event 94 97 1 0 1 0 -1","event 95 100 1 1 1 1 2 0",
                   "event 94 95 999999999","end 93","end 94 junk"}) {
        s.clear();
        s.str(text);
        rejected(next);
    }
    pub::Ordinals ordinal(8195);
    std::vector<int> keys;
    for(int c:{8194,0,64,4095,4096,101}) require(ordinal.insert(c));
    require(!ordinal.insert(8194));
    ordinal.drain([&](int c){keys.push_back(c);});
    require((keys==std::vector<int>{0,64,101,4095,4096,8194}) && ordinal.insert(8194));
}
} // namespace
int main() try {
    malformed();randomized();format();
    std::cout<<"PASS volume replay, ownership, rollback, retained tiles, surface and tree audits\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
