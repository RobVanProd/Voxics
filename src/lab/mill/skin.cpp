#include "state.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace voxics::lab::mill {
namespace {
using Islands=std::vector<std::vector<Cell>>;

void flood(std::span<unsigned char> marks,Cell seed,std::vector<Cell>& part) {
    auto side=marks[seed];
    marks[seed]=0;
    part.push_back(seed);
    for(std::size_t k=0;k<part.size();++k) for(int d:adj) {
        Cell c=part[k]+d;
        if(marks[c]==side) {
            marks[c]=0;
            part.push_back(c);
        }
    }
}

// An existing body stores cells in source order, even after a new cut.
// Follow both preceding rows once, joining overlapping X intervals of
// the same fracture side. The empty apron separates consecutive rows.
Islands splitRuns(std::span<const Cell> cells,std::span<unsigned char> marks) {
    struct Range {
        Cell begin,end;
        int parent,count;
        int island=-1;
    };
    std::vector<Range> runs;
    runs.reserve(cells.size()/4);
    int y=0,z=0;
    for(std::size_t i=0;i<cells.size();) {
        Cell begin=cells[i++];
        auto side=marks[begin];
        if(!side) continue;
        Cell end=begin+1;
        while(i<cells.size() && cells[i]==end && marks[end]==side) {++i;++end;}
        int id=int(runs.size()),root=id;
        runs.push_back({begin,end,id,end-begin});
        auto join=[&](int& first,int step) {
            while(first<id && runs[first].end<=begin-step) ++first;
            for(int k=first;k<id && runs[k].begin<end-step;++k) {
                if(marks[runs[k].begin]!=side) continue;
                int p=k;
                while(runs[p].parent!=p) {
                    runs[p].parent=runs[runs[p].parent].parent;
                    p=runs[p].parent;
                }
                if(p==root) continue;
                // The earliest seed always survives the union, even if
                // the current span bridges two previously separate runs.
                if(p<root) std::swap(root,p);
                runs[p].parent=root;
                runs[root].count+=runs[p].count;
            }
        };
        join(z,sx);
        join(y,plane);
    }
    Islands parts;
    for(auto& run:runs) {
        // Each parent precedes its children, so one forward pass suffices.
        run.parent=runs[run.parent].parent;
        auto& root=runs[run.parent];
        if(root.island<0) {
            root.island=int(parts.size());
            auto& part=parts.emplace_back();
            part.reserve(root.count);
            if(root.count<Baker::chipLimit) {
                flood(marks,run.begin,part);
                if(int(part.size())!=root.count) throw std::logic_error("inconsistent mill component");
            }
        }
        if(root.count>=Baker::chipLimit) {
            auto& part=parts[root.island];
            for(Cell c=run.begin;c<run.end;++c) {part.push_back(c);marks[c]=0;}
        }
    }
    return parts;
}
} // namespace

void Baker::canonicalize(std::span<Cell> cells) {
    for(Cell c:cells) order.insert(c);
    std::size_t n=0;
    order.drain([&](std::size_t c) {cells[n++]=Cell(c);});
    if(n!=cells.size()) throw std::logic_error("duplicate source in mill release");
}

// Identical six-neighbor connectivity, with one queue entry per continuous
// x span for bulk releases. Source order picks the first cell of each
// island and therefore its ID. Small pieces and directly struck members
// need the original flood order for chip formation and impulse sums.
std::vector<std::vector<Cell>> Baker::islands(std::span<const Cell> cells,bool ordered) {
    if(!ordered && cells.size()>=chipLimit && std::is_sorted(cells.begin(),cells.end()))
        return splitRuns(cells,marks);
    std::vector<std::vector<Cell>> parts;
    for(Cell seed:cells) if(auto side=marks[seed]) {
        auto& part=parts.emplace_back();
        if(!ordered && cells.size()>=chipLimit) {
            strips.clear();
            int count=0;
            auto extend=[&](Cell c) {
                auto first=c,last=c+1;
                while(marks[first-1]==side) --first;
                while(marks[last]==side) ++last;
                std::fill_n(marks.data()+first,last-first,0);
                strips.push_back({first,last});
                count+=last-first;
                return last;
            };
            extend(seed);
            for(std::size_t i=0;i<strips.size();++i) {
                auto [begin,end]=strips[i];
                for(int d:{sx,-sx,plane,-plane}) {
                    for(auto c=begin+d;c<end+d;) {
                        if(marks[c]==side) c=extend(c);
                        else ++c;
                    }
                }
            }
            part.reserve(count);
            if(count>=chipLimit) {
                // Emit directly in source order. A footprint needs
                // no intermediate list of unsorted individual cells.
                for(auto [begin,end]:strips) order.insert(begin,end);
                order.drain([&](auto c){part.push_back(Cell(c));});
                if(int(part.size())!=count) throw std::logic_error("duplicate mill span");
                continue;
            }
            for(auto [begin,end]:strips) std::fill_n(marks.data()+begin,end-begin,side);
        }
        flood(marks,seed,part);
    }
    return parts;
}

Hit Frame::pick(Vec3 eye,Vec3 direction) const {
    if(!finite(eye)||!finite(direction)||!(lengthSquared(direction)>0)) return {};
    direction=normalized(direction);
    // The ground also occludes. Aim through real windows, holes and rooms.
    double best=direction.y<0?-eye.y/direction.y:std::numeric_limits<double>::infinity();
    Hit result;
    for(const auto& part:parts) {
        Vec3 o=part.pose.inverse(eye),d=inverseRotate(part.pose.rotation,direction);
        auto& bounds=part.skin->bounds;
        double entry=0,exit=best;
        for(int k=0;k<3;++k) {
            if(std::abs(d[k])<1.e-14) {
                if(o[k]<bounds.min[k] || o[k]>bounds.max[k]) exit=-1;
            } else {
                double t=(bounds.min[k]-o[k])/d[k],q=(bounds.max[k]-o[k])/d[k];
                entry=std::max(entry,std::min(t,q));
                exit=std::min(exit,std::max(t,q));
            }
        }
        if(entry>exit+1.e-9) continue;
        for(auto& f:part.skin->panels) {
            int k=f.normal/2,i=(k+1)%3,j=(k+2)%3;
            double sign=(f.normal&1)?-1.:1.;
            if(d[k]*sign>=-1.e-12) continue;
            Vec3 p=corner(f.origin);
            double t=(p[k]-o[k])/d[k];
            if(t<=0 || t>=best) continue;
            Vec3 q=o+d*t-p;
            if(q[i]<-1.e-8 || q[i]>f.width*pitch+1.e-8 ||
               q[j]<-1.e-8 || q[j]>f.height*pitch+1.e-8) continue;
            best=t;
            result={true,part.id,eye+direction*t,rotate(part.pose.rotation,axes[k])*sign,f.material};
        }
    }
    return result;
}
} // namespace voxics::lab::mill
