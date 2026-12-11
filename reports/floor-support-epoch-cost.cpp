// Measure isolated step cost at the frozen real transition, without changing the solver.
#include "voxics/world.hpp"
#include <algorithm>
#include <iostream>
#include <vector>

using namespace voxics;
struct Record {double t{},n{};unsigned long long trials{},admissions{};};
World prefix(bool option,unsigned workers) {
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;cfg.research_floor_support=option;
    World w(cfg);w.addStaticPlane();
    BrickMap slab({1,4,3},.125,{{0},{128},{256},{384}});
    for(int z=0;z<3;++z)for(int y=0;y<4;++y)slab.setVoxel(0,y,z,0xc01);
    w.addBody(std::move(slab),{{0,3.25,.25},{}});
    for(unsigned i=0;i<153;++i)w.step();
    w.captureBaseline();
    return w;
}
double quantile(std::vector<double> v,double q) {
    std::sort(v.begin(),v.end());
    return v.at(static_cast<std::size_t>(q*(v.size()-1)));
}
int main() {
    std::cout<<"threads,enabled,samples,step_median_us,step_p95_us,narrow_median_us,trials_each,admissions_each\n";
    for(unsigned workers:{1,4}) {
        auto off=prefix(false,workers),on=prefix(true,workers);
        if(on.stateHash()!=off.stateHash())return 1;
        std::vector<double> lt[2],lt_n[2];
        Record last[2]{};
        for(unsigned i=0;i<200;++i)for(unsigned order=0;order<2;++order){
            const auto side=(i+order)%2;
            auto& w=side?on:off;
            w.resetBaseline();const auto m=w.step();
            if((side && (!m.floor_support_trials || m.floor_support_admissions!=1)) ||
               (!side && (m.floor_support_trials || m.floor_support_admissions)) || m.floor_support_overflow)
                return 2;
            if(i>=20) {
                lt[side].push_back(m.tick_ms*1000);lt_n[side].push_back(m.narrowphase_ms*1000);
                last[side]={m.tick_ms,m.narrowphase_ms,m.floor_support_trials,m.floor_support_admissions};
            }
        }
        for(unsigned side=0;side<2;++side){
            std::cout<<workers<<','<<side<<','<<lt[side].size()<<','<<quantile(lt[side],.5)<<','
                <<quantile(lt[side],.95)<<','<<quantile(lt_n[side],.5)<<','
                <<last[side].trials<<','<<last[side].admissions<<'\n';
        }
    }
}
