#include "scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace voxics::game {
double Camera::track(double drop) {
    double t=std::clamp((drop-.055)/.77,0.,1.);
    double scale=std::min(1.,std::tan(.335)/std::tan(fov*.5));
    return shift=travel*scale*t*t*(3.-2.*t);
}
View::View(const Camera& c,int w,int h) {
    double a=std::sin(c.yaw),b=std::cos(c.yaw),s=std::sin(c.pitch),t=std::cos(c.pitch);
    right={b,0,-a};
    up={-a*s,t,-b*s};
    forward={-a*t,-s,-b*t};
    eye=c.focus-forward*c.distance;
    hw=w*.5;hh=h*.5;
    cy=hh-std::round(h*std::clamp(c.shift,0.,Camera::travel));
    focal=hh/std::tan(c.fov*.5);
}
Vec3 View::ray(double x,double y) const { return normalized(forward*focal+right*(x-hw)+up*(cy-y)); }
Vec3 View::project(Vec3 p) const {
    Vec3 v=p-eye;
    double z=dot(v,forward);
    return {hw+dot(v,right)*focal/z,cy-dot(v,up)*focal/z,z};
}

namespace {
using enum Finish;
constexpr Color ivory=0xd6caba,light=0xe4decd,concrete=0xaaa599,edge=0x817d71,
                graphite=0x333c40,dark=0x1a2328,teal=0x39636b,
                oxide=0xde5a29,safety=0xf4a333,steel=0x566369;
struct Dice {
    unsigned next;
    double unit() {
        next=next*1664525u+1013904223u;
        return (next>>8u)*(1./16777216.);
    }
    double between(double a,double b) { return a+(b-a)*unit(); }
    Vec3 random() { return {between(-1,1),between(-1,1),between(-1,1)}; }
};

// All procedural detail is authored in the assembled frame. This same
// surface list feeds the live renderer and the portable mesh export.
struct Builder {
    Mesh& m;
    bool fragile{},casts{true};
    int joint{-1};
    void quad(Vec3 c,Vec3 u,Vec3 v,Color col,Finish f=Solid) {
        m.push_back({c,u,v,col,f,fragile,casts,joint});
    }
    void box(Vec3 c,Vec3 size,Color col,Finish f=Solid) {
        Vec3 x=X*(size.x*.5),y=Y*(size.y*.5),z=Z*(size.z*.5);
        quad(c+x,y,z,col,f);quad(c-x,-y,z,col,f);
        quad(c+y,z,x,col,f);quad(c-y,-z,x,col,f);
        quad(c+z,x,y,col,f);quad(c-z,-x,y,col,f);
    }
    void beam(Vec3 a,Vec3 b,double r,Color col) {
        Vec3 w=(b-a)*.5,c=(a+b)*.5;
        Vec3 x=normalized(cross(w,std::abs(w.y)>.92*length(w)?X:Y))*r;
        Vec3 y=normalized(cross(w,x))*r;
        quad(c+x,y,w,col);quad(c-x,-y,w,col);
        quad(c+y,w,x,col);quad(c-y,-w,x,col);
    }
    // Paired thin stencils on the service core and loading apron.
    void digit(int number,Vec3 c,Vec3 u,Vec3 v,Color col) {
        constexpr std::array<std::string_view,10> glyphs{
            "111101101101111","010110010010111","111001111100111","111001111001111","101101111001001",
            "111100111001111","111100111101111","111001010010010","111101111101111","111101111001111"};
        for(int row=0;row<5;++row) for(int i=0;i<3;) {
            if(glyphs[number][row*3+i]!='1') { ++i; continue; }
            int end=i+1;
            while(end<3 && glyphs[number][row*3+end]=='1') ++end;
            quad(c+u*((i+end-3)*.5)+v*(2-row),u*(.5*(end-i)),v*.503,col,Metal);
            i=end;
        }
    }
};

// Rectangular opening on a facade. Lightweight infill shatters independently
// of the structural mesh. The actual L or T shaped collision runs do not change.
void window(Builder& b,Vec3 c,Vec3 along,Vec3 out,double span,double high,unsigned seed,bool door) {
    auto horizontal=along*(span*.5);
    auto vertical=Y*(high*.5);
    auto face=[&](Vec3 center,Vec3 u,Vec3 v,Color col,Finish mat=Solid){
        if(dot(cross(u,v),out)<0) u=-u;
        b.quad(center,u,v,col,mat);
    };
    b.fragile=true;
    b.casts=false;
    face(c-out*.105,horizontal,vertical,graphite);
    if(door) {
        face(c-out*.08,horizontal*.98,vertical*.96,teal,Louvers);
        face(c-out*.06+vertical*.64,horizontal*.97,Y*.07,safety,Metal);
        face(c-out*.05+vertical*.84,horizontal*.97,Y*.085,0x213946,Pane);
    } else {
        int count=std::max(1,int(span/.72));
        for(int i=0;i<count;++i) {
            Vec3 base=c+horizontal*((2.*i+1)/count-1)-out*.074;
            Color col=std::array<Color,5>{0x536f78,0x445965,0x354d56,0x6d8790,0x435863}[(i*i+seed)%5];
            face(base,horizontal*((1-.034*count)/count),vertical*.95,col,Pane);
            face(base+vertical*.71+out*.002,horizontal*((1-.034*count)/count),vertical*.22,0x33434b,Pane);
        }
        face(c+vertical*.45-out*.047,horizontal,Y*.031,0x243035,Metal);
    }
    b.fragile=false;
    b.casts=true;
    b.box(c-vertical+out*.015,abs(along)*(span+.045)+Y*.085+abs(out)*.21,edge,Stone);
}

void wrap(Builder& b,const Building& kit,int id) {
    const Part& p=kit.pieces[id];
    int i=p.node%nx,l=levelOf(p.node),j=(p.node% bays)/nx;
    double top=(l+1)*height*cell,sign=j?1.:-1.;
    auto& box=p.solids[0];
    Vec3 c=p.rest+box.center;
    Vec3 d=box.half*2;
    const bool fragment=p.parent>=0;
    auto solid=[&](Color col,Finish f) {
        for(const auto& r:p.solids) b.box(p.rest+r.center,r.half*2,col,f);
    };
    switch(p.kind) {
    case Kind::Pier:
        solid(0xb3afa1,Stone);
        if(!fragment) {
            Vec3 band=c+Y*((12+(p.node*7)%4+3)*cell-d.y*.5);
            b.box(band,{.626,.52,.626},graphite,Metal);
            for(int k:{-1,1}) b.box(band+Y*(k*.2),{.65,.075,.65},safety,Metal);
        } else {
            double direction=id==kit.pieces[p.parent].children.front()?1.:-1.;
            Vec3 end=c+Y*(direction*(box.half.y+.001));
            b.quad(end,Z*(direction*.30),X*.30,0x9f8f77,Broken);
            Dice d{unsigned(id)*483211u};
            for(double x:{-.19,.19}) {
                Vec3 root=end+X*x+Z*d.between(-.23,.23);
                // Each draw gets its own statement. Compilers may order
                // calls on either side of a vector operator differently.
                Vec3 bend=d.random()*.04;
                double height=d.between(.14,.25);
                b.beam(root,root+Y*(direction*height)+bend,.016,0x5f4737);
            }
        }
        break;
    case Kind::Slab:
        solid(fragment?0xb4aa97:concrete,Stone);
        for(auto r:p.solids) {
            Vec3 ctr=p.rest+r.center;
            b.quad(ctr+Y*(r.half.y+.002),Z*r.half.z,X*r.half.x,
                   l==stories-1?0x888982:0xb2a487,Block);
        }
        if(!fragment) {
            b.box(c+Z*(sign*(d.z*.5+.022)),{d.x-.016,.21,.065},light,Stone);
            b.box(c+Y*.119+Z*(sign*(d.z*.5+.025)),{d.x-.022,.042,.07},edge,Metal);
            if(i==0||i==nx-1) {
                double sx=i?1.:-1.;
                b.box(c+X*(sx*(d.x*.5+.014)),{.055,.23,d.z},light,Stone);
            }
        } else {
            // A fractured deck has an exposed, kinked aggregate seam.
            // Cosmetic spalls follow each child's own transform.
            double direction=id==kit.pieces[p.parent].children.front()?1.:-1.;
            const auto& lip=p.solids[1];
            double xmin=c.x-box.half.x,xmax=c.x+box.half.x;
            double z0=c.z+direction*box.half.z;
            double kink=p.rest.x+lip.center.x+direction*lip.half.x;
            Dice d{unsigned(id)*87361u};
            for(int side:{0,1}) {
                double x0=side?kink:xmin,x1=side?xmax:kink;
                double z=z0+((direction>0)!=bool(side)?direction*.5:0.);
                b.quad({(x0+x1)*.5,c.y,z+direction*.002},
                       X*((x1-x0)*.5*direction),Y*.15,0xa6957d,Broken);
                for(int j=0;j<3;++j) {
                    Vec3 point{d.between(x0+.1,x1-.1),c.y+d.between(-.08,.08),z};
                    double height=d.between(.025,.063);
                    double skew=d.between(-.024,.024);
                    double width=d.between(.035,.13);
                    b.quad(point+Z*(direction*.006),X*(direction*width)+Y*skew,
                           Y*height,j==1?0x796c5f:0xc6b6a0,Broken);
                }
            }
        }
        break;
    case Kind::Front: {
        solid(ivory,Stone);
        Vec3 leg=p.rest+p.solids[1].center;
        Vec3 out=Z*sign;
        double edgeZ=c.z+sign*d.z*.5;
        // Deep sill, painted infill, horizontal service chase and reveal.
        b.box(c+out*.155+Y*.29,{3.985,.146,.04},0x77766d,Metal);
        b.box(c+out*.169-Y*.373,{3.98,.076,.126},light,Stone);
        b.joint=kit.cells[p.node].pier;
        b.box(leg+out*.167,{.675,2.62,.07},l==0?graphite:ivory,Stone);
        b.joint=-1;
        Vec3 base{c.x,top-2.15,edgeZ};
        for(double side:{-1.,1.}) {
            double a=side<0?c.x-2:leg.x+.4, e=side<0?leg.x-.4:c.x+2;
            double w=e-a;
            Vec3 center{(a+e)*.5,base.y,base.z};
            bool door=l==0 && w>1;
            if(door) center.y-=.14;
            window(b,center,X,out,w,door?2.28:2.,p.node+(side>0),door);
        }
        // Each pier is marked with a painted inspection plate.
        Vec3 badge=leg+out*.211;
        b.joint=kit.cells[p.node].pier;
        b.quad(badge,X*(sign*.273),Y*.29,graphite,Metal);
        b.quad(badge+out*.006,X*(sign*.23),Y*.24,l==0?safety:0xad8560,Hazard);
        b.joint=-1;
        if(l==1 && (i==0 || i==3)) {
            // A projecting maintenance catwalk is part of this skin.
            Vec3 lip=c+out*.535-Y*.34;
            b.box(lip,{3.95,.095,.78},steel,Metal);
            for(int k=-2;k<=2;++k) b.box(lip+X*(k*.95)+out*.352+Y*.48,{.042,.96,.042},graphite);
            for(double y:{.51,.95}) b.box(lip+Y*y+out*.352,{3.95,.042,.049},y>.8?safety:graphite);
            for(double x:{-1.74,1.74}) b.beam(lip+X*x+out*.34,lip+X*x-Y*.54-out*.35,.04,steel);
        }
        break;
    }
    case Kind::Side: {
        solid(ivory,Stone);
        Vec3 leg=p.rest+p.solids[1].center;
        double s=i?1.:-1.;
        Vec3 out=X*s;
        double x=c.x+s*d.x*.5;
        b.box({x+s*.047,top-1.71,leg.z},{.11,3.36,1.096},oxide,Metal);
        b.box({x+s*.109,top-1.71,leg.z+sign*.486},{.035,3.36,.055},0x90391d,Metal);
        if(l==2) {
            Vec3 dc{x+s*.111,top-1.58,leg.z};
            int number=s*sign>0?0:4;
            b.digit(number,dc,-Z*(.228*s),Y*.26,light);
        }
        double high=2.3;
        Vec3 wc{x,top-1.-high*.5,sign*2.2};
        window(b,wc,Z,out,2.2,high,p.node,l==0);
        b.box({x+s*.03,top-.935,sign*2.2},{.215,.085,2.21},light,Stone);
        b.box({x+s*.05,top-1.73,sign*3.27},{.12,3.34,.104},steel,Metal);
        if(l==1 || l==3) {
            Vec3 unit{x+s*.245,top-.59,sign*2.48};
            b.box(unit,{.52,.63,1.07},0x8d938c,Metal);
            b.quad(unit+out*.264,-Z*(s*.448),Y*.237,0x394343,Louvers);
        }
        break;
    }
    case Kind::Trim:
        solid(ivory,Stone);
        b.box(c+Y*.266,{d.x,.05,.38},graphite,Metal);
        for(int k=-1;k<=1;++k) b.box(c+X*(1.88*k)+Y*.545,{.04,.53,.04},steel);
        b.box(c+Y*.798,{3.98,.04,.048},safety);
        break;
    case Kind::Plant:
        solid(steel,Metal);
        b.box(c+Y*.48,{d.x+.1,.105,d.z+.1},edge,Metal);
        b.quad(c+Z*(sign*(.5*d.z+.007)),X*(sign*1.04),Y*.34,dark,Louvers);
        for(int k:{-1,1}) {
            b.box(c+X*(k*.494)+Y*.575,{.82,.13,1.27},graphite,Metal);
            b.quad(c+X*(k*.494)+Y*.643,Z*.6,X*.36,dark,Louvers);
        }
        if(i==1 && j==0) {
            Vec3 socket=c+X*.94+Z*.73+Y*.5;
            b.box(socket+Y*.97,{.068,1.97,.068},graphite);
            for(int k=0;k<3;++k) b.box(socket+Y*(1.45+k*.2),{.83-k*.16,.038,.045},steel);
            b.box(socket+Y*1.984,{.13,.12,.13},0xec6314);
        }
        break;
    }
}

void crane(Builder& b,Vec3 c,double scale,Color color) {
    auto p=[&](double x,double y,double z=0){return c+Vec3{x,y,z}*scale;};
    auto line=[&](Vec3 a,Vec3 end,double r){b.beam(a,end,r*scale,color);};
    for(double z:{-1.6,1.6}) {
        for(double side:{-1.,1.}) {
            line(p(4.3*side,0,z),p(1.3*side,9,z),.32);
            line(p(1.3*side,9,z),p(1.3*side,19,z),.23);
        }
        for(int k=0;k<5;++k) {
            double x=k%2?-1.3:1.3;
            line(p(x,9+2*k,z),p(-x,11+2*k,z),.084);
        }
        for(double y:{19.,20.8}) line(p(-8,y,z),p(19,y,z),.22);
        for(int k=0;k<15;++k) {
            double x=-8+k*1.8;
            line(p(x,k%2?19:20.8,z),p(x+1.8,k%2?20.8:19,z),.082);
        }
        line(p(1,20.8,z),p(-2,28,z),.18);
        line(p(-5,20.8,z),p(-2,28,z),.18);
        line(p(-2,28,z),p(17,20.8,z),.06);
        line(p(-2,28,z),p(-8,20.8,z),.06);
    }
    b.box(p(-5.1,19),Vec3{4,3,3.6}*scale,color);
    b.box(p(3.2,17.8),Vec3{2.7,2.7,3}*scale,steel);
    b.box(p(0,9),Vec3{10,.74,4.2}*scale,color);
    for(double x:{11.,12.}) b.beam(p(x,19),p(x,10),.037*scale,steel);
    b.box(p(11.5,10),Vec3{2.7,.67,2}*scale,steel);
}

void yard(Builder& b) {
    Dice d{271};
    b.casts=false;
    // Quay edge, loading lanes, stop bars and weathered concrete barriers.
    auto stripe=[&](Vec3 c,double w,double h,Color color) {
        b.quad(c,Z*(h*.5),X*(w*.5),color,Stripe);
    };
    for(int k:{-1,1}) {
        stripe({0,.007,6.*k},20.2,.09,safety);
        stripe({10.1*k,.007,0},.09,12.08,safety);
        for(int x=-2;x<3;++x) stripe({4.*x,.01,9.3*k},2,.095,light);
        for(int z=-3;z<=3;++z) stripe({14.6*k,.01,4.*z},.095,2,light);
        for(int u:{-1,1}) {
            stripe({8.25*k,.011,4.9*u},1.26,.19,light);
            stripe({8.8*k,.012,4.45*u},.19,.95,light);
        }
        for(int x=-3;x<=3;++x) {
            if(!x) continue;
            Vec3 c{double(x*5),.34,16.*k};
            b.box(c,{4.79,.68,.53},0xa39d8d,Stone);
            b.quad(c-Z*(k*.269),-X*(k*2.3),Y*.155,safety,Hazard);
        }
    }
    b.digit(0,{-7.22,.012,7.6},X*.27,-Z*.25,light);
    b.digit(4,{-6.04,.012,7.6},X*.27,-Z*.25,light);
    for(int i=-7;i<=7;++i) {
        b.box({i*3.,.74,-17.86},{.062,1.48,.062},graphite);
        b.box({-21.1,.74,i*3.},{.062,1.48,.062},graphite);
    }
    for(double y:{.42,1.39}) {
        b.box({0,y,-17.86},{42,.062,.062},steel);
        b.box({-21.1,y,0},{.062,.062,42},steel);
    }
    for(int i=0;i<14;++i) {
        Vec3 p{d.between(-34,-24),1.25,d.between(-26,28)};
        if(i>8) p={d.between(23,33),1.25,d.between(-21,25)};
        for(int j=0;j<(i%3?1:2);++j) {
            Color color=std::array<Color,5>{teal,oxide,0x48535a,0x687369,0xc29248}[(i+j)%5];
            b.box(p+Y*(2.55*j),{2.48,2.51,6.03},color,Ribbed);
        }
    }
    for(int i=-8;i<=8;++i) {
        double h=d.between(2,11);
        for(bool flip:{false,true}) {
            double z=-83.-d.between(0,17);
            auto place=[&](Vec3 p){return flip?Vec3{p.z,p.y,p.x}:p;};
            double w=d.between(6,13);
            Vec3 c=place({9.*i,h*.5,z});
            b.box(c,place({w,h,13}),i%4?0x718187:0x8b7970);
            b.box(c+Y*(h*.5),place({w+.2,.24,13.4}),0x596875);
            b.box(c+Y*(h*.54),place({w*.63,h*.16,5.5}),0x829097);
            for(int j=1;j<4;++j) {
                Vec3 line=c+place({0,h*(j*.22-.36),6.53});
                b.box(line,place({w*.88,.34,.03}),0x405360);
            }
        }
        if(i%3==0) {
            b.box({9.*i,h,-87},{1.28,2*h,1.28},0x774d41);
            b.box({9.*i,2*h,-87},{1.32,1.12,1.32},ivory);
        }
    }
    // The opposite quay carries the cranes. A dark cap separates it
    // from the water at long focal lengths.
    b.box({-68,.5,0},{34,1,155},0x596878);
    b.box({0,.5,-71},{155,1,34},0x60757b);
    for(int i=-6;i<6;++i) {
        Vec3 q{double(i*7),1.93,-59.-d.between(0,2.2)};
        Color c=std::array<Color,4>{0x905538,teal,steel,0x9a8e74}[(i+8)%4];
        b.box(q,{6.7,1.86,2.15},c);
        b.box({-57,1.9,double(i*7)},{2.15,1.8,6.7},c);
        if(i%3!=0) b.box(q+Y*1.88,{6.7,1.87,2.15},steel);
    }
    crane(b,{-61,1,2},.87,0xb16642);
    crane(b,{-67,1,-32},.72,0x835246);
    crane(b,{-17,1,-68},.88,0xc27236);
    crane(b,{18,1,-64},.82,0x9c5937);
}

} // namespace

