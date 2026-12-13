#include "game.hpp"
#include "palette.hpp"
#include "type.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

namespace voxics::millgame {
namespace {
constexpr Color ink=0x111c21,card=0x1c2c32,white=0xfffcf2,muted=0xc3d1d4;
constexpr Color orange=0xffb857,sky=0x87e6ce;
double unit(int w,int h) {
    return .25*std::clamp(int(std::round(4*std::min(w/1120.,h/720.))),3,10);
}
struct Button {
    int x,y,w,h;
    Tool tool;
    bool inside(int a,int b) const {return a>=x && b>=y && a<x+w && b<y+h;}
};
std::array<Button,8> buttons(int w,int h) {
    double s=unit(w,h);
    auto rect=[&](double x,double y,double dx,double dy,Tool t) {
        return Button{int(std::round(x)),int(std::round(y)),int(dx*s),int(dy*s),t};
    };
    int y=int(h-62*s);
    return {{
        rect(18*s,y,44,44,Tool::Smaller),rect(160*s,y,44,44,Tool::Larger),
        rect(w/2-113*s,y,112,44,Tool::Pause),rect(w/2+3*s,y,110,44,Tool::Slow),
        rect(w-237*s,y,114,44,Tool::Replay),rect(w-119*s,y,101,44,Tool::Reset),
        rect(18*s,91*s,148,38,Tool::Demo),rect(w-56*s,18*s,38,38,Tool::Help)
    }};
}
struct Canvas {
    std::span<Color> pixels;
    int w,h;
    bool transparent;
    void pixel(int x,int y,Color c,double coverage) {
        if(unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)||coverage<=0) return;
        auto& dst=pixels[y*w+x];
        // Drawing onto transparent black already premultiplies the RGB
        // channels. Keep alpha too when this is an independent HUD layer.
        auto next=coverage>=1?c:mix(dst,c,coverage);
        if(transparent) {
            auto a=coverage>=1?255u:unsigned((dst>>24)*(1-coverage)+255*coverage+.5);
            next|=a<<24;
        }
        dst=next;
    }
    void panel(int x,int y,int width,int height,int radius,Color color,double opacity=1.) {
        for(int j=0;j<height;++j) {
            int v=radius-std::min(j,height-1-j);
            double start=v>0?radius-std::sqrt(radius*radius-(v-.5)*(v-.5)):0;
            for(int i=int(start);i<width-int(start);++i)
                pixel(x+i,y+j,color,opacity*std::min(1.,std::min(i+1,width-i)-start));
        }
    }
    void line(double x,double y,double u,double v,double width,Color color,double intensity=1.) {
        double r=.5*width+.5;
        int x0=std::max(0,int(std::min(x,u)-r)),x1=std::min(w,int(std::max(x,u)+r+1));
        int y0=std::max(0,int(std::min(y,v)-r)),y1=std::min(h,int(std::max(y,v)+r+1));
        double dx=u-x,dy=v-y,s=1/std::max(.001,dx*dx+dy*dy);
        for(int j=y0;j<y1;++j) for(int i=x0;i<x1;++i) {
            double t=std::clamp(((i-x)*dx+(j-y)*dy)*s,0.,1.);
            double a=i-x-dx*t,b=j-y-dy*t;
            pixel(i,j,color,intensity*std::min(1.,r-std::sqrt(a*a+b*b)));
        }
    }
    static int width(std::string_view value,double height,double spacing=0) {
        return type::face(int(std::round(height))).width(value,spacing);
    }
    void text(double x,double y,std::string_view value,double height,Color color,double spacing=0) {
        const auto& style=type::face(int(std::round(height)));
        for(char ch:value) {
            const auto& g=style[ch];
            int x0=int(std::round(x))+g.x,y0=int(std::round(y))+g.y;
            for(int j=0;j<g.h;++j) for(int i=0;i<g.w;++i) {
                auto alpha=g.alpha[j*g.w+i];
                if(alpha) pixel(x0+i,y0+j,color,alpha/255.);
            }
            x+=g.advance+spacing;
        }
    }
    void center(double x,double y,std::string_view value,double height,Color color,double spacing=0) {
        text(x-width(value,height,spacing)*.5,y-height*.5,value,height,color,spacing);
    }
    void arc(double cx,double cy,double r,double start,double end,double weight,Color color) {
        int steps=std::max(8,int((end-start)*r/3));
        double x=cx+r*std::cos(start),y=cy+r*std::sin(start);
        for(int i=1;i<=steps;++i) {
            double a=start+(end-start)*i/steps;
            double u=cx+r*std::cos(a),v=cy+r*std::sin(a);
            line(x,y,u,v,weight,color);
            x=u;y=v;
        }
    }
};

void cursor(Canvas& c,const View& view,const Hit& hit,double radius,double s) {
    auto p=view.project(hit.point);
    if(!(p.z>0 && p.z<view.focal*3)) return;
    double r=p.z*radius;
    // A dashed reference circle is visible even when the cut crosses
    // the silhouette of a wall or several different depth layers.
    int count=4*std::clamp(int(.08*r),3,23);
    for(int i=0;i<count;++i) {
        double a=6.283185307179586*i/count;
        double b=6.283185307179586*(i+.66)/count;
        double x=p.x+r*std::cos(a),y=p.y+r*std::sin(a);
        double u=p.x+r*std::cos(b),v=p.y+r*std::sin(b);
        c.line(x,y,u,v,3.2*s,ink,.72);
        c.line(x,y,u,v,1.45*s,orange);
    }
    for(int i:{-1,1}) {
        c.line(p.x+4*i*s,p.y,p.x+10*i*s,p.y,3.5*s,ink,.7);
        c.line(p.x,p.y+4*i*s,p.x,p.y+10*i*s,3.5*s,ink,.7);
        c.line(p.x+4*i*s,p.y,p.x+10*i*s,p.y,1.5*s,white);
        c.line(p.x,p.y+4*i*s,p.x,p.y+10*i*s,1.5*s,white);
    }
    c.line(p.x,p.y,p.x,p.y,3*s,white);
}
void play(Canvas& c,double x,double y,double s,Color color) {
    for(int i=-int(6*s);i<=int(6*s);++i)
        c.line(x-4*s,y+i,x+6*s-1.65*std::abs(i),y+i,1.6,color);
}
void icon(Canvas& c,Tool t,bool selected,double x,double y,double s,Color color) {
    auto line=[&](double a,double b,double u,double v,double width=1.85) {
        c.line(x+a*s,y+b*s,x+u*s,y+v*s,s*width,color);
    };
    switch(t) {
        case Tool::Help:c.center(x,y,"?",14*s,color);break;
        case Tool::Demo:play(c,x,y,s,color);break;
        case Tool::Pause:
            if(selected) play(c,x,y,s,color);
            else for(int i:{-3,3}) line(i,-5,i,5,3);
            break;
        case Tool::Slow:
            c.arc(x,y,s*7,0,6.28318,1.6*s,color);
            line(0,-4,0,0);line(0,0,3,2);break;
        case Tool::Larger:line(0,-5.5,0,5.5);[[fallthrough]];
        case Tool::Smaller:line(-5.5,0,5.5,0);break;
        case Tool::Replay:
            c.arc(x,y,6.5*s,-2.25,2.7,1.9*s,color);
            line(-5,-8,-5,-4);line(-5,-4,-1,-4);break;
        case Tool::Reset:
            for(int i:{-6,2}) for(int j:{-6,2}) {
                line(i,j,i+4,j);line(i,j+4,i+4,j+4);
                line(i,j,i,j+4);line(i+4,j,i+4,j+4);
            }
            break;
        default:break;
    }
}
} // namespace

