// Malformed virtual components: each contains exactly one mass guard.
// A valid row can precede it within that component.
#include <string_view>
namespace {
using Text=std::string_view;
constexpr Text bad_mass="NONPOSITIVE_CONTACT_EFFECTIVE_MASS";
constexpr Text bad_friction="SINGULAR_FRICTION_EFFECTIVE_MASS";

Plan mixed(unsigned t,Text& expected,unsigned& bad_index) {
    const unsigned groups=t?2+t%6:2;
    Plan p(2*groups);
    std::mt19937_64 rng(0xd31b842aU+t);
    std::vector<unsigned> id(p.bodies.size());
    std::iota(id.begin(),id.end(),0);
    if(t)for(unsigned j=id.size()-1;j>0;--j)std::swap(id[j],id[rng()%(j+1)]);
    else id={0,2,3,1};
    std::vector<Key> errors;
    std::vector<Text> names;
    for(unsigned j=0;j<groups;++j){
        unsigned a=id[j*2],b=id[j*2+1];
        p.anchor(a);
        p.bodies[b].inv_mass=0;
        const bool singular=j%2==0;
        const auto begin=p.rows.size();
        // Restitution deliberately disables a load seed.
        p.patch(a,b,t?1+rng()%8:1,0,-.001);
        for(unsigned k=begin;k<p.rows.size();++k){
            auto& r=p.rows[k];
            r.restitution_target=.004;
            r.contact.local_a=r.contact.local_b={};
            auto& q=a<b?r.contact.local_b:r.contact.local_a;
            // normal vertical, inverse inertia identity, inverse mass 0:
            // x,y nonzero -> normal and both tangent entries positive.
            // x only -> singular tangent; all zero -> zero normal mass.
            q=k+1<p.rows.size()?Vec3{1,.5,0}:Vec3{double(singular),0,0};
        }
        errors.push_back(p.rows.back().key);
        names.push_back(singular?bad_friction:bad_mass);
    }
    p.sort();
    const auto first=std::min_element(errors.begin(),errors.end());
    expected=names[static_cast<std::size_t>(first-errors.begin())];
    const auto row=std::find_if(p.rows.begin(),p.rows.end(),[&](const auto& r){return r.key==*first;});
    bad_index=static_cast<unsigned>(row-p.rows.begin());
    return p;
}

Text failure(const Plan& p,bool alt,DeterministicPairExecutor* e) {
    try{(void)solve(p,alt,e);}
    catch(const std::runtime_error& bad) {
        if(bad.what()==bad_mass)return bad_mass;
        if(bad.what()==bad_friction)return bad_friction;
        throw;
    }
    throw std::runtime_error("missing guard");
}
}

int main()try {
    std::array<std::unique_ptr<DeterministicPairExecutor>,4> pools{};
    for(unsigned i=1;i<4;++i)pools[i]=std::make_unique<DeterministicPairExecutor>(1U<<i);
    std::array<unsigned,4> mismatch{},recovered{};
    std::size_t late=0,singular=0,rows=0;
    for(unsigned i=0;i<1024;++i) {
        Text expected;
        unsigned bad{};
        const auto p=mixed(i,expected,bad);
        late+=bad!=0;singular+=expected==bad_friction;rows+=p.rows.size();
        demand(failure(p,false,nullptr)==expected,"bad oracle");
        for(unsigned j=0;j<4;++j) {
            const auto got=failure(p,true,pools[j].get());
            mismatch[j]+=got!=expected;
            if(!i)std::cout<<"first "<<(1U<<j)<<' '<<expected<<' '<<got<<'\n';
            if(i%31==0) {
                auto q=make(i);
                demand(solve(q,false,nullptr)==solve(q,true,pools[j].get()),"bad reuse after failure");
                ++recovered[j];
            }
        }
    }
    std::cout<<"plans 1024 late "<<late<<" singular "<<singular<<" rows "<<rows<<" mismatches";
    for(auto n:mismatch)std::cout<<' '<<n;
    std::cout<<" reuses";
    for(auto n:recovered)std::cout<<' '<<n;
    std::cout<<'\n';
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
