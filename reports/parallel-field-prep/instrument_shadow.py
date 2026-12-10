"""Generate a verification/attribution-only copy. Never modifies a source tree."""
from pathlib import Path
import sys
source,out=map(Path,sys.argv[1:])
s=source.read_text()
before='    const auto build=[&](std::size_t i) {\n        const auto& slot=jobs[i];\n        *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);\n    };'
after='''    std::array<std::thread::id,jobs.size()> participants{};
    std::array<long long,jobs.size()> samples{};
    const auto build=[&](std::size_t i) {
        const auto& slot=jobs[i];
        if(!shadow_diagnostics){
            *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);
            return;
        }
        participants[i]=std::this_thread::get_id();
        if(shadow_mode==3&&(i==1||i==3))
            throw std::runtime_error("injected field job "+std::to_string(i));
        const auto start=std::chrono::steady_clock::now();
        *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);
        samples[i]=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    };'''
assert s.count(before)==1
s=s.replace(before,after)
before='    if(prefer_nodes&&staged.narrowphase_executor_&&job_count==2) {'
assert s.count(before)==1
s=s.replace(before,'    const auto launch=[&]{\n'+before)
before='    }else if(staged.narrowphase_executor_&&job_count>1) {'
assert s.count(before)==1
s=s.replace(before,'    }else if(shadow_mode!=2&&staged.narrowphase_executor_&&job_count>1) {')
before='    std::vector<std::vector<BodyId>> children;'
after='''    };
    const auto describe=[&](const char* status){
        if(!shadow_diagnostics)return;
        auto ids=std::vector(participants.begin(),participants.begin()+job_count);
        if(std::count(ids.begin(),ids.end(),std::thread::id{})!=0)
            throw std::runtime_error("a field job did not drain");
        std::ranges::sort(ids);
        const auto unique=std::ranges::unique(ids).begin()-ids.begin();
        if(job_count==4&&unique<2)throw std::runtime_error("field preparation did not use background workers");
        std::cout<<"jobs status="<<status<<" count="<<job_count<<" unique_worker_ids="<<unique;
        for(std::size_t i=0;i<job_count;++i)std::cout<<" slot"<<i<<"_ns="<<samples[i];
        std::cout<<'\\n';
    };
    try{launch();}catch(...){describe("failed-and-drained");throw;}
    describe("ready");

    std::vector<std::vector<BodyId>> children;'''
assert s.count(before)==1
s=s.replace(before,after)
out.write_text('#include <chrono>\n#include <iostream>\nextern unsigned shadow_mode;\nextern bool shadow_diagnostics;\n'+s)
