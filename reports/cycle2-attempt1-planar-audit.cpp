#include "voxics/collision.hpp"
#include <iostream>
#include <iomanip>
using namespace voxics;
BrickMap box(IVec3 d){BrickMap m(d,.1);for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)m.setVoxel(x,y,z,1);return m;}
int main(){const CollisionShape ground(box({16,4,16})),body(box({4,4,4}));
CollisionBodyView a{&body,{{.55,.39,.55},{}}},b{&ground,{}};
NarrowphaseStats s;auto m=collide(a,b,0,s);std::cout<<std::setprecision(17)<<"count "<<unsigned(m.count)<<" candidates "<<s.candidate_contacts<<" invalid "<<s.invalid_gradients<<"\n";
for(unsigned i=0;i<m.count;++i){auto c=m.contacts[i];std::cout<<"id "<<c.feature_id<<" n "<<c.normal.x<<' '<<c.normal.y<<' '<<c.normal.z<<" gap "<<c.separation<<" a "<<c.local_a.x<<' '<<c.local_a.y<<' '<<c.local_a.z<<" b "<<c.local_b.x<<' '<<c.local_b.y<<' '<<c.local_b.z<<'\n';}}
