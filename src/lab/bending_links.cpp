#include "voxics/lab/bending_links.hpp"
#include "voxics/lab/connectivity.hpp"
#include "voxics/lab/gravity_links.hpp"
#include "voxics/lab/live_split.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace voxics::lab {
namespace {
bool canonical(IVec3 a,IVec3 b){return std::tie(a.z,a.y,a.x)<std::tie(b.z,b.y,b.x);}
constexpr IVec3 right{1,0,0},left{-1,0,0};
constexpr std::array side{IVec3{0,1,0},IVec3{0,-1,0},IVec3{0,0,1},IVec3{0,0,-1}};

void validate(const Body& source,const ToyBendingModel& model) {
    if(source.kind!=BodyKind::Voxel||!source.is_static)
        throw std::invalid_argument("toy bending links require a static voxel body");
    const auto d=source.map.dimensions();
    if(d.x>64||d.y>64||d.z>64||source.map.solidVoxelCount()>4096||
       model.links.empty()||model.links.size()>32||model.anchors.empty()||model.anchors.size()>32)
        throw std::invalid_argument("toy bending requires explicit anchors and links within its compact bounds");
    for(auto a:model.anchors)
        if(!source.map.occupied(a))throw std::invalid_argument("toy bending anchors must be occupied");
    if(analyzeConnectivity(source.map).islands.size()!=1)
        throw std::invalid_argument("toy bending source must have one connected island");
}
} // namespace

std::vector<ToyBendingReading> inspectToyBending(const World& world,const ToyBendingModel& model) {
    const auto& source=world.body(model.source);
    validate(source,model);
    const Vec3 local_g=inverseRotate(source.orientation,world.config().gravity);
    const double noise=std::abs(local_g.y)*1e-12;
    if(!finite(local_g)||local_g.y>0||std::abs(local_g.x)>noise||std::abs(local_g.z)>noise)
        throw std::invalid_argument("toy bending accepts only zero or local downward gravity");
    const Vec3 g{0,local_g.y,0}; // permitted roundoff about the exact planar model
    auto ordered=model.links;
    std::sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return canonical(a.voxel,b.voxel);});
    std::vector<ToyBendingReading> readings;
    for(std::size_t i=0;i<ordered.size();++i) {
        const auto [p,capacity]=ordered[i];
        if((i&&ordered[i-1].voxel==p)||!source.map.inBounds(p)||!(capacity>0)||!std::isfinite(capacity))
            throw std::invalid_argument("invalid, duplicate, or nonfinite toy bending link");
        if(!source.map.occupied(p))continue;
        if(std::ranges::find(model.anchors,p)!=model.anchors.end()||
           !source.map.occupied(p+left)||!source.map.occupied(p+right)||
           std::ranges::any_of(side,[&](IVec3 d){return source.map.occupied(p+d);}))
            throw std::invalid_argument("toy bending link must be an unbranched horizontal X neck");
        BrickMap tentative=source.map;
        tentative.setVoxel(p,0);
        const auto cut=analyzeConnectivity(tentative,model.anchors);
        if(cut.islands.size()!=2||std::ranges::count_if(cut.islands,[](const auto& v){return v.anchored();})!=1)
            throw std::invalid_argument("toy bending requires exactly one uniquely detached island");
        const auto piece=std::ranges::find_if(cut.islands,[](const auto& v){return !v.anchored();});
        const int sign=piece->cells.front().x>p.x?1:-1;
        if(std::ranges::any_of(model.anchors,[&](IVec3 a){return sign*(a.x-p.x)>=0;}))
            throw std::invalid_argument("toy bending anchors must be opposite the detached side");
        Vec3 first_moment{};
        double mass=0;
        for(auto cell:piece->cells) {
            const auto d=cell-p; // differences of voxel centers, in lattice cell lengths
            if(sign*d.x<=0)throw std::invalid_argument("toy bending payload wraps across the connector plane");
            const auto material=static_cast<std::uint16_t>(source.map.voxel(cell)&BrickMap::material_mask);
            const double m=source.map.material(material).density/toy_link_density_unit;
            mass+=m;
            first_moment+=m*Vec3{double(d.x),double(d.y),double(d.z)};
        }
        if(!(mass>0)||!std::isfinite(mass)||!finite(first_moment))
            throw std::domain_error("nonfinite toy bending mass or first moment");
        if(std::abs(first_moment.z)>mass*1e-12)
            throw std::invalid_argument("toy bending rejects off-plane torsion");
        // Sum(r_i × m_i*g) = Sum(m_i*r_i) × g. Keep the sign through
        // accumulation. Comparing weight, distance alone or a sum of
        // unsigned moments would describe a different rule.
        const Vec3 torque=cross(first_moment,g);
        const double weight=std::abs(g.y)*mass;
        const double lever=first_moment.x/mass;
        if(!finite(torque)||!std::isfinite(weight)||!std::isfinite(lever)||!std::isfinite(std::abs(torque.z)/capacity))
            throw std::domain_error("nonfinite toy bending observation");
        readings.push_back({p,piece->cells.size(),mass,lever,weight,torque.z==0?0:torque.z,capacity});
    }
    return readings;
}

ToyBendingStep stepToyBending(World& world,const ToyBendingModel& model) {
    ToyBendingStep step;
    step.source_tick=world.tick();
    step.readings=inspectToyBending(world,model);
    const ToyBendingReading* choice=nullptr;
    for(const auto& link:step.readings)
        if(std::abs(link.signed_z_moment)>link.capacity&&
           (!choice||std::abs(link.signed_z_moment)/link.capacity>std::abs(choice->signed_z_moment)/choice->capacity))
            choice=&link;
    if(choice){
        step.opened=choice->voxel;
        step.released=StaticSplitExperiment::cut(world,model.source,*step.opened,model.anchors);
    }
    step.physics=world.step();
    return step;
}
} // namespace voxics::lab
