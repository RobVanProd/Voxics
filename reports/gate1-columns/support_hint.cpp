// Detached upper-opportunity screen: start from fresh admissible raw
// witnesses at the actual poses. Measure what each causal feature
// mask would retain; no stale point is ever used as a physical row.
#include "pair_tape.hpp"
#include "../../src/manifold.cpp"
#include <iomanip>
#include <iostream>

namespace {
using namespace prp_tape;
constexpr Word PATCH=Word{1}<<62, REVERSE=Word{1}<<63;

Vec3 center(const Contact& c) {
    // The pinned fixture uses a 5³ map. Decode the x-fast, doubled
    // lattice id. Both face-center samples and patches use the center.
    const auto k=c.feature_id&~(PATCH|REVERSE);
    demand(k<1331 && c.kind==ContactKind::QuantizedSdf,"feature contract");
    const Vec3 p{.05*(k%11),.05*((k/11)%11),.05*(k/121)};
    const auto w=(c.feature_id&REVERSE)?c.local_b:c.local_a;
    // Sanity check only. Eligibility below uses the decoded id and
    // old anchors, never the freshly optimized position.
    const auto d=abs(p-w);
    const auto r=(c.feature_id&PATCH)?.05:0.;
    demand(std::max({d.x,d.y,d.z})<=r+1e-12,"witness not on source feature");
    return p;
}

bool keyIn(const Contact& c,const ContactManifold& m) {
    for(unsigned i=0;i<m.count;++i)
        if(c.feature_id==m.contacts[i].feature_id)return true;
    return false;
}

double separationFromHints(const Contact& c,const ContactManifold& previous) {
    const auto p=center(c);
    double best=std::numeric_limits<double>::infinity();
    for(unsigned i=0;i<previous.count;++i) {
        const auto& old=previous.contacts[i];
        const auto d=abs(p-((c.feature_id&REVERSE)?old.local_b:old.local_a));
        best=std::min(best,std::max({d.x,d.y,d.z}));
    }
    return best;
}

struct Depth {
    std::array<double,14> z{};
    double peak{};
    unsigned n{};
    explicit Depth(const ContactManifold& rows) {
        for(unsigned i=0;i<rows.count;++i) {
            const auto& c=rows.contacts[i];
            auto& d=z[normalBucket(c.normal)];
            d=std::max(d,-c.separation);
            peak=std::max(peak,d);
        }
        for(auto x:z)n+=x>0;
    }
};

struct Loss {
    Word admitted{},changed{},geometry{},lost{},shallower{},lowered{},large{},noPen{},
         missed{},shapeMiss{},idealRaw{},idealChanged{},permuted{},unorderedRaw{};
    double worst{};
    std::array<Word,4> where{};
    void append(const Call& c,const ContactManifold& truth,const Depth& before,
                const ContactManifold& trial,const std::vector<Contact>& eligible) {
        admitted+=eligible.size();
        const auto n=c.physical[0];
        demand(eligible.size()<=n,"extra row");
        const bool same=c.matches(trial);
        idealRaw+=same?eligible.size():n;
        idealChanged+=same && eligible.size()<n;
        bool equal_set=trial.count==truth.count;
        for(unsigned i=0;equal_set && i<truth.count;++i) {
            const auto target=encode(truth.contacts[i]);
            bool found=false;
            for(unsigned j=0;j<trial.count;++j)found|=encode(trial.contacts[j])==target;
            equal_set=found;
        }
        // Reducer removes exact geometry duplicates, hence equal cardinality
        // and one match per distinct reference contact imply a bijection.
        unorderedRaw+=equal_set?eligible.size():n;
        if(same){demand(equal_set,"order implies set equality");return;}
        permuted+=equal_set;
        ++changed;
        const Depth after(trial);
        demand(after.peak<=before.peak,"depth increased");
        bool altered=truth.count!=trial.count;
        for(unsigned i=0;i<truth.count;++i) {
            const auto& row=truth.contacts[i];
            bool match=false;
            for(unsigned j=0;j<trial.count;++j)match|=sameGeometry(row,trial.contacts[j]);
            altered|=!match;
            missed+=!match;
            shapeMiss+=std::none_of(eligible.begin(),eligible.end(),[&](const Contact& c) {
                return sameGeometry(row,c);
            });
        }
        geometry+=altered;
        for(unsigned i=0;i<14;++i) {
            demand(after.z[i]<=before.z[i],"new penetration in bucket");
            lost+=before.z[i]>0 && !after.z[i];
            shallower+=after.z[i]>0 && after.z[i]<before.z[i];
        }
        const double delta=1000*(before.peak-after.peak);
        lowered+=delta>0;
        large+=delta>=1;
        noPen+=before.peak>0 && !after.peak;
        if(delta>worst) {
            worst=delta;
            where={c.tick,c.sub,c.a,c.b};
        }
    }
    void print()const {
        std::cout<<admitted<<' '<<changed<<' '<<geometry<<' '<<lost<<' '<<shallower<<' '<<lowered
                 <<' '<<large<<' '<<noPen<<' '<<missed<<' '<<shapeMiss<<' '<<idealRaw
                 <<' '<<idealChanged<<' '<<permuted<<' '<<unorderedRaw<<' '<<worst;
        for(const auto x:where)std::cout<<' '<<x;
        std::cout<<'\n';
    }
};

constexpr unsigned trials=10;
struct Slice {
    Word calls{},raw{},cold{},coldRaw{},nRows{},penetrating{},buckets{},changedId{},priorCalls{};
    std::array<Loss,trials> tests;
    void count(const Call& c,const ContactManifold& ref,const Depth& depths) {
        ++calls;
        raw+=c.physical[0];nRows+=ref.count;
        penetrating+=depths.peak>0;buckets+=depths.n;
        if(!c.history.previous.count) {
            ++cold;coldRaw+=c.physical[0];
        } else {
            ++priorCalls;
            for(unsigned i=0;i<ref.count;++i)changedId+=!keyIn(ref.contacts[i],c.history.previous);
        }
    }
    void emit()const {
        std::cout<<calls<<' '<<raw<<' '<<cold<<' '<<coldRaw<<' '<<nRows<<' '<<penetrating
                 <<' '<<buckets<<' '<<changedId<<' '<<priorCalls<<'\n';
        for(const auto& entry:tests)entry.print();
    }
};

void audit(const std::string& folder) {
    std::ifstream input(folder+"/calls.bin",std::ios::binary),raw(folder+"/witnesses.bin",std::ios::binary);
    raw.exceptions(std::ios::failbit|std::ios::badbit);input.exceptions(std::ios::failbit|std::ios::badbit);
    std::size_t position=0;
    std::array<Slice,4> bins;
    std::vector<Contact> pool;
    std::array<std::vector<Contact>,trials> sub;
    constexpr std::array<unsigned,6> radii{1,2,3,4,6,10};
    Word challenged=0;
    while(input.peek()!=std::char_traits<char>::eof()) {
        const Call c(input,position);
        if(!c.a)continue;
        pool.clear();
        for(Word j=0;j<c.physical[0];++j)pool.push_back(decode(read<Witness>(raw)));
        const auto& prior=c.history.previous;
        const auto replay=[&](const auto& v,bool verify=false) {
            NarrowphaseStats stats{};
            const auto result=reduceContacts(v,c.ta,stats,std::min(c.margin,c.priority),prior.count?&c.history:nullptr);
            if(verify) {
                demand(c.matches(result) && stats.duplicate_contacts==c.physical[1],"true reference mismatch");
                const auto fields=semantic(stats);
                for(unsigned k:{2u,6u,14u,15u,16u,17u,18u,19u,20u,21u,22u})
                    demand(c.physical[k]==fields[k],"counter mismatch");
            }
            return result;
        };
        const auto truth=replay(pool,true);
        const Depth before(truth);
        const unsigned phase=c.tick<=35?1:(c.tick<=65?2:3);
        bins[0].count(c,truth,before);bins[phase].count(c,truth,before);
        for(auto& entries:sub)entries.clear();
        int removed=-1;
        if(before.peak>0) {
            removed=static_cast<int>(std::find(before.z.begin(),before.z.end(),before.peak)-before.z.begin());
            ++challenged;
        }
        for(const auto& row:pool) {
            if(removed<0 || normalBucket(row.normal)!=removed || -row.separation!=before.peak)
                sub[0].push_back(row);
            if(keyIn(row,truth))sub[1].push_back(row);
            if(!prior.count || keyIn(row,prior))sub[2].push_back(row);
            const auto d=separationFromHints(row,prior);
            for(unsigned i=0;i<radii.size();++i)
                if(!prior.count || d<=.05*radii[i])sub[3+i].push_back(row);
            // Independent full-copy control verifies call indexing.
            sub.back().push_back(row);
        }
        for(unsigned m=0;m<trials;++m) {
            const auto attempt=replay(sub[m]);
            if(m==0 && removed>=0) {
                demand(!c.matches(attempt) && Depth(attempt).z[removed]<before.peak,"missed negative");
            }
            if(m+1==trials)demand(c.matches(attempt),"copy mismatch");
            for(unsigned i:{0U,phase})bins[i].tests[m].append(c,truth,before,attempt,sub[m]);
        }
    }
    demand(challenged>0 && bins[0].calls==52337 && position==6157251 &&
           raw.peek()==std::char_traits<char>::eof(),"incomplete tape");
    std::cout<<std::setprecision(17);
    for(const auto& b:bins)b.emit();
}
}

int main(int argc,char** argv)try {
    demand(argc==2,"calls and witnesses folder");
    audit(argv[1]);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
