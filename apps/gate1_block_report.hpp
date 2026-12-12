#pragma once
#include "voxics/world.hpp"
#include <algorithm>
#include <array>
#include <ostream>

namespace voxics::block_report {
struct Counter {const char* name;std::uint64_t ContactBlockMetrics::*member;};
constexpr std::array counters{
    Counter{"impact_trials",&ContactBlockMetrics::impact_trials},
    Counter{"impact_accepts",&ContactBlockMetrics::impact_accepts},
    Counter{"load_trials",&ContactBlockMetrics::load_trials},
    Counter{"load_accepts",&ContactBlockMetrics::load_accepts},
    Counter{"capacity",&ContactBlockMetrics::capacity},
    Counter{"invalid",&ContactBlockMetrics::invalid},
    Counter{"exhausted",&ContactBlockMetrics::exhausted},
    Counter{"residual",&ContactBlockMetrics::residual},
    Counter{"seeded_rows",&ContactBlockMetrics::seeded_rows},
    Counter{"seeded_matches",&ContactBlockMetrics::seeded_matches},
    Counter{"linearizations",&ContactBlockMetrics::linearizations},
    Counter{"impact_stages",&ContactBlockMetrics::impact_stages},
    Counter{"load_lines",&ContactBlockMetrics::load_lines},
    Counter{"parallel_batches",&ContactBlockMetrics::parallel_batches}
};
constexpr std::array linked{
    Counter{"alert_trials",&ContactBlockMetrics::alert_trials},
    Counter{"alert_accepts",&ContactBlockMetrics::alert_accepts},
    Counter{"linked_trials",&ContactBlockMetrics::linked_trials},
    Counter{"linked_accepts",&ContactBlockMetrics::linked_accepts},
    Counter{"linked_rows",&ContactBlockMetrics::linked_rows}
};
struct CoverageCounter {const char* name;std::uint64_t CoverageMetrics::*member;};
constexpr std::array coverage_totals{
    CoverageCounter{"searches",&CoverageMetrics::searches},
    CoverageCounter{"unsupported",&CoverageMetrics::unsupported},
    CoverageCounter{"segment_pairs",&CoverageMetrics::segment_pairs},
    CoverageCounter{"edge_rows",&CoverageMetrics::edge_rows},
    CoverageCounter{"fronts",&CoverageMetrics::fronts}
};
inline void coverageJson(std::ostream& out,const CoverageMetrics& sum) {
    out<<",\n  \"research_collision_coverage\": {\"enabled\": true";
    for(const auto& c:coverage_totals)out<<", \""<<c.name<<"\": "<<(sum.*(c.member));
    out<<", \"scope\": \"Forward counts only. Fronts request component seeds; not necessarily accepted. "
       <<"Edge rows enter existing row budgets. First event and digest are per tick.\"}";
}

inline void linkedJson(std::ostream& out,const ContactBlockMetrics& sum) {
    out<<",\n  \"research_linked_rubble\": {\"enabled\": true";
    for(const auto& c:linked)out<<", \""<<c.name<<"\": "<<(sum.*(c.member));
    out<<", \"largest_graph_heap\": "<<sum.largest_graph_heap
       <<", \"largest_alert_heap\": "<<sum.largest_alert_heap
       <<", \"scope\": \"Subsets of block totals. Largest extra heap per graph or pair; conservative "
         "aggregate bounds included in dispatch_peak_bytes. Worker stacks excluded.\"}";
}
inline void add(ContactBlockMetrics& sum,const ContactBlockMetrics& row) {
    for(const auto& c:linked)sum.*(c.member)+=row.*(c.member);
    sum.largest_graph_heap=std::max(sum.largest_graph_heap,row.largest_graph_heap);
    sum.largest_alert_heap=std::max(sum.largest_alert_heap,row.largest_alert_heap);
    for(const auto& c:counters)sum.*(c.member)+=row.*(c.member);
    sum.dispatch_peak_bytes=std::max(sum.dispatch_peak_bytes,row.dispatch_peak_bytes);
}
inline void header(std::ostream& out) {
    for(const auto& c:counters)out<<",block_"<<c.name;
    out<<",block_dispatch_peak_bytes";
}
inline void csv(std::ostream& out,const ContactBlockMetrics& row) {
    for(const auto& c:counters)out<<','<<(row.*(c.member));
    out<<','<<row.dispatch_peak_bytes;
}
inline void json(std::ostream& out,const ContactBlockMetrics& sum) {
    out<<",\n  \"research_contact_blocks\": {\"enabled\": true";
    for(const auto& c:counters)out<<", \""<<c.name<<"\": "<<(sum.*(c.member));
    out<<", \"dispatch_peak_bytes\": "<<sum.dispatch_peak_bytes
       <<", \"warm_note\": \"warm_hits count cache correspondences; seeded_matches count those passed "
         "through a component solve before the one warm application; neither counts cold seeds as hits.\"}";
}

// Accompany the selected build in both observers, independently of
// whether a contact-block policy is enabled in the physical configuration.
struct Work {
    const bool fixed=World::fixedWorkEnabled();
    std::size_t history{},velocity{};

    void header(std::ostream& out)const {
        if(fixed)out<<",fixed_history_peak_bytes,fixed_velocity_peak_bytes";
    }
    void sample(std::ostream& out,const StepMetrics& m) {
        if(!fixed)return;
        out<<','<<m.fixed_history_peak_bytes<<','<<m.fixed_velocity_peak_bytes;
        history=std::max(history,m.fixed_history_peak_bytes);
        velocity=std::max(velocity,m.fixed_velocity_peak_bytes);
    }
    void json(std::ostream& out)const {
        if(fixed)out<<",\n  \"research_fixed_work\": {\"enabled\": true,"
            " \"fixed_history_peak_bytes\": "<<history<<", \"fixed_velocity_peak_bytes\": "<<velocity
            <<", \"capacity_scope\": \"Additional array maxima included in memory_bytes. History includes "
            "the scheduled query list. Velocity excludes dispatch arrays, recorded separately. These peaks "
            "need not coincide and are not a bound on process RSS.\"}";
    }
};
} // namespace voxics::block_report
