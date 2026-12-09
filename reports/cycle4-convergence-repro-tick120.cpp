// Geometric observation only. Frozen 49cec93, regular stack tick 120 pair 1/2.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <iomanip>
#include <iostream>
using namespace voxics;
Body cube(Vec3 position,Quat orientation){
 Body b;b.map=BrickMap({5,5,5},.1);
 for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)b.map.setVoxel(x,y,z,1);
 b.shape=std::make_shared<const CollisionShape>(b.map);
 b.local_com=b.map.massProperties().center;b.position=position;b.orientation=orientation;return b;
}
int main(){
 const Body a=cube({0.24214720132209025,0.24779816159707685,0.23270443316805492},{0.999998983634651,-0.00015644888835108668,0.0009380969214613566,0.001062180576153548});
 const Body b=cube({0.23906236652464447,0.7452174351732554,0.2308414205698135},{0.9999962251766985,-0.0009050526470721304,0.0008055887794141413,0.002466077609965645});
 NarrowphaseStats stats;
 const auto m=collide({a.shape.get(),a.gridTransform(),false},{b.shape.get(),b.gridTransform(),false},.005,stats,.005);
 std::cout<<std::setprecision(17)<<"local_com="<<a.local_com.x<<','<<a.local_com.y<<','<<a.local_com.z<<'\n';
 std::cout<<"contacts="<<unsigned(m.count)<<" candidates="<<stats.candidate_contacts<<'\n';
 unsigned vertical=0;
 for(unsigned i=0;i<m.count;++i){const auto& c=m.contacts[i];
  vertical+=std::abs(c.normal.y)>.9;
  std::cout<<c.feature_id<<" separation="<<c.separation<<" normal="<<c.normal.x<<','<<c.normal.y<<','<<c.normal.z<<'\n';
 }
 double deepest=0;
 for(int az=0;az<5;++az)for(int ay=0;ay<5;++ay)for(int ax=0;ax<5;++ax)
 for(int bz=0;bz<5;++bz)for(int by=0;by<5;++by)for(int bx=0;bx<5;++bx){
  const auto d=orientedVoxelOverlap(a.gridTransform().apply({(ax+.5)*.1,(ay+.5)*.1,(az+.5)*.1}),a.orientation,.1,
    b.gridTransform().apply({(bx+.5)*.1,(by+.5)*.1,(bz+.5)*.1}),b.orientation,.1);
  if(d)deepest=std::max(deepest,*d);
 }
 std::cout<<"vertical="<<vertical<<" sat_overlap_m="<<deepest<<'\n';
}
