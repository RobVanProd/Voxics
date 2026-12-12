#pragma once

#include "scene.hpp"
#include <span>

namespace voxics::game {
int toolAt(int x,int y,int w,int h);
void overlay(std::span<Color> pixels,int w,int h,const Snapshot& s,const Hud& hud);
}
