#include "game.hpp"
#include "palette.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

namespace voxics::millgame {
namespace {
constexpr Color ink=0x101b21,card=0x19282e,white=0xfffcf1,muted=0xbdcacc;
constexpr Color orange=0xffb559,sky=0x92e1d2;
constexpr int unit(int w,int h) {return std::max(1,std::min(w/1420,h/840)+1);}
struct Button {
    int x,y,w,h;
    Tool tool;
    bool inside(int a,int b) const {return a>=x && b>=y && a<x+w && b<y+h;}
};
std::array<Button,8> buttons(int w,int h) {
    int s=unit(w,h),y=h-58*s;
    return {{
        {18*s,y,40*s,40*s,Tool::Smaller},{158*s,y,40*s,40*s,Tool::Larger},
        {w/2-100*s,y,98*s,40*s,Tool::Pause},{w/2+2*s,y,98*s,40*s,Tool::Slow},
        {w-224*s,y,102*s,40*s,Tool::Replay},{w-118*s,y,100*s,40*s,Tool::Reset},
        {18*s,80*s,133*s,32*s,Tool::Demo},{w-54*s,18*s,36*s,36*s,Tool::Help}
    }};
}
struct Canvas {
    std::span<Color> pixels;
    int w,h;
    void pixel(int x,int y,Color c,double coverage) {
        if(unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)||coverage<=0) return;
        auto& dst=pixels[y*w+x];
        dst=coverage>=1?c:mix(dst,c,coverage);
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
    // A small single-stroke alphabet. Each pair encodes one point in
    // the 6 by 9 cap grid. Spaces lift the pen.
    static const char* path(char c) {
        static const char* const letters[]={
            "093069 1767","090040615342030346685909","6110000207194968","0900305165684909",
            "60000969 0454","090060 0454","61100002071949686535","0009 6069 0464",
            "1050 3039 1959","6067492918","0009 6006 2569","000969","0900356069",
            "09006960","100207194958621050","0900406163440404","100207194958621050 4569",
            "09004061634404 3469","6110000234546668491908","0060 3039","000719495860",
            "003960","0019355960","0069 6009","003560 3539","00600969"};
        static const char* const numbers[]={
            "100207194958621050 0861","123039 1959","0110406163040969","001040616343 23536568491908",
            "4950 50060666","600004446568491908","5110220719495865440415","006019",
            "100103155563624010 1507181949586554","0564446261501001031505 64674918"};
        if(c>='A' && c<='Z') return letters[c-'A'];
        if(c>='0' && c<='9') return numbers[c-'0'];
        switch(c) {
            case '+':return "0464 3137";
            case '-':return "0464";
            case '.':return "3839";
            case '?':return "0110506163433536 3939";
            case '/':return "0960";
            case '%':return "0960 102122120110 475658495847";
            default:return "";
        }
    }
    void text(int x,int y,std::string_view value,double size,Color color,double weight=1.5) {
        double step=size/9.,pen=x;
        for(char c:value) {
            const char* s=path(c);
            double a=0,b=0;
            bool first=true;
            while(*s) {
                if(*s==' ') {first=true;++s;continue;}
                double u=pen+(s[0]-'0')*step,v=y+(s[1]-'0')*step;
                if(!first) line(a,b,u,v,weight*step,color);
                a=u;b=v;first=false;s+=2;
            }
            pen+=step*(c==' '?5:c=='.'?6:9);
        }
    }
};

void cursor(Canvas& c,const View& view,const Hit& hit,double r) {
    auto p=view.project(hit.point);
    if(p.z<=0 || p.z>view.focal*3) return;
    double radius=p.z*r;
    int n=std::clamp(int(radius*.8),32,148);
    for(int i=0;i<n;++i) {
        auto point=[&](int i){
            double angle=6.283185307179586*i/n;
            return p+Vec3{radius*std::cos(angle),radius*std::sin(angle),0};
        };
        Vec3 a=point(i),b=point(i+1);
        c.line(a.x,a.y,b.x,b.y,3,ink,.55);
        c.line(a.x,a.y,b.x,b.y,1.4,orange,.9);
    }
    c.line(p.x,p.y,p.x,p.y,6,ink);
    c.line(p.x,p.y,p.x,p.y,3,white);
}
} // namespace

Tool toolAt(int x,int y,int w,int h) {
    if(w<770*unit(w,h)) return Tool::None;
    for(auto b:buttons(w,h)) if(b.inside(x,y)) return b.tool;
    return Tool::None;
}

void overlay(std::span<Color> pixels,int w,int h,const Frame& frame,const Controls& ui) {
    if(!ui.visible) return;
    int s=unit(w,h);
    Canvas c{pixels,w,h};
    if(!ui.help && ui.hit.valid) cursor(c,View(ui.camera,w,h),ui.hit,ui.radius);
    if(w<770*s) return;
    auto label=[&](int x,int y,std::string_view t,Color color,double height=10.) {
        c.text(x,y,t,height*s,color);
    };
    auto ratio=std::clamp(int(std::round(frame.retained*100)),0,100);
    c.panel(18*s,18*s,208*s,54*s,9*s,ink,.94);
    c.line(34*s,36*s,45*s,54*s,4*s,orange);
    c.line(45*s,54*s,55*s,36*s,4*s,white);
    c.line(47*s,36*s,45*s,40*s,4*s,orange);
    label(69*s,30*s,"VOXICS",white,12.);
    label(148*s,30*s,"MILL 04",muted,9.);
    label(69*s,51*s,std::to_string(ratio)+"% ATTACHED",sky,9.);
    if(ui.fps>0) {
        c.panel(w-163*s,18*s,102*s,36*s,8*s,ink,.92);
        label(w-147*s,31*s,std::to_string(int(ui.fps+.5))+" FPS",sky,10.);
    }
    auto table=buttons(w,h);
    c.panel(18*s,h-58*s,180*s,40*s,9*s,ink,.94);
    auto d=int(std::round(ui.radius*100));
    auto radius=std::to_string(d/100)+"."+std::to_string((d/10)%10);
    if(d%10) radius+=std::to_string(d%10);
    label(73*s,h-43*s,radius+" M",white,12.);
    for(auto b:table) {
        std::string text;
        bool selected=false;
        switch(b.tool) {
            case Tool::Pause:text=ui.paused?"RESUME":"PAUSE";selected=ui.paused;break;
            case Tool::Slow:text="SLOW";selected=ui.slow;break;
            case Tool::Reset:text="RESET";break;
            case Tool::Demo:text=ui.demo?"DEMO ON":"PLAY DEMO";selected=ui.demo;break;
            case Tool::Replay:text="REPLAY";break;
            case Tool::Larger:text="+";break;
            case Tool::Smaller:text="-";break;
            case Tool::Help:text="?";selected=ui.help;break;
            default:break;
        }
        bool big=text.size()==1;
        c.panel(b.x,b.y,b.w,b.h,8*s,selected?orange:big?card:ink,.94);
        int width=(big?13:10)*s;
        int at=b.x+b.w/2-(int(text.size())*width-2*s)/2;
        label(at,b.y+(b.h-width)/2,text,selected?ink:big?orange:white,big?13:10);
    }
    if(!ui.notice.empty()) {
        int size=int(ui.notice.size())*10*s+32*s;
        c.panel((w-size)/2,18*s,size,36*s,8*s,ink,.92);
        label((w-size)/2+16*s,31*s,ui.notice,white);
    }
    if(ui.help) {
        int x=w/2-208*s,y=h/2-170*s;
        c.panel(x,y,416*s,340*s,15*s,ink,.97);
        label(x+28*s,y+26*s,"THE MILL",white,16.);
        constexpr const char* lines[][2]={
            {"CLICK","CUT AT CURSOR"},{"DRAG / WHEEL","ORBIT / ZOOM"},{"MIDDLE DRAG","PAN"},
            {"1  2  3  4","CHANGE RADIUS"},{"SPACE  /  .","PAUSE / STEP"},{"S  /  F","SLOW / HOME"},
            {"T  /  R","REPLAY / RESET"},{"D  /  K","DEMO / SAVE TAKE"},{"H  /  ?","HIDE UI / HELP"}};
        int row=0;
        for(auto& line:lines) {
            label(x+28*s,y+(68+row*29)*s,line[0],orange);
            label(x+204*s,y+(68+row*29)*s,line[1],white);
            ++row;
        }
    }
}
} // namespace voxics::millgame
