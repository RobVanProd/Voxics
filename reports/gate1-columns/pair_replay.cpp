// Replay only isolated discovery queries. No World::step, cache mutation, integration, or solver.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "pair_tape.hpp"
#include <chrono>
#include <tuple>

namespace {
using namespace prp_tape;

struct Batch {
    std::vector<Call> records;
    std::vector<CollisionShape> shapes;
    std::ifstream witnesses;
    explicit Batch(const std::string& path,bool raw) {
        std::ifstream input(path+"/calls.bin",std::ios::binary);
        input.exceptions(std::ios::failbit|std::ios::badbit);
        std::size_t offset=0;
        records.reserve(64000);
        std::tuple<unsigned,unsigned,unsigned,unsigned> last{};
        while(input.peek()!=std::char_traits<char>::eof()) {
            const auto& c=records.emplace_back(input,offset);
            auto next=std::make_tuple(c.tick,c.sub,c.a,c.b);
            demand(last<next,"pair ordering");last=next;
        }
        demand(records.size()==63861,"incomplete sequence");
        if(raw) {
            witnesses.exceptions(std::ios::badbit|std::ios::failbit);
            witnesses.open(path+"/witnesses.bin",std::ios::binary|std::ios::ate);
            demand(witnesses.tellg()==std::streamoff(offset*sizeof(Witness)),"raw count");
            witnesses.seekg(0);
        }
        Rng rng{0x564f5849U};
        shapes.reserve(216);
        std::size_t total=0;
        for(int i=0;i<216;++i) {
            std::size_t n=0;
            shapes.emplace_back(chunk(i,rng,n));total+=n;
            for(int j=0;j<3;++j)(void)rng.signedUnit();
        }
        demand(total==23368,"wrong world");
    }
};

struct Figures {
    Word sdf{},plane{},raw_sdf{},raw_plane{},n{},duplicates{};
    Work totals{};
    std::uint64_t sdf_ns{},plane_ns{};
    void emit(unsigned t)const {
        std::cout<<"F "<<t<<' '<<sdf<<' '<<plane<<' '<<raw_sdf<<' '<<raw_plane<<' '<<n<<' '<<duplicates;
        for(auto q:totals)std::cout<<' '<<q;
        std::cout<<' '<<sdf_ns<<' '<<plane_ns<<'\n';
    }
};

void run(Batch& batch,bool raw) {
    std::array<Figures,361> rows{};
    bool mutated=false;
    std::vector<Contact> pool;
    for(const auto& call:batch.records) {
        auto& row=rows[call.tick];
        const auto* hints=call.history.previous.count?&call.history:nullptr;
        const CollisionBodyView b{&batch.shapes[call.b-1],call.tb,false};
        const CollisionBodyView a{call.a?&batch.shapes[call.a-1]:nullptr,call.ta,!call.a};
        NarrowphaseStats stats{};
        const auto start=std::chrono::steady_clock::now();
        const auto m=call.a ? collide(a,b,call.margin,stats,call.priority,raw?&pool:nullptr,hints)
                            : collideInfinitePlane(b,call.ta,true,call.margin,stats,call.priority,hints);
        const auto stop=std::chrono::steady_clock::now();
        const auto dt=std::chrono::duration_cast<std::chrono::nanoseconds>(stop-start).count();
        if(!call.matches(m) || semantic(stats)!=call.physical) {
            std::cerr<<call.tick<<'.'<<call.sub<<" pair "<<call.a<<'/'<<call.b<<'\n';
            throw std::runtime_error("changed output or semantic counter");
        }
        if(!mutated && call.a && m.count) {
            auto wrong=m;
            wrong.contacts[0].feature_id^=1;
            demand(!call.matches(wrong),"identity mutation undetected");
            wrong=m;wrong.contacts[0].local_b.x=std::nextafter(m.contacts[0].local_b.x,INFINITY);
            demand(!call.matches(wrong),"one ULP displacement undetected");
            mutated=true;
        }
        const auto work_result=work(stats);
#ifndef PRP_ALTERNATIVE_WORK
        demand(work_result==call.workload,"changed workload");
#endif
        if(call.a) {
            ++row.sdf;row.raw_sdf+=stats.candidate_contacts;row.sdf_ns+=dt;
            if(raw) {
                demand(pool.size()==stats.candidate_contacts,"raw size");
                for(const auto& contact:pool)
                    demand(read<Witness>(batch.witnesses)==encode(contact),"changed raw witness");
            }
        } else {
            ++row.plane;row.raw_plane+=stats.candidate_contacts;row.plane_ns+=dt;
        }
        row.n+=m.count;
        row.duplicates+=stats.duplicate_contacts;
        for(unsigned i=0;i<row.totals.size();++i)row.totals[i]+=work_result[i];
    }
    demand(mutated,"no positive control");
    for(unsigned t=1;t<=360;++t)rows[t].emit(t);
}
} // namespace

int main(int argc,char** argv)try {
    demand(argc==3 && (std::string(argv[2])=="raw" || std::string(argv[2])=="timed"),
           "usage: pair_replay EXPORT_DIR raw|timed");
    const bool raw=std::string(argv[2])=="raw";
    Batch batch(argv[1],raw);
    run(batch,raw);
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
