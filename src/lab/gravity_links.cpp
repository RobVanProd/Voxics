#include "voxics/lab/gravity_links.hpp"
#include "voxics/lab/connectivity.hpp"
#include "voxics/lab/live_split.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace voxics::lab {
namespace {
bool canonical(IVec3 a,IVec3 b){return std::tie(a.z,a.y,a.x)<std::tie(b.z,b.y,b.x);}
constexpr IVec3 above{0,1,0},below{0,-1,0};
constexpr std::array side{IVec3{1,0,0},IVec3{-1,0,0},IVec3{0,0,1},IVec3{0,0,-1}};

void validateModel(const Body& source,const ToyGravityModel& model) {
    if(source.kind!=BodyKind::Voxel||!source.is_static)
        throw std::invalid_argument("toy gravity links require a static voxel body");
    const auto dims=source.map.dimensions();
    if(dims.x>64||dims.y>64||dims.z>64||source.map.solidVoxelCount()>4096||
       model.anchors.size()>32||model.links.size()>32)
        throw std::invalid_argument("toy gravity link bounds exceeded");
    if(model.anchors.empty()||model.links.empty())
        throw std::invalid_argument("toy gravity requires explicit anchors and links");
    for(auto a:model.anchors)
        if(!source.map.occupied(a))throw std::invalid_argument("toy anchor must be occupied");
    if(analyzeConnectivity(source.map).islands.size()!=1)
        throw std::invalid_argument("toy source must have one connected island");
}
} // namespace

std::vector<ToyLinkReading> inspectToyGravity(const World& world,const ToyGravityModel& model) {
    const auto& source=world.body(model.source);
    validateModel(source,model);
    const Vec3 g=inverseRotate(source.orientation,world.config().gravity);
    const double allowed=std::abs(g.y)*1e-12;
    if(!finite(g)||g.y>0||std::abs(g.x)>allowed||std::abs(g.z)>allowed)
        throw std::invalid_argument("toy gravity must be zero or local downward");
    const double g_load=g.y==0?0:-g.y;
    auto ordered=model.links;
    std::sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return canonical(a.voxel,b.voxel);});
    std::vector<ToyLinkReading> readings;
    for(std::size_t i=0;i<ordered.size();++i){
        const auto [p,capacity]=ordered[i];
        if((i&&ordered[i-1].voxel==p)||!(capacity>0)||!std::isfinite(capacity)||!source.map.inBounds(p))
            throw std::invalid_argument("invalid, duplicate, or nonfinite toy link");
        if(!source.map.occupied(p))continue;
        if(std::ranges::any_of(model.anchors,[&](IVec3 a){return a.y<=p.y;})||
           !source.map.occupied(p+above)||!source.map.occupied(p+below)||
           std::ranges::any_of(side,[&](IVec3 d){return source.map.occupied(p+d);}))
            throw std::invalid_argument("toy link must be an unbranched vertical neck below its anchors");
        // Read-only virtual deletion. This intentionally does not solve a general
        // force sharing graph or assign support to redundant load paths.
        BrickMap tentative=source.map;
        tentative.setVoxel(p,0);
        const auto topology=analyzeConnectivity(tentative,model.anchors);
        if(topology.islands.size()!=2||
           std::ranges::count_if(topology.islands,[](const auto& v){return v.anchored();})!=1)
            throw std::invalid_argument("toy link needs exactly one uniquely detached downstream island");
        const auto released=std::ranges::find_if(topology.islands,[](const auto& v){return !v.anchored();});
        double mass_units=0;
        for(auto cell:released->cells) {
            if(cell.y>=p.y)throw std::invalid_argument("toy downstream payload is not entirely below the link");
            const auto material=static_cast<std::uint16_t>(source.map.voxel(cell)&BrickMap::material_mask);
            mass_units+=source.map.material(material).density/toy_link_density_unit;
        }
        const double load=mass_units*g_load;
        if(!(mass_units>0)||!std::isfinite(mass_units)||!std::isfinite(load)||!std::isfinite(load/capacity))
            throw std::domain_error("nonfinite toy gravity reading");
        readings.push_back({p,released->cells.size(),mass_units,load,capacity});
    }
    return readings;
}

ToyGravityStep stepToyGravity(World& world,const ToyGravityModel& model) {
    ToyGravityStep step;
    step.source_tick=world.tick();
    step.readings=inspectToyGravity(world,model);
    const ToyLinkReading* choice=nullptr;
    for(const auto& link:step.readings)
        if(link.load>link.capacity&&(!choice||link.load/link.capacity>choice->load/choice->capacity))
            choice=&link;
    if(choice){
        step.opened=choice->voxel;
        step.released=StaticSplitExperiment::cut(world,model.source,*step.opened,model.anchors);
    }
    step.physics=world.step();
    return step;
}
} // namespace voxics::lab
