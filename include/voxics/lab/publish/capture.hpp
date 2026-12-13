#pragma once

#include "voxics/lab/publish/volume.hpp"

#include <iosfwd>

namespace voxics::lab::publish {
// Whitespace-separated version 1 exchange format. File I/O isn't part of
// the publication path. A reader can retain one event at a time.
struct Initial {
    Layout layout;
    std::vector<Source> sources;
};
void writeInitial(std::ostream&,const Initial&);
void writeEvent(std::ostream&,const Event&);
void writeEnd(std::ostream&,std::uint64_t revision);

Initial readInitial(std::istream&);
bool readEvent(std::istream&,Event&,std::uint64_t previous,int capacity);

// Independent expansion of the finished trees, boxes, panels and inventory.
// Run outside timing. Throws on missing, duplicate or stale material.
void audit(const Volume&);
} // namespace voxics::lab::publish
