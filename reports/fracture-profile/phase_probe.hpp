#pragma once
#include <array>
#include <chrono>
#include <cstdint>
namespace probe {
enum Phase {plan,outer,stock,commit,checks,topology,retained,inner,handoff,split,
            shape,construction,field,projection,phase_count};
inline constexpr std::array names{"plan","outer","stock","commit","checks","topology","retained","inner",
                                  "handoff","split","shape","construction","field","projection"};
struct Stats {
    std::array<std::uint64_t,phase_count> elapsed{},calls{};
    std::uint64_t field_bricks{},field_nodes{},distance_evals{};
};
inline thread_local Stats* active=nullptr;
struct Timer {
    using Clock=std::chrono::steady_clock;
    Phase p;
    Stats* s;
    Clock::time_point start;
    explicit Timer(Phase phase):p(phase),s(active),start(s?Clock::now():Clock::time_point{}) {}
    void stop(){
        if(!s)return;
        s->elapsed[p]+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count());
        ++s->calls[p];s=nullptr;
    }
    ~Timer(){stop();}
};
}
