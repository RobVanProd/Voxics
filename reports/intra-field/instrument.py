"""Build exact work/ownership/failure receipts outside the engine source tree."""
from pathlib import Path
import sys

source,out=map(Path,sys.argv[1:])
s=source.read_text()
header=r'''
#include <atomic>
#include <iostream>
#include <set>
#include <thread>
#include <vector>

namespace {
std::atomic<std::size_t> evaluations{0};
struct Wave {
    std::vector<std::thread::id> owners;
};
std::vector<Wave> waves;
bool inject=false; // changed only by the submitting thread before native dispatch
}
void reset_probe(bool fail){
    evaluations.store(0,std::memory_order_relaxed);
    waves.clear();
    inject=fail;
}
void print_probe(const char* path){
    std::set<std::thread::id> participants;
    std::size_t jobs=0;
    for(const auto& wave:waves){
        jobs+=wave.owners.size();
        for(const auto& id:wave.owners){
            if(id==std::thread::id{})throw std::runtime_error("a field chunk did not drain");
            participants.insert(id);
        }
    }
    if(jobs&&participants.size()<2)throw std::runtime_error("probe did not observe background workers");
    if(participants.size()>4||waves.size()>2)throw std::runtime_error("native worker or dispatch budget exceeded");
    std::cout<<"path="<<path<<" evaluations="<<evaluations.load(std::memory_order_relaxed)
             <<" dispatches="<<waves.size()<<" chunks="<<jobs<<" workers="<<participants.size()<<'\n';
}
'''
a='''    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {'''
assert s.count(a)==1
s=s.replace(a,a+'\n        evaluations.fetch_add(1,std::memory_order_relaxed);')
a='''        field_workers->parallelFieldJobs((jobs.size()+chunk-1)/chunk,compute_chunk);'''
b='''        const auto chunks=(jobs.size()+chunk-1)/chunk;
        auto& wave=waves.emplace_back(Wave{std::vector<std::thread::id>(chunks)});
        field_workers->parallelFieldJobs(chunks,[&](std::size_t job){
            wave.owners[job]=std::this_thread::get_id();
            if(inject&&(job==1||job+1==chunks))
                throw std::runtime_error("injected node chunk "+std::to_string(job));
            compute_chunk(job);
        });'''
assert s.count(a)==1
out.write_text(header+s.replace(a,b))
