#pragma once
#include <chrono>
#include <cstdint>
#include <utility>
namespace phase {
using Steady=std::chrono::steady_clock;
using ns=std::chrono::nanoseconds;
struct Counts {
    std::uint64_t preconnect{},map_copy{},connector_write{},postconnect{},anchor_bounds{},anchor_crop{},
                  anchor_mass{},anchor_validate{},anchor_guard{},loose_bounds{},loose_crop{},loose_mass{},
                  loose_validate{},remove{},retained_mass{},retained_field{},stage_copy{},handoff{},child_field{},child_live_mass{};
    std::uint64_t initial_bricks{},initial_bonds{},post_bricks{},post_bonds{},anchor_cells{},anchor_writes{},
                  anchor_surface{},anchor_moments{},anchor_bytes{},loose_cells{},loose_writes{},guard_cells{};
};
inline Counts* active=nullptr;
struct Timer {
    using V=std::uint64_t Counts::*;
    V member;
    Steady::time_point start;
    explicit Timer(V m):member(active?m:nullptr),start(member?Steady::now():Steady::time_point{}) {}
    void stop() {
        if(!member)return;
        (active->*std::exchange(member,nullptr))+=std::chrono::duration_cast<ns>(Steady::now()-start).count();
    }
    ~Timer(){stop();}
};
}
