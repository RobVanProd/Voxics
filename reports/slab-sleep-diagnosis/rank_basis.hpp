#pragma once
#include "voxics/math.hpp"
namespace rank_trial {
struct Basis {voxics::Quat rotation;bool voxel_is_b{};};
inline thread_local const Basis* current=nullptr;
struct InPlane {
    Basis value;
    const Basis* old;
    InPlane(voxics::Quat q,bool b):value{q,b},old(current){current=&value;}
    ~InPlane(){current=old;}
};
}