Tool toolAt(int x,int y,int w,int h) {
    if(w<740*unit(w,h)) return Tool::None;
    for(auto b:buttons(w,h)) if(b.inside(x,y)) return b.tool;
    return Tool::None;
}

void overlay(std::span<Color> pixels,int w,int h,const Frame& frame,const Controls& ui,bool transparent) {
    if(!ui.visible) return;
    double s=unit(w,h);
    Canvas c{pixels,w,h,transparent};
    if(!ui.help && ui.hit.valid) cursor(c,View(ui.camera,w,h),ui.hit,ui.radius,s);
    if(w<740*s) return;
    auto label=[&](double x,double y,std::string_view text,Color color,double height=11,double space=0) {
        c.text(x*s,y*s,text,height*s,color,space*s);
    };
    auto ratio=std::clamp(int(std::round(frame.retained*100)),0,100);
    c.panel(18*s,18*s,223*s,65*s,10*s,ink,.95);
    c.line(33*s,35*s,44*s,54*s,4*s,orange);
    c.line(44*s,54*s,55*s,35*s,4*s,white);
    c.line(46*s,35*s,44*s,39*s,4*s,orange);
    label(69,31,"VOXICS",white,12,1);
    label(151,33,"THE MILL",muted,9,1.1);
    label(69,54,std::to_string(ratio)+"%",sky,10);
    label(114,54,"attached",muted,10);
    c.panel(181*s,57*s,43*s,5*s,2*s,0x32474d);
    if(ratio>0) c.panel(181*s,57*s,std::max(1,int(.43*ratio*s)),5*s,std::min(int(2*s),int(.2*ratio*s)),sky);
    if(ui.fps>0) {
        c.panel(w-161*s,18*s,98*s,38*s,9*s,ink,.92);
        c.center(w-112*s,37*s,std::to_string(int(ui.fps+.5))+" FPS",11*s,sky,.25*s);
    }
    c.panel(18*s,h-62*s,186*s,44*s,9*s,ink,.95);
    int d=int(std::round(ui.radius*100));
    auto radius=std::to_string(d/100)+"."+std::to_string((d/10)%10)+std::to_string(d%10);
    c.center(111*s,h-41*s,radius+" m",12*s,white);
    for(auto b:buttons(w,h)) {
        std::string text;
        bool selected=false;
        switch(b.tool) {
            case Tool::Pause:text=ui.paused?"Resume":"Pause";selected=ui.paused;break;
            case Tool::Slow:text="Slow";selected=ui.slow;break;
            case Tool::Reset:text="Reset";break;
            case Tool::Demo:
                text=ui.demo?"Cut "+std::to_string(ui.edits)+" / "+std::to_string(ui.planned):"Play demo";
                selected=true;break;
            case Tool::Replay:text="Replay";break;
            case Tool::Help:selected=ui.help;break;
            default:break;
        }
        Color bg=selected?orange:text.empty()?card:ink;
        if(b.tool==ui.hover) bg=mix(bg,white,.17);
        c.panel(b.x,b.y,b.w,b.h,8*s,bg,.96);
        double y=b.y+b.h*.5,x=b.x+b.w*.5;
        if(!text.empty()) x-=(Canvas::width(text,s*11)+24*s)*.5-7*s;
        icon(c,b.tool,selected,x,y,s,selected?ink:b.tool==Tool::Demo?white:orange);
        if(!text.empty()) c.text(x+17*s,y-5.5*s,text,s*11,selected?ink:white);
    }
    if(!ui.notice.empty() || (!ui.edits && !ui.demo && !ui.help && w>=920*s)) {
        auto tip=ui.notice.empty()?std::string_view("Click to cut    /    Drag to orbit    /    Wheel to zoom"):ui.notice;
        int width=Canvas::width(tip,10*s)+32*s;
        c.panel((w-width)/2,18*s,width,37*s,8*s,ink,.87);
        c.center(w*.5,36*s,tip,s*10,white);
    }
    if(ui.help) {
        s=std::min(s,h/456.);
        int x=int(w/2-233*s),y=int(h/2-207*s);
        c.panel(x,y,466*s,414*s,15*s,ink,.98);
        c.text(x+26*s,y+24*s,"The Mill",19*s,white);
        c.text(x+305*s,y+30*s,"Click to close",10*s,muted);
        constexpr const char* lines[][2]={
            {"Left click","Cut at the cursor"},{"Drag / wheel","Orbit / zoom"},{"Middle drag","Pan"},
            {"1   2   3   4","Choose a radius"},{"Shift + wheel","Fine adjustment"},
            {"Space  /  .","Pause / step"},{"S   /   F","Quarter speed / home"},
            {"T   /   R","Replay / reset"},{"D   /   K","Demo / save a take"},
            {"Drop .mill","Load a take"},{"H   /   F1","Hide controls / help"}};
        int row=0;
        for(auto& line:lines) {
            double baseline=y+(69+row*30)*s;
            c.text(x+27*s,baseline,line[0],11*s,orange);
            c.text(x+211*s,baseline,line[1],11*s,white);
            ++row;
        }
    }
}
} // namespace voxics::millgame
