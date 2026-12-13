#pragma once

#include "scene.hpp"

#include <cstddef>
#include <filesystem>
#include <string_view>

namespace voxics::game {

// OBJ artwork is applied to a fresh copy of the authored mesh set. The
// physical kit and current world are read-only. A failed import is atomic.
struct ArtResult { size_t parts{},triangles{}; };
inline constexpr size_t artBytes=16*1024*1024;
ArtResult loadArt(Scenery&,const Building&,std::string_view source);
#ifndef __EMSCRIPTEN__
ArtResult loadArtFile(Scenery&,const Building&,const std::filesystem::path&);
#endif

} // namespace voxics::game