Scenery::Scenery(const Building& kit) {
    skins.resize(kit.pieces.size());
    for(size_t i=0;i<skins.size();++i) {
        Builder b{skins[i]};
        wrap(b,kit,int(i));
    }
    Builder b{yard};
    ::voxics::game::yard(b);
}

Effects::Effects() { particles.reserve(4096);chips.reserve(4096); }

void Effects::update(const Simulation& s) {
    shattered.resize(s.bodies().size());
    for(auto& p:particles) {
        p.age+=dt;
        if(p.dust) {
            p.velocity+=(Vec3{.37,.41,.15}-p.velocity)*(1.24*dt);
            p.size+=dt*(.65+p.size*.08);
        } else p.velocity.y-=9.81*dt;
        p.center+=p.velocity*dt;
        if(p.dust) p.center.y=std::max(p.center.y,p.size*.32);
        if(p.center.y<p.size*.45 && !p.dust) {
            p.center.y=p.size*.45;
            p.velocity={p.velocity.x*.58,std::abs(p.velocity.y)*.32,p.velocity.z*.58};
            if(p.velocity.y<.38) {
                if(chips.size()<4096) chips.push_back({p.center,p.size,p.color,p.seed});
                p.age=p.life;
            }
        }
    }
    std::erase_if(particles,[](const Particle& p){return p.age>=p.life;});
    unsigned n=0;
    for(auto e:s.events()) {
        const Part& part=s.building().pieces[e.part];
        bool impact=e.type==Event::Impact;
        Dice d{unsigned(s.tick()*12347u+e.part*413u+(++n)*613u)};
        if(impact && !broken(e.part) && (part.kind==Kind::Front || part.kind==Kind::Side)) {
            shattered[e.part]=1;
            const auto& b=s.bodies()[e.part];
            bool front=part.kind==Kind::Front;
            Vec3 along=front?X:Z;
            Vec3 across=front?Z:X;
            Vec3 glass=part.solids[0].center-Y*1.46;
            for(int j=0;j<20 && particles.size()<4096;++j) {
                double height=d.between(-.86,.86);
                Vec3 local=glass+along*d.between(-1.5,1.5)+Y*height;
                Vec3 offset=rotate(b.rotation,local);
                double kick=d.between(-2,2);
                Vec3 impulse=d.random()*2.6+across*kick;
                Vec3 v=b.velocity+cross(b.omega,offset)+impulse;
                Color color=d.unit()<.5?0x63818a:0xbdd6dd;
                particles.push_back({b.position+offset,v,d.between(.024,.119),0,3.7,color,d.next,false});
            }
        }
        if((impact && e.strength<.67) || e.type==Event::Release) continue;
        int chips=impact?std::min(20,int(e.strength*3)):e.type==Event::Crush?40:13;
        for(int j=0;j<chips && particles.size()<4096;++j) {
            bool dust=j%6==0;
            Vec3 dir=d.random();
            dir.y=std::abs(dir.y);
            auto v=dir*(dust?3.1:impact?4.1:5.2)+e.velocity*.25;
            Color col=d.unit()<.5?0x968876:0xc6baa7;
            particles.push_back({e.point+d.random()*.17,v,dust?d.between(.32,.75):d.between(.034,.158),
                0,dust?d.between(1.2,3.3):d.between(3.5,5),col,d.next,dust});
        }
    }
}

