#include "voxics/lab/toy_support_batch_fixture.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace voxics;
using namespace voxics::lab;
using namespace voxics::lab::batch_checkpoint;
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
std::vector<std::uint64_t> trial(unsigned workers,bool mixed,Layout layout,bool research) {
    Fixture fixture(workers,mixed,layout,research);
    auto& w=fixture.w;
    const auto end=layout==Layout::Slabs?600u:260u;
    std::vector<std::uint64_t> hashes;
    std::array<std::uint64_t,2> sleep{};
    for(unsigned pass=0;pass<2;++pass) {
        w.resetBaseline();
        require(w.stateHash()==fixture.baseline,"baseline replay drift");
        (void)fixture.advance(ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse,pass!=0);
        unsigned admissions=0;
        for(;;) {
            if(!pass)hashes.push_back(w.stateHash());
            else require(hashes.at(w.tick()-boundary-1)==w.stateHash(),"slabs replay drift");
            for(unsigned k=0;k<2;++k)if(!pass&&!sleep[k]&&w.body(child_ids[k]).sleeping)sleep[k]=w.tick();
            if(w.tick()==end)break;
            auto m=w.step();
            require(m.geometry_refreshes==4 && !m.analytic_refresh_queries && !m.position_sdf_queries &&
                    !m.final_sdf_queries && !m.floor_support_overflow,"geometry or scratch budget");
            require(m.floor_support_trials<=29,"single-episode trial budget");
            admissions+=m.floor_support_admissions;
        }
        if(layout==Layout::Slabs)require(admissions==2 && sleep[0]==371 && sleep[1]==371,"slab admission and settling");
        else require(!admissions && sleep[0]==134 && sleep[1]==134,"compact control settling");
    }
    return hashes;
}
int main() {
    for(bool mixed:{false,true})
        require(trial(1,mixed,Layout::Slabs,true)==trial(4,mixed,Layout::Slabs,true),"worker mismatch");
    require(trial(4,false,Layout::Compact,true)==trial(4,false,Layout::Compact,false),"compact control physical hashes changed");
}
