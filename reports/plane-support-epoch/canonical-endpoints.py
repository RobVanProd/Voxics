"""Give both endpoint orders the same canonical plane-first reduction view."""
from pathlib import Path
import sys
source,out=map(Path,sys.argv[1:])
s=source.read_text()
a=s.index('    // Scratch: select on body-centred tangent coordinates')
b=s.index('    auto manifold=reduceContacts',a) if '    auto manifold=reduceContacts' in s[a:] else s.index('    manifold=reduceContacts',a)
s=s[:a]+'''    const Transform scoring_pose{Vec3{},plane_pose.rotation};
    auto centred=candidates;
    for(auto& c:centred) {
        if(!plane_is_a){
            std::swap(c.local_a,c.local_b);
            c.normal=-c.normal;
        }
        const Vec3 q=rotate(relative.rotation,c.local_b);
        c.local_a={q.x,0,q.z};
    }
    ManifoldHistory adjusted_history;
    const ManifoldHistory* scoring_history=history;
    if(history){
        adjusted_history=*history;
        for(unsigned i=0;i<adjusted_history.previous.count;++i) {
            auto& c=adjusted_history.previous.contacts[i];
            if(!plane_is_a){
                std::swap(c.local_a,c.local_b);
                c.normal=-c.normal;
            }
            c.local_a.x-=relative.position.x;
            c.local_a.z-=relative.position.z;
        }
        scoring_history=&adjusted_history;
    }
'''+s[b:]
out.write_text(s)
