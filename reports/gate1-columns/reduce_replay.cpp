// Replay only the recorded SDF raw witness stream and history. No World or shape.
#include "pair_tape.hpp"
#include <chrono>
#include <iostream>
#include <cmath>
#include <algorithm>
#include <vector>
#include <string>

namespace {
using namespace prp_tape;
using Clock=std::chrono::steady_clock;
struct Sum {
    Word pairs{},history{},candidates{},unique{},rows{},nseconds{},workspace{},max_count{},large{};
    void emit(unsigned i)const {
        std::cout<<i<<' '<<pairs<<' '<<history<<' '<<candidates<<' '<<unique<<' '<<rows<<' '
            <<nseconds<<' '<<workspace<<' '<<max_count<<' '<<large<<'\n';
    }
};

void run(const std::string& prefix) {
    std::ifstream calls(prefix+"/calls.bin",std::ios::binary);
    std::ifstream data(prefix+"/witnesses.bin",std::ios::binary);
    calls.exceptions(std::ios::badbit|std::ios::failbit);
    data.exceptions(std::ios::badbit|std::ios::failbit);
    std::size_t offset=0;
    std::array<Sum,361> frames{};
    std::vector<Witness> raw;
    std::vector<Contact> contacts;
    Word pairs=0,all=0;
    bool mutated=false;
    while(calls.peek()!=std::char_traits<char>::eof()) {
        const Call in(calls,offset);
        ++all;
        if(!in.a)continue;
        ++pairs;
        auto& row=frames[in.tick];
        row.pairs++;
        raw.resize(in.physical[0]);
        if(!raw.empty())
            data.read(reinterpret_cast<char*>(raw.data()),static_cast<std::streamsize>(sizeof(Witness)*raw.size()));
        contacts.resize(raw.size());
        for(std::size_t j=0;j<raw.size();++j)contacts[j]=decode(raw[j]);
        NarrowphaseStats s{};
        const auto* hints=in.history.previous.count?&in.history:nullptr;
        const auto start=Clock::now();
        auto m=reduceContacts(contacts,in.ta,s,std::min(in.priority,in.margin),hints);
        const auto end=Clock::now();
        auto fields=semantic(s);
        demand(in.matches(m),"manifold word mismatch");
        for(unsigned i=0;i<fields.size();++i)if(i==1||i==2||i==6||i>=14)
            demand(fields[i]==in.physical[i],"reducer metadata mismatch");
        if(!mutated && m.count) {
            m.contacts[0].feature_id^=1;
            demand(!in.matches(m),"identity fault accepted");
            m.contacts[0].feature_id^=1;
            m.contacts[0].local_b.z=std::nextafter(m.contacts[0].local_b.z,INFINITY);
            demand(!in.matches(m),"anchor fault accepted");
            mutated=true;
        }
        row.history+=hints!=nullptr;
        row.candidates+=raw.size();
        row.large+=raw.size()>256;
        row.max_count=std::max(row.max_count,static_cast<Word>(raw.size()));
        row.unique+=raw.size()-s.duplicate_contacts;
        row.rows+=s.reduced_contacts;
        row.nseconds+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count();
        row.workspace=std::max(row.workspace,static_cast<Word>(s.manifold_history_workspace_peak_bytes));
    }
    demand(data.peek()==std::char_traits<char>::eof() && mutated && all==63861 && pairs==52337
           && offset==6157251,"incomplete witness stream");
    for(unsigned i=1;i<=360;++i)frames[i].emit(i);
}
}
int main(int argc,char** argv)try {
    prp_tape::demand(argc==2,"usage: reduce_replay EXPORT_DIR");
    run(argv[1]);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
