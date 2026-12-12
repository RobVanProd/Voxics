// Offline diagnostic tape. Explicitly encode fields, never object padding or pointers.
#pragma once
#include "voxics/world.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <span>
#include <stdexcept>

namespace prp_tape {
using namespace voxics;
using Word=std::uint64_t;
static_assert(std::endian::native==std::endian::little);
inline void demand(bool ok,const char* what) {if(!ok)throw std::runtime_error(what);}
inline Word bits(double d) {return std::bit_cast<Word>(d);}
inline double value(Word x) {return std::bit_cast<double>(x);}
using Pose=std::array<Word,7>;
using Witness=std::array<Word,12>;
using Inputs=std::array<Word,8>;
using Physical=std::array<Word,23>;
using Work=std::array<Word,12>;

inline Pose encode(Transform p) {
    const auto t=p.position;const auto q=p.rotation;
    return {bits(t.x),bits(t.y),bits(t.z),bits(q.w),bits(q.x),bits(q.y),bits(q.z)};
}
inline Transform decode(Pose p) {
    return {{value(p[0]),value(p[1]),value(p[2])},{value(p[3]),value(p[4]),value(p[5]),value(p[6])}};
}
inline Witness encode(const Contact& c) {
    return {bits(c.local_a.x),bits(c.local_a.y),bits(c.local_a.z),
            bits(c.local_b.x),bits(c.local_b.y),bits(c.local_b.z),
            bits(c.normal.x),bits(c.normal.y),bits(c.normal.z),
            bits(c.separation),c.feature_id,static_cast<Word>(c.kind)};
}
inline Contact decode(Witness p) {
    demand(p[11]<=2,"unexpected contact kind");
    return {{value(p[0]),value(p[1]),value(p[2])},{value(p[3]),value(p[4]),value(p[5])},
            {value(p[6]),value(p[7]),value(p[8])},value(p[9]),p[10],static_cast<ContactKind>(p[11])};
}
inline Physical semantic(const NarrowphaseStats& s) {
    return {s.candidate_contacts,s.duplicate_contacts,s.reduced_contacts,s.invalid_gradients,s.saturated_queries,
            s.outside_band_queries,s.omitted_normal_groups,s.rejected_speculative_normals,s.rejected_penetrating_normals,
            s.compatible_exit_recoveries,s.compatible_exit_failures,s.projection_failures,
            s.analytic_pairs,s.analytic_contacts,s.manifold_history_buckets,s.manifold_history_matched_hints,
            s.manifold_history_subsets,s.manifold_history_replacements,s.manifold_history_retained_rows,
            s.manifold_history_area_rejections,s.manifold_history_degenerate_fallbacks,
            bits(s.max_manifold_history_area_loss_m2),bits(s.max_manifold_history_area_loss_ratio)};
}
inline Work work(const NarrowphaseStats& s) {
    return {s.sdf_queries,s.scalar_field_probes,s.full_field_probes,s.optimized_patches,s.projection_probes,
            s.projection_face_tests,s.projection_pruned_planes,s.projection_pruned_rows,s.patch_search_limit_hits,
            s.boundary_normal_queries,s.analytic_queries,s.analytic_refresh_queries};
}

template<class T> void write(std::ofstream& out,const T& record) {
    static_assert(std::is_same_v<typename T::value_type,Word>);
    out.write(reinterpret_cast<const char*>(record.data()),record.size()*sizeof(Word));
}
template<class T> T read(std::ifstream& in) {
    static_assert(std::is_same_v<typename T::value_type,Word>);
    T record;
    in.read(reinterpret_cast<char*>(record.data()),record.size()*sizeof(Word));
    return record;
}
struct Tape {
    std::ofstream calls,raw;
    explicit Tape(const char* prefix) {
        demand(prefix,"missing tape directory");
        calls.exceptions(std::ios::failbit|std::ios::badbit);
        raw.exceptions(std::ios::failbit|std::ios::badbit);
        calls.open(std::string(prefix)+"/calls.bin",std::ios::binary);
        raw.open(std::string(prefix)+"/witnesses.bin",std::ios::binary);
    }
    void append(Word tick,unsigned sub,BodyId a,BodyId b,Transform ta,Transform tb,double margin,double priority,
                const ManifoldHistory& history,const NarrowphaseStats& stats,const ContactManifold& result,
                std::span<const Contact> witnesses) {
        demand(a<b && b<=216 && sub<4 && history.previous.count<=8 && result.count<=8,"bad call");
        demand((!a && witnesses.empty() && stats.analytic_pairs==1)
               || (a && witnesses.size()==stats.candidate_contacts && !stats.analytic_pairs),"wrong witness count");
        write(calls,Inputs{tick,sub,a,b,bits(margin),bits(priority),bits(history.match_distance_m),
                           history.previous.count});
        write(calls,encode(ta));write(calls,encode(tb));
        for(unsigned i=0;i<history.previous.count;++i)write(calls,encode(history.previous.contacts[i]));
        write(calls,semantic(stats));write(calls,work(stats));
        write(calls,std::array<Word,1>{result.count});
        for(unsigned i=0;i<result.count;++i)write(calls,encode(result.contacts[i]));
        for(const auto& c:witnesses)write(raw,encode(c));
    }
};
struct Call {
    unsigned tick{},sub{};
    BodyId a{},b{};
    Transform ta{},tb{};
    double margin{},priority{};
    ManifoldHistory history{};
    Physical physical{};
    Work workload{};
    std::array<Witness,8> reduced{};
    unsigned n{};
    std::size_t first{};
    explicit Call(std::ifstream& in,std::size_t& position) {
        const auto p=read<Inputs>(in);
        demand(0<p[0] && p[0]<=360 && p[1]<4 && p[2]<p[3] && p[3]<=216 && p[7]<=8,"bad header");
        tick=p[0];sub=p[1];a=p[2];b=p[3];margin=value(p[4]);priority=value(p[5]);
        history.match_distance_m=value(p[6]);history.previous.count=p[7];
        ta=decode(read<Pose>(in));tb=decode(read<Pose>(in));
        for(unsigned i=0;i<history.previous.count;++i)history.previous.contacts[i]=decode(read<Witness>(in));
        physical=read<Physical>(in);workload=read<Work>(in);
        const auto count=read<std::array<Word,1>>(in)[0];
        demand(count<=8 && physical[0]<100000 && !physical[3] && !physical[4] && !physical[5] && !physical[11],
               "bad result or failed query");
        n=count;
        for(unsigned i=0;i<n;++i)reduced[i]=read<Witness>(in);
        first=position;
        if(a)position+=physical[0];
    }
    bool matches(const ContactManifold& m)const {
        if(m.count!=n)return false;
        for(unsigned j=0;j<n;++j)if(reduced[j]!=encode(m.contacts[j]))return false;
        return true;
    }
};
} // namespace prp_tape
