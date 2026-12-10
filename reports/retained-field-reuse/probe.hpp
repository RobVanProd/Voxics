#pragma once
#include <chrono>
#include <cstdint>
namespace probe {
using Clock=std::chrono::steady_clock;
struct Counts {
    std::uint64_t retained_ns{},retained_evals{},detached_evals{},copied_bricks{},rebuilt_bricks{};
};
inline thread_local Counts* tally=nullptr;
inline thread_local bool retained=false;
struct Retained {
    Clock::time_point start{};
    Retained() {if(tally){retained=true;start=Clock::now();}}
    ~Retained(){
        if(!tally)return;
        tally->retained_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        retained=false;
    }
};
}
