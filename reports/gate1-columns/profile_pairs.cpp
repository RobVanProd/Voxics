// Stand-alone compiler training distribution. No gate tape, World, or solver step.
#define main unused_bench_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "pair_tape.hpp"

int main(){
    using namespace prp_tape;
    Rng rng{0x96ebc07eU};
    std::vector<CollisionShape> shapes;
    for(int i=0;i<16;++i){
        std::size_t n=0;
        shapes.emplace_back(chunk(3*i+2,rng,n));
    }
    const auto pose=[](Vec3 p,Vec3 a){
        const auto q=normalized(axisAngle({0,1,0},a.y)*axisAngle({1,0,0},a.x)*axisAngle({0,0,1},a.z));
        return Transform{p-rotate(q,{.25,.25,.25}),q};
    };
    const auto angle=[&]{return Vec3{rng.signedUnit()*.026,rng.signedUnit()*.21,rng.signedUnit()*.026};};
    const auto move=[&](double scale){return Vec3{rng.signedUnit()*scale,rng.signedUnit()*scale,rng.signedUnit()*scale};};
    Word digest=14695981039346656037ull;
    const auto mix=[&](const auto& words){
        for(Word x:words){digest^=x;digest*=1099511628211ull;}
    };
    Word pairs=0,rows=0,raw=0,warm=0;
    for(unsigned i=0;i<1536;++i){
        const unsigned first=rng.next()%16,second=(first+1+rng.next()%15)%16;
        const auto center=move(2.);
        const auto a=angle(),b=angle();
        const auto delta=move(.00045),tilt=move(.00025);
        auto offset=move(.05);
        const unsigned axis=i%10==0?0:i%10==1?2:1;
        offset[axis]=.501+.009*rng.signedUnit();
        const double distance=.005+.007*std::abs(rng.signedUnit());
        ManifoldHistory h;h.match_distance_m=.005;
        for(unsigned j=0;j<8;++j){
            const CollisionBodyView left{&shapes[first],pose(center,a),false};
            const CollisionBodyView right{&shapes[second],pose(center+offset+delta*double(j),b+tilt*double(j)),false};
            NarrowphaseStats stats{};
            if(h.previous.count)++warm;
            const auto m=collide(left,right,distance,stats,.005,nullptr,h.previous.count?&h:nullptr);
            ++pairs;rows+=m.count;raw+=stats.candidate_contacts;
            mix(semantic(stats));mix(work(stats));
            for(unsigned k=0;k<m.count;++k)mix(encode(m.contacts[k]));
            h.previous=m;
        }
    }
    std::cout<<pairs<<' '<<warm<<' '<<raw<<' '<<rows<<' '<<digest<<'\n';
}
