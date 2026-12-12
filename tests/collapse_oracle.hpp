#pragma once

#include "overlap_oracle.hpp"
#include "voxics/lab/collapse/simulation.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

// Test-only observer. This file knows nothing about the fast run collision
// path. It measures the oriented cubes in the original BrickMaps using the
// existing independent 15-axis voxel test, including moving vs. retained.
namespace voxics::lab::collapse::test {
struct Overlap {
    double voxel{},retained{},floor{};
    std::uint64_t samples{};
    int a{-1},b{-1};
};

class Observer {
    using Axes=overlap_oracle_detail::Axes;
    struct View {
        Transform grid;
        Axes axes;
        Aabb bounds;
        bool fixed{};
        int id;
    };
    std::vector<Aabb> local_;
    std::vector<std::vector<IVec3>> voxels_;
    std::vector<View> bodies_;
public:
    explicit Observer(const Building& scene) {
        for(const auto& p:scene.pieces) {
            auto& solid=voxels_.emplace_back(p.map.solidVoxels());
            auto& box=local_.emplace_back();
            for(auto r:solid) {
                box.include(metric(r));
                box.include(metric(r+IVec3{1,1,1}));
            }
            if(solid.empty() || solid.size()!=p.map.solidVoxelCount())
                throw std::runtime_error("invalid cell count");
        }
    }

    Overlap measure(const Simulation& sim) {
        using namespace overlap_oracle_detail;
        const auto& pieces=sim.building().pieces;
        Overlap out;
        bodies_.clear();
        double half=cell*.5;
        std::uint64_t total=sim.crumbled();
        for(int i=0;i<int(pieces.size());++i) {
            auto& b=sim.bodies()[i];
            if(!b.visible()) continue;
            total+=voxels_[i].size();
            double norm=dot(Vec3{b.rotation.x,b.rotation.y,b.rotation.z},
                            Vec3{b.rotation.x,b.rotation.y,b.rotation.z})+b.rotation.w*b.rotation.w;
            if(!finite(b.position)||!finite(b.velocity)||!finite(b.rotation)||!finite(b.omega)||
               std::abs(norm-1)>1e-10) throw std::runtime_error("invalid transform or velocity");
            Transform g=b.grid(pieces[i]);
            Axes axes=boxAxes(g.rotation);
            Aabb bounds=transformed(local_[i],g);
            bodies_.push_back({g,axes,bounds,b.phase==Phase::Fixed,i});
            if(bounds.min.y<0) {
                double support=(std::abs(axes[0].y)+std::abs(axes[1].y)+std::abs(axes[2].y))*half;
                for(auto r:voxels_[i]) {
                    Vec3 v=g.apply(metric(r)+Vec3{half,half,half});
                    out.floor=std::max(out.floor,support-v.y);
                }
            }
        }
        if(total!=sim.building().voxel_count) throw std::runtime_error("lost or duplicated material");

        for(int i=0;i<int(bodies_.size());++i) for(int j=i+1;j<int(bodies_.size());++j) {
            const View* s=&bodies_[i];
            const View* t=&bodies_[j];
            if((s->fixed && t->fixed)||!s->bounds.overlaps(t->bounds)) continue;
            if(voxels_[s->id].size()>voxels_[t->id].size()) std::swap(s,t);
            const auto& a=pieces[s->id].map;
            const auto& b=pieces[t->id].map;
            Transform ab{t->grid.inverse(s->grid.position),conjugate(t->grid.rotation)*s->grid.rotation};
            Transform ba{s->grid.inverse(t->grid.position),conjugate(s->grid.rotation)*t->grid.rotation};
            auto crop=transformed(local_[t->id],ba);
            IVec3 first,last;
            bool overlaps=true;
            for(int d=0;d<3;++d)
                overlaps=overlaps && candidateRange(crop.min[d],crop.max[d],cell,a.dimensions()[d],first[d],last[d]);
            if(!overlaps) continue;
            const PairAxes axes(s->axes,cell,t->axes,cell);
            Vec3 extent;
            for(int d=0;d<3;++d) for(int e=0;e<3;++e)
                extent[d]+=half*std::abs(dot(t->axes[d],s->axes[e]));
            for(int z=first.z;z<=last.z;++z) for(int y=first.y;y<=last.y;++y)
                for(int x=first.x;x<=last.x;++x) {
                    if(!a.occupied(x,y,z)) continue;
                    Vec3 p=metric({x,y,z})+Vec3{half,half,half};
                    Vec3 q=ab.apply(p);
                    IVec3 low,high;
                    bool ok=true;
                    for(int d=0;d<3;++d)
                        ok=ok && candidateRange(q[d]-extent[d],q[d]+extent[d],cell,b.dimensions()[d],low[d],high[d]);
                    if(!ok) continue;
                    const Vec3 center=s->grid.apply(p);
                    for(int k=low.z;k<=high.z;++k) for(int l=low.y;l<=high.y;++l) for(int m=low.x;m<=high.x;++m) {
                        if(!b.occupied(m,l,k)) continue;
                        ++out.samples;
                        Vec3 delta=t->grid.apply(metric({m,l,k})+Vec3{half,half,half})-center;
                        const auto depth=axes.overlap(delta);
                        if(!depth) continue;
                        if(s->fixed || t->fixed) out.retained=std::max(out.retained,*depth);
                        else if(*depth>out.voxel) {
                            out.voxel=*depth;
                            out.a=s->id;out.b=t->id;
                        }
                    }
                }
        }
        return out;
    }
};
} // namespace voxics::lab::collapse::test
