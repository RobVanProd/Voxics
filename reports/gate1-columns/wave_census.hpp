#pragma once
// Number of active lanes, not instructions, latency or speedup.
#include "pair_profile.hpp"
#include <algorithm>
#include <bit>
#include <vector>
namespace wave_census {
using namespace prp_tape;
struct Patch {
    std::array<unsigned,8> trials{};
    std::array<unsigned,8> accept{};
};
struct Direction {
    std::vector<Patch> patches;
    unsigned samples{},final{};
};
struct Groups {
    Word samples{},seeds{},lines{},slopes{},final{};
    auto packed()const {return std::array<Word,5>{samples,seeds,lines,slopes,final};}
};
struct Packing {
    unsigned width;
    Groups lock{},regroup{};
    unsigned up(unsigned n)const {return (n+width-1)/width*width;}
    void record(const Direction& d) {
        const unsigned n=d.patches.size();
        lock.samples+=up(d.samples);
        lock.seeds+=6*up(n); // five scalar trials, one winning slope
        lock.final+=up(n); // hypothetical lockstep all, not early emission
        regroup.samples+=up(d.samples);
        regroup.seeds+=6*up(n);
        regroup.final+=up(d.final);
        // For a given iteration every packet issues up to its largest
        // number of backtracks. Accepted slopes can wait for reconvergence.
        std::array<std::array<unsigned,8>,8> lines{};
        std::array<unsigned,8> success{};
        for(unsigned i=0;i<n;i+=width) {
            std::array<unsigned,8> longest{},some{};
            for(unsigned j=i;j<std::min(i+width,n);++j) {
                const Patch& p=d.patches[j];
                for(unsigned k=0;k<8;++k) {
                    longest[k]=std::max(longest[k],p.trials[k]);
                    some[k]|=p.accept[k];
                    for(unsigned s=0;s<p.trials[k];++s)++lines[k][s];
                    success[k]+=p.accept[k];
                }
            }
            for(unsigned k=0;k<8;++k) {
                lock.lines+=longest[k]*width;
                lock.slopes+=some[k]*width;
            }
        }
        // Idealized compaction within the same direction only, not across
        // independent body pairs. No penalty charged for moving lane state.
        for(unsigned k=0;k<8;++k) {
            for(auto m:lines[k])regroup.lines+=up(m);
            regroup.slopes+=up(success[k]);
        }
    }
};
struct Cells {
    Word queried{},valid{},zero{},half{},affine{},axial{},negative{};
    void record(const auto& trial) {
        ++queried;
        if(!trial.base)return;
        ++valid;
        const auto* p=trial.base;
        const int dx=p[1]-p[0],dy=p[12]-p[0],dz=p[144]-p[0];
        unsigned count=0;
        bool simple=true;
        for(int k=0;k<2;++k)for(int j=0;j<2;++j)for(int i=0;i<2;++i) {
            int v=p[i+12*j+144*k];
            count+=v==0;
            simple&=v==p[0]+i*dx+j*dy+k*dz;
        }
        zero+=count;half+=count>=4;affine+=simple;
        axial+=simple && (int(dx!=0)+int(dy!=0)+int(dz!=0)==1);
        negative+=trial.value<0;
    }
    auto packed()const {return std::array<Word,7>{queried,valid,zero,half,affine,axial,negative};}
};
struct Queries {
    Word n{},negative{},positive_far{},value_far{},unsafe{},degenerate{};
    void record(const SdfQuery& q,double margin) {
        ++n;negative+=q.field_value<0;
        positive_far+=q.field_value>=0 && q.distance>margin;
        value_far+=q.field_value>margin;
        unsafe+=q.field_value>margin && !(q.distance>margin);
        degenerate+=q.status!=SdfStatus::Valid;
    }
    auto packed()const {return std::array<Word,6>{n,negative,positive_far,value_far,unsafe,degenerate};}
};
struct Census {
    Groups used;
    Packing four{4},eight{8};
    std::array<Word,9> degrees{};
    std::array<Word,65> calls{};
    Word directions{},patch_dirs{},max_patches{},max_samples{},limits{};
    Queries sample,final;
    Cells initial,trial;
    void record(const Direction& d) {
        ++directions;patch_dirs+=!d.patches.empty();
        max_patches=std::max<Word>(max_patches,d.patches.size());
        max_samples=std::max<Word>(max_samples,d.samples);
        used.samples+=d.samples;used.final+=d.final;used.seeds+=6*d.patches.size();
        for(const auto& p:d.patches) {
            unsigned count=0,passed=0;
            for(unsigned i=0;i<8;++i) {
                count+=p.trials[i];passed+=p.accept[i];
                demand(!p.accept[i] || p.trials[i],"impossible accept");
            }
            used.lines+=count;used.slopes+=passed;
            ++degrees.at(passed);++calls.at(count);
        }
        four.record(d);eight.record(d);
    }
    void report()const {
        const auto print=[](const char* name,const auto& data){
            std::cout<<"P "<<name;
            for(auto x:data)std::cout<<' '<<x;
            std::cout<<'\n';
        };
        print("layout",std::array<Word,5>{directions,patch_dirs,max_patches,max_samples,limits});
        print("used",used.packed());
        print("lock4",four.lock.packed());print("lock8",eight.lock.packed());
        print("regroup4",four.regroup.packed());print("regroup8",eight.regroup.packed());
        print("degrees",degrees);print("trials",calls);
        print("sample",sample.packed());print("final",final.packed());
        print("seed_cells",initial.packed());print("trial_cells",trial.packed());
    }
};
inline Census total;
} // namespace wave_census