void Snapshot::capture(const Simulation& sim,const Effects& fx) {
    tick=sim.tick();
    effects=fx;
    overloaded=std::any_of(sim.links().begin(),sim.links().end(),[](const Link& link) {
        return !link.broken && std::abs(link.force)>link.capacity;
    });
    loose=sleeping=0;
    double rest=0,current=0,in=0,total=0;
    poses.clear();
    stress.clear();
    const auto& kit=sim.building();
    for(int id=0;id<int(kit.pieces.size());++id) {
        const auto& p=kit.pieces[id];
        poses.push_back(skinPose(sim,id));
        stress.push_back(float(sim.stress(id)));
        const auto& b=sim.bodies()[id];
        if(!b.visible()) continue;
        rest+=p.mass.mass*p.rest.y;
        current+=p.mass.mass*b.position.y;
        if(b.phase!=Phase::Loose) continue;
        ++loose;
        sleeping+=b.sleeping;
        total+=p.mass.mass;
        if(std::abs(b.position.x)<=10.1 && std::abs(b.position.z)<=6.) in+=p.mass.mass;
    }
    fallen=rest>0?std::clamp(1-current/rest,0.,1.):0;
    contained=total>0?in/total:1.;
    height=current/kit.mass;
}
} // namespace voxics::game
