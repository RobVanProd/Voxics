// Synthetic multi-brick owner table and independently scalar evaluation.
// Includes missing owners, interior halos, exact seams, saturated and
// degenerate values, signed zeros, adjacent representable coordinates.
#include "pair_tape.hpp"
#include "sample_packet.hpp"
#include <iostream>

namespace {
using namespace prp_tape;
struct Rng {
    Word x=0xb47a956e26d035b1ull;
    Word next(){x^=x<<13;x^=x>>7;x^=x<<17;return x;}
    double point(double spacing) {
        const double whole=(int(next()%32)-8)*spacing;
        switch(next()%10) {
        case 0:return 0.;
        case 1:return -0.;
        case 2:return whole;
        case 3:return std::nextafter(whole,std::numeric_limits<double>::infinity());
        case 4:return std::nextafter(whole,-std::numeric_limits<double>::infinity());
        case 5:return std::numeric_limits<double>::denorm_min();
        case 6:return std::numeric_limits<double>::min();
        default:return whole+spacing*((next()>>11)*0x1p-53);
        }
    }
};
struct TestField {
    struct Brick {std::array<std::int8_t,1728> values;};
    double h,reciprocal,gradient_scale,central_scale,cap;
    IVec3 dimensions{8,8,8},table{6,6,6};
    bool eligible=true;
    std::array<int,216> owners;
    std::array<Brick,216> bricks;
};

__attribute__((noinline,optimize("no-tree-vectorize")))
SdfQuery original(const TestField& t,Vec3 p) {
    const auto spacing=t.h*.5;
    const Vec3 u=p/spacing;
    Vec3 f{};
    IVec3 local{},owner{};
    for(int axis=0;axis<3;++axis) {
        const int c=static_cast<int>(std::floor(u[axis]));
        const int b=static_cast<int>(std::floor(c/8.));
        local[axis]=c-8*b+2;
        owner[axis]=b+2;
        f[axis]=u[axis]-c;
    }
    const int id=t.owners[owner.x+6*(owner.y+6*owner.z)];
    demand(id>=0,"missing owner evaluated");
    const auto& nodes=t.bricks[id].values;
    Vec3 g{},central{};
    double q=0.;
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        const int i=local.x+x+12*(local.y+y+12*(local.z+z));
        const double v=nodes[i];
        const double a=x?f.x:1-f.x,b=y?f.y:1-f.y,c=z?f.z:1-f.z;
        q+=a*b*c*v;
        g.x+=(x?1.:-1.)*b*c*v;
        g.y+=a*(y?1.:-1.)*c*v;
        g.z+=a*b*(z?1.:-1.)*v;
        int stride=1;
        for(int axis=0;axis<3;++axis,stride*=12)central[axis]+=a*b*c*(nodes[i+stride]-nodes[i-stride]);
    }
    q*=.25*t.h;
    g*=.25*t.h/spacing;
    central*=.25*t.h/(2.*spacing);
    const double g2=lengthSquared(g),c2=lengthSquared(central);
    if(std::abs(q)<=1e-12*t.h && g2<1e-24 && c2>=1e-24)
        return {0,central/std::sqrt(c2),SdfStatus::Valid,q,g,true};
    if(g2<1e-24 || (q<0 && c2<1e-24)) {
        if(q<=-16*t.h+1e-12*t.h)return {q,{},SdfStatus::SaturatedInterior,q,g,false};
        if(q>=16*t.h-1e-12*t.h)return {q,{},SdfStatus::OutsideBand,q,g,false};
        return {q,{},SdfStatus::DegenerateGradient,q,g,false};
    }
    const double mag=std::sqrt(g2);
    return {q/mag,g/mag,SdfStatus::Valid,q,g,false};
}
auto words(const SdfQuery& q) {
    return std::array<Word,10>{bits(q.distance),Word(q.status),bits(q.field_value),q.boundary_normal,
        bits(q.field_gradient.x),bits(q.field_gradient.y),bits(q.field_gradient.z),
        bits(q.normal_local.x),bits(q.normal_local.y),bits(q.normal_local.z)};
}
}
int main()try {
    Rng rng;
    TestField t;
    Word n=0,boundaries=0,subnormal=0,mutants=0,missing=0,saturated=0;
    for(int i=0;i<216;++i) {
        t.owners[i]=(17*i+19)%216;
        for(auto& x:t.bricks[i].values) {
            x=i%11==0?-64:i%11==1?64:i%11==2?0:i%11==3?(rng.next()%16?0:-1):int(rng.next()%129)-64;
        }
    }
    for(double h:{.1,0x1p-16,0x1p16,1.}) {
        t.h=h;t.reciprocal=1./(.5*h);t.gradient_scale=.25*h/(.5*h);
        t.central_scale=.25*h/h;t.cap=16*h-1e-12*h;
        for(unsigned i=0;i<65536;++i) {
            Vec3 points[4];
            for(auto& p:points)p={rng.point(.5*h),rng.point(.5*h),rng.point(.5*h)};
            fixed_work::CellQuad cells;
            demand(cells.lookup(t,points),"unexpected fallback");
            cells.evaluate(.25*h,t.gradient_scale);
            for(unsigned j=0;j<4;++j,++n) {
                auto q=cells.finish(t,j);
                auto got=words(q);
                auto expected=words(original(t,points[j]));
                demand(got==expected,"word, status or normal mismatch");
                got[(n*7)%got.size()]^=1;
                mutants+=got!=expected;
                boundaries+=q.boundary_normal;
                saturated+=q.status==SdfStatus::SaturatedInterior;
                subnormal+=std::fpclassify(q.field_value)==FP_SUBNORMAL;
            }
            const unsigned k=i%4;
            points[k]={0,0,0};
            auto& owner=t.owners[2+6*(2+6*2)];
            const int old=owner;owner=-1;
            missing+=!cells.lookup(t,points);
            owner=old;
            points[k].x=std::numeric_limits<double>::infinity();
            demand(!cells.lookup(t,points),"infinite input");
            points[k].x=-32*h;
            demand(!cells.lookup(t,points),"outside lower bound");
        }
    }
    demand(n==1048576 && boundaries && subnormal && saturated && mutants==n && missing==n/4,"coverage");
    std::cout<<"pass="<<n<<" boundary="<<boundaries<<" saturated="<<saturated<<" subnormal="<<subnormal
        <<" missing="<<missing<<" detected="<<mutants<<'\n';
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
