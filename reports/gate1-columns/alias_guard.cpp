#include "pair_tape.hpp"
#include "compact_alias.hpp"
#include <iostream>
using namespace prp_tape;
int main() try {
    std::vector<Contact> v{{{1,-0.,2},{0.,1.,2.},{0.,1.,0.},-.001,318}};
    fixed_work::CompactAliases a({2,3,4});
    SurfaceSample s{{1,-0.,2},318,12,true};
    std::size_t skipped=0;
    a.remember(s,1);
    const auto test=[&](Word id,bool raw=false) {return a.add(v,false,s.local_position,318,id,12,raw,skipped);};
    demand(!a.add(v,false,{1,0.,2},318,444,12,false,skipped),"signed zero");
    demand(!a.add(v,false,s.local_position,318,444,8,false,skipped),"mask");
    demand(!a.add(v,false,s.local_position,317,444,12,false,skipped),"different slot");
    demand(test(444) && skipped==1 && v.size()==1,"dominated");
    demand(test(318) && test(317) && test(444,true) && skipped==1 && v.size()==4,"raw and canonical");
    demand(a.add(v,true,{0,1,2},318,444,12,true,skipped) && v.back().feature_id==((Word{1}<<63)|444),
           "reverse sign");
    for(const auto& row:v)demand(row.normal==v.front().normal,"copy error");
    const auto fail=[&](std::size_t known) {
        NarrowphaseStats metrics{};
        ManifoldHistory history{};history.previous.count=9;
        try {fixed_work::reducePrepared(v,{},metrics,.005,&history,known);}
        catch(const std::invalid_argument&){return !metrics.duplicate_contacts;}
        return false;
    };
    demand(fail(0)&&fail(12),"invalid history accounting");
    std::cout<<"PASS alias direction, sign, mask, noncanonical skip, raw, validation ordering\n";return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
