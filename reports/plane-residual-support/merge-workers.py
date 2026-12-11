from pathlib import Path
import sys
out=Path(sys.argv[1]);s=(out/'world-resolve.cpp').read_text()
s=s.replace('        struct PairResult {','        struct PairResult {\n            std::optional<census::Pending> witness;')
s=s.replace('                    census::active=false;','''                    census::active=false;
                    const auto chosen=census::pending.find(census::watched_body);
                    if(chosen!=census::pending.end()){
                        output.witness=std::move(chosen->second);
                        census::pending.erase(chosen);
                    }''')
s=s.replace('            queried_pairs.insert(pair);','''            queried_pairs.insert(pair);
            if(output.witness) merged_witnesses.insert_or_assign(
                output.witness->plane_a?pair.b:pair.a,*output.witness);''')
s=s.replace('    const auto discover=[&](unsigned substep)', '    const auto discover=[&](unsigned substep)')
mark='        struct StagedPair { Link pair; ContactManifold manifold; };'
start=s.index(mark)
line=s.rfind('    const auto discover=',0,start)
assert line>=0
s=s[:line]+'    std::map<BodyId,census::Pending> merged_witnesses;\n'+s[line:]
s=s.replace('        census::pending.clear();','        merged_witnesses.clear();')
s=s.replace('for(const auto& [id,witness]:census::pending)', 'for(const auto& [id,witness]:merged_witnesses)')
s=s.replace('const auto& witness=census::pending.at(id);','const auto& witness=merged_witnesses.at(id);')
(out/'world-resolve-workers.cpp').write_text(s)
