#pragma once
#include <array>
#include <cstdint>
#include <thread>
namespace probe {
struct Slot {
    std::uint64_t calls{},copied{};
    std::thread::id thread{};
    const void* old_owner{};
};
struct Work { std::array<Slot,4> slots; };
inline Work* active=nullptr;
inline thread_local Slot* slot=nullptr;
struct Start {
    Start(std::size_t i,const void* old){
        if(!active)return;
        slot=&active->slots.at(i);
        slot->thread=std::this_thread::get_id();
        slot->old_owner=old;
    }
    ~Start(){slot=nullptr;}
};
}
