#!/usr/bin/env python3
"""Exercise exact outside-query discovery on two synchronized, unmodified tapes."""
import argparse
from pathlib import Path
import subprocess
from row_capture import FLAGS, ROOT, HERE, OBJECTS, part, replace, stock
from front_options import options,fixed_match,general_match

def decoder(flat):
    src=(HERE/"post_replay.cpp").read_text()
    prefix=src[:src.index("struct Timings {")]
    prefix=prefix[prefix.index('#include "post_tape.hpp"'):]
    prefix=replace(prefix,'#include "fused_rows.hpp"','#include "ordered_history.hpp"')
    prefix=replace(prefix,'    using CachedImpulse=World::CachedImpulse;',"""    using CachedImpulse=World::CachedImpulse;
    using CacheMatches=World::CacheMatches;
    using CacheMiss=World::CacheMiss;""")
    if flat:
        prefix=replace(prefix,"using RowMap=std::map<ContactKey,CachedImpulse>;",
                       "using RowMap=fixed_sweeps::OrderedHistory<ContactKey,CachedImpulse>;")
    return prefix+"}\n"


def core(src):
    fixture=(ROOT/"apps/gate1_bench.cpp").read_text()
    pieces=[part(fixture,"struct Rng {","struct Options {"),
            part(fixture,"BrickMap chunk(","struct GroundObservation"),
            part(src,"double elapsed(","void hashWord("),
            part(src,"template<class Endpoint>\nVec3 relativeVelocity(","std::pair<Vec3, Vec3> tangents(")]
    match=part(src,"World::CacheMatches World::matchContactCache(","World::PositionRowCorrection World::projectPositionRow")
    match=match.replace("World::","")
    return "".join(pieces)+match


def harness(src):
    # Only the inactive floor-support path and actual geometry functions
    # are cut out; input validation stays in the independent checker.
    hydrate=part(src,"    const auto hydrate=[&]","    // Fixed capacity local trials")
    first=part(src,"    const auto discover=[&]","        std::vector<std::uint8_t> voxel_neighbors;")
    first=replace(first,'b.shape->localBounds()','bounds_by_id[b.id]')
    broad=part(src,"        std::sort(pairs.begin(),pairs.end());","        metrics.broadphase_ms+=")
    query=part(src,"        const auto queryPair=[&]","            const ManifoldHistory* history_view=")
    query=replace(query,"            const auto pair_start=Clock::now();","")
    query=replace(query,"            unsigned floor_rows=0,floor_loaded=0;","")
    query=query[:query.index("                if(config_.research_floor_support && old->first.kind")] + \
          query[query.index("                if(history.previous.count>=8)"):]
    pull="""            const auto& q=calls[cursor++];
            const auto ta=a.gridTransform(),tb=b.gridTransform();
            const auto discover_margin=margin+travel[a.id]+travel[b.id];
            if constexpr(Check) {
                demand(matches(q,pair,ta,tb,discover_margin,margin,history),"unmatched query input");
            } else {
                // Keep the query packet materialized even without a real
                // collision kernel. This does not ask for another probe.
                asm volatile(""::"g"(&ta),"g"(&tb),"g"(&history),"g"(&discover_margin),"g"(&margin):"memory");
            }
            output.manifold=q.manifold;
            output.analytic_pair=!a.id;
            return output;
        };
        for(const Link& pair:pairs) {
            const auto output=queryPair(pair);
            const Body& a=bodies_[pair.a];const Body& b=bodies_[pair.b];
            const auto& manifold=output.manifold;
            queried_pairs.insert(pair);
            ++metrics.narrowphase_pair_calls;
            metrics.narrowphase_plane_pair_calls+=output.analytic_pair;
            metrics.narrowphase_sdf_pair_calls+=!output.analytic_pair;
            if(manifold.count && !a.is_static && !b.is_static)wake_uf.join(a.id,b.id);
            staged.push_back({pair,manifold});
        }
        clocks.mark(1);
"""
    end=part(src,"        std::vector<bool> awake_root(count,false);","        metrics.narrowphase_ms+=")
    end=replace(end,"        std::sort(result.begin(),result.end(),[](const Constraint&",
                "        clocks.mark(3);\n        std::sort(result.begin(),result.end(),[](const Constraint&")
    end=replace(end,"        std::vector<Constraint> result;","        clocks.mark(2);\n        std::vector<Constraint> result;")
    return hydrate+first+broad+"""
        clocks.mark(0);
        struct StagedPair {Link pair;ContactManifold manifold;};
        struct PairResult {ContactManifold manifold;bool analytic_pair{};};
        std::vector<StagedPair> staged;
        staged.reserve(pairs.size());
        UnionFind wake_uf(count);
        demand(pairs.size()==calls.size(),"wrong number of pairs");
        std::size_t cursor=0;
"""+query+pull+end+"""
        return result;
    };
"""

def build(folder,mode):
    src=stock()
    folder.mkdir(parents=True)
    (folder/"decoder.hpp").write_text(decoder(mode!="map"))
    match=core(src)
    if mode=="fixed":match=fixed_match(match)
    if mode=="view":match=general_match(match)
    (folder/"front_core.hpp").write_text(match)
    (folder/"front_work.hpp").write_text(options(harness(src),mode))
    flags=["-DPRP_VECTOR_QUERIED"] if mode in ("vector","fixed","combined","view") else []
    if mode=="view":flags+=["-include",str(HERE/"prior_span.hpp")]
    subprocess.run([*FLAGS,*flags,"-I"+str(folder),HERE/"front_replay.cpp",*OBJECTS,
                    "build/world.o","-o",folder/"run"],cwd=ROOT,check=True)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    parser.add_argument("mode",choices=["map","ordered","local","ranges","vector","fixed","combined","view"])
    args=parser.parse_args()
    build(args.folder.resolve(),args.mode)
