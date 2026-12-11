"""Trial: on a fully loaded-to-three support transition, choose the near slot
from only local inputs; do not let the floating-point stock miss gate admission.
"""
from pathlib import Path
import sys
src,dst=map(Path,sys.argv[1:])
s=(src/'world.cpp').read_text()
a='            if(!(omitted < -eps))continue;'
assert s.count(a)==1
s=s.replace(a,'            // Stock gap is a diagnostic, never the admission decision.')
a='            double best=stock;'
assert s.count(a)==1
s=s.replace(a,'            double best=-std::numeric_limits<double>::infinity();')
a='''                if(score>stock+eps && (score>best+eps
                    || (std::abs(score-best)<=eps && slot.feature_id<best_feature))) {'''
b='''                if(std::isfinite(score) && (score>best+eps
                    || (std::abs(score-best)<=eps && slot.feature_id<best_feature))) {'''
assert s.count(a)==1
(dst/'world.cpp').write_text(s.replace(a,b))
s=(src/'plane.cpp').read_text()
a=s.index('            bool omitted=false;',s.index('    if(shadow::sink)'))
b=s.index('\n        }',a)
s=s[:a]+'''            if(std::any_of(batch.raw.begin(),batch.raw.end(),[](const auto& c){return c.separation>=0;}))
                shadow::sink->emplace(std::move(batch));'''+s[b:]
(dst/'plane.cpp').write_text(s)
