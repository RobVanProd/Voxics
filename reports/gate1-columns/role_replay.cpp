// Counterfactual: remove one entire feature family, then apply the unchanged
// reducer. Nothing is supplied to World. Include the original implementation
// to reuse its exact normal-bucket, alias and priority definitions.
#include "pair_tape.hpp"
#include "../../src/manifold.cpp"
#include <iomanip>
#include <iostream>

namespace {
using namespace prp_tape;
constexpr Word patch=Word{1}<<62,reverse=Word{1}<<63;
unsigned role(const Contact& x) {
    // Descriptive bins, not an attempted reconstruction of the optimizer's
    // branch decisions. A 1e-10 voxel tolerance is for these labels only.
    const auto p=((x.feature_id&reverse)?x.local_b:x.local_a)/.1;
    unsigned lattice=0,half=0;
    for(unsigned i=0;i!=3;++i) {
        lattice+=std::abs(p[i]-std::round(p[i]))<1e-10;
        half+=std::abs(p[i]-std::floor(p[i])-.5)<1e-10;
    }
    demand(lattice>=1,"source point off patch");
    if(!(x.feature_id&patch)) {
        demand(lattice==3 || (lattice==1&&half==2),"non-patch coordinate");
        return lattice==3?0:1;
    }
    return lattice==3?2:(lattice==2?3:(half==2?4:5));
}
struct Summary {
    double deepest{};
    std::array<double,14> depth{};
    std::array<int,3> classes{};
    std::array<Word,6> roles{};
    explicit Summary(const ContactManifold& rows,double margin) {
        for(unsigned j=0;j<rows.count;++j) {
            const auto& row=rows.contacts[j];
            auto& d=depth[normalBucket(row.normal)];
            d=std::max(d,-row.separation);
            deepest=std::max(deepest,d);
            ++classes[priorityClass(row.separation,margin)];
            ++roles[role(row)];
        }
    }
};
struct Loss {
    Word diffs{},positions{},nrows{},priority{},missing{},less{},deep{},deep_mm{},lost_all{};
    Word first[4]{},worst[4]{};
    double maximum{},origin{},after{};
    void observe(const Call& q,const ContactManifold& ref,const Summary& truth,const ContactManifold& test) {
        const Summary alt(test,q.priority);
        if(!q.matches(test)) {
            if(diffs++==0)mark(first,q);
            bool mismatch=false;
            for(unsigned i=0;i<ref.count;++i) {
                bool present=false;
                for(unsigned j=0;j<test.count;++j)present|=sameGeometry(ref.contacts[i],test.contacts[j]);
                nrows+=!present;
                mismatch|=!present;
            }
            positions+=mismatch||ref.count!=test.count;
            priority+=truth.classes!=alt.classes;
            for(unsigned j=0;j<14;++j) {
                missing+=truth.depth[j]>0 && alt.depth[j]==0;
                less+=truth.depth[j]>alt.depth[j] && alt.depth[j]>0;
            }
            demand(alt.deepest<=truth.deepest,"deepest increased after deletion");
            const double delta=(truth.deepest-alt.deepest)*1000;
            deep+=delta>0;
            deep_mm+=delta>=1.;
            lost_all+=truth.deepest>0 && alt.deepest==0;
            if(delta>maximum) {
                maximum=delta;
                origin=truth.deepest*1000;
                after=alt.deepest*1000;
                mark(worst,q);
            }
        }
    }
    static void mark(Word (&dst)[4],const Call& c) {
        dst[0]=c.tick;dst[1]=c.sub;dst[2]=c.a;dst[3]=c.b;
    }
    void emit(const char* name)const {
        std::cout<<name<<' '<<diffs<<' '<<positions<<' '<<nrows<<' '<<priority<<' '<<missing<<' '<<less
                 <<' '<<deep<<' '<<deep_mm<<' '<<lost_all<<' '<<maximum<<' '<<origin<<' '<<after;
        for(auto x:first)std::cout<<' '<<x;
        for(auto x:worst)std::cout<<' '<<x;
        std::cout<<'\n';
    }
};
struct Part {
    Word calls{},active{},penetrating{},candidates{},rows{},duplicate{};
    std::array<Word,6> source{},chosen{},negative{};
    Loss no_patch{},no_samples{};
    void add(const Call& q,const std::vector<Contact>& all,const ContactManifold& ref,
             const ContactManifold& samples,const ContactManifold& patches) {
        const Summary full(ref,q.priority);
        ++calls;active+=ref.count>0;penetrating+=full.deepest>0;
        candidates+=all.size();rows+=ref.count;duplicate+=q.physical[1];
        for(const auto& x:all)++source[role(x)];
        for(unsigned j=0;j<6;++j)chosen[j]+=full.roles[j];
        for(unsigned j=0;j<ref.count;++j)if(ref.contacts[j].separation<0)++negative[role(ref.contacts[j])];
        no_patch.observe(q,ref,full,samples);
        no_samples.observe(q,ref,full,patches);
    }
    void emit(const char* scope)const {
        std::cout<<scope<<' '<<calls<<' '<<active<<' '<<penetrating<<' '<<candidates<<' '<<rows<<' '<<duplicate;
        for(auto x:source)std::cout<<' '<<x;
        for(auto x:chosen)std::cout<<' '<<x;
        for(auto x:negative)std::cout<<' '<<x;
        std::cout<<'\n';
        no_patch.emit("without_patches");
        no_samples.emit("without_samples");
    }
};
void run(const std::string& folder) {
    std::ifstream input(folder+"/calls.bin",std::ios::binary),raw(folder+"/witnesses.bin",std::ios::binary);
    raw.exceptions(std::ios::failbit|std::ios::badbit);input.exceptions(std::ios::failbit|std::ios::badbit);
    std::size_t offset=0;
    Part all{},early{},crowded{},tail{};
    std::vector<Contact> full,samples,patches;
    bool mutation=false;
    while(input.peek()!=std::char_traits<char>::eof()) {
        const Call c(input,offset);
        if(!c.a)continue;
        full.clear();samples.clear();patches.clear();
        for(Word j=0;j<c.physical[0];++j) {
            const Contact x=decode(read<Witness>(raw));
            full.push_back(x);
            ((x.feature_id&patch)?patches:samples).push_back(x);
        }
        const auto project=[&](const std::vector<Contact>& pool,bool verify=false) {
            NarrowphaseStats counts;
            const auto rows=reduceContacts(pool,c.ta,counts,std::min(c.margin,c.priority),
                                            c.history.previous.count?&c.history:nullptr);
            if(verify) {
                demand(c.matches(rows),"reference reducer mismatch");
                demand(counts.duplicate_contacts==c.physical[1],"alias count");
                // All reduction-related semantic counters, ignoring geometry work.
                const auto a=semantic(counts);
                for(unsigned i:{2u,6u,14u,15u,16u,17u,18u,19u,20u,21u,22u})
                    demand(a[i]==c.physical[i],"counter mismatch");
            }
            return rows;
        };
        const auto ref=project(full,true);
        if(ref.count&&!mutation) {
            auto altered=ref;altered.contacts[0].feature_id^=patch;
            demand(!c.matches(altered),"family bit undetected");
            altered=ref;altered.contacts[0].separation=std::nextafter(altered.contacts[0].separation,INFINITY);
            demand(!c.matches(altered),"one step undetected");mutation=true;
        }
        const auto s=project(samples),p=project(patches);
        all.add(c,full,ref,s,p);
        (c.tick<36?early:c.tick<=65?crowded:tail).add(c,full,ref,s,p);
    }
    demand(mutation && all.calls==52337 && offset==6157251 && raw.peek()==std::char_traits<char>::eof(),"inputs");
    std::cout<<std::setprecision(17);
    all.emit("all");early.emit("t01_35");crowded.emit("t36_65");tail.emit("t66_360");
}
}
int main(int argc,char** argv) try {
    demand(argc==2,"usage: role_replay TAPE");run(argv[1]);return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
