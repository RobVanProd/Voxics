#include "hud.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>

namespace voxics::game {
namespace {
// A small original bitmap alphabet for the native instrumentation.
using Glyph=std::array<int,7>;
Glyph glyph(char c) {
    constexpr Glyph letters[]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
    constexpr Glyph numbers[]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{30,1,1,14,16,16,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
    if(c>='A' && c<='Z') return letters[c-'A'];
    if(c>='0' && c<='9') return numbers[c-'0'];
    if(c=='/') return {1,1,2,4,8,16,16};
    if(c=='-') return {0,0,0,31,0,0,0};
    if(c=='.') return {0,0,0,0,0,6,6};
    if(c=='%') return {25,25,2,4,8,19,19};
    return {};
}
constexpr Color ink=0x121b21,white=0xf3f2e8,gold=0xffb536,grey=0xb5c6ce,green=0x6ed7ad;
struct Paint {
    std::span<Color> pixels;
    int w,h;
    void fill(int x,int y,int width,int height,Color color) {
        int x0=std::max(0,x),x1=std::min(w,x+width);
        if(x1<=x0) return;
        for(int j=std::max(y,0);j<std::min(y+height,h);++j)
            std::fill_n(pixels.data()+w*j+x0,x1-x0,color);
    }
    void text(int x,int y,std::string_view str,int s,Color color) {
        for(char c:str) {
            auto g=glyph(c);
            for(int j=0;j<7;++j) for(int i=0;i<5;++i) if(g[j]&(16>>i)) fill(x+i*s,y+j*s,s,s,color);
            x+=6*s;
        }
    }
};

constexpr std::array<const char*,8> labels{"PIER","BAY","TRIM","CORNER","RESET","LOAD","PAUSE","REPLAY"};
constexpr std::array<char,8> keys{'1','2','3','4','R','X','P','T'};
constexpr int button=57;
int scale(int w,int h) { return std::max(1,std::min(w/548,h/327)); }
int gap(int w) { return w<780?6:9; }
int itemWidth(int w,int s) { return s*button+gap(w); }
int left(int w,int s) { return (w-int(labels.size())*itemWidth(w,s)+gap(w))/2; }
} // namespace

int toolAt(int x,int y,int w,int h) {
    int s=scale(w,h);
    int offset=x-left(w,s);
    int k=offset/itemWidth(w,s);
    if(y<h-31*s || y>=h-9*s || offset<0 || k>=int(labels.size()) || offset%itemWidth(w,s)>=button*s) return 0;
    return keys[k];
}

void overlay(std::span<Color> pixels,int w,int h,const Snapshot& frame,const Hud& hud) {
    if(!hud.visible) return;
    Paint p{pixels,w,h};
    int s=scale(w,h),pad=9*s;
    p.fill(pad,pad,112*s,21*s,ink);
    for(int k=0;k<3;++k) {
        p.fill(pad+(5+k*4)*s,pad+(5+k*3)*s,3*s,3*s,gold);
        p.fill(pad+(5+k*4)*s,pad+(10+k*3)*s,3*s,2*s,0xb66e26);
    }
    p.text(pad+22*s,pad+7*s,"VOXICS",s,white);
    p.text(pad+64*s,pad+7*s,"YARD 04",s,gold);
    std::string mode=hud.paused?"PAUSED":hud.slow?"SLOW":hud.stress?"LOAD":"LIVE";
    auto fps=std::to_string(int(std::round(hud.fps)));
    p.fill(w-pad-99*s,pad,99*s,21*s,ink);
    p.text(w-pad-93*s,pad+7*s,mode,s,hud.paused||hud.slow?gold:green);
    p.text(w-pad-(int(fps.size())*6+29)*s,pad+7*s,fps+" FPS",s,white);
    if(hud.paused || hud.stress || hud.missed) {
        auto info="TICK "+std::to_string(frame.tick);
        if(hud.selected>=0) info+="  /  ID "+std::to_string(hud.selected);
        if(hud.missed) info+="  /  MISSED "+std::to_string(hud.missed);
        int width=(int(info.size())*6+12)*s;
        p.fill(w-pad-width,pad+24*s,width,17*s,ink);
        p.text(w-pad-width+6*s,pad+29*s,info,s,hud.missed?gold:white);
    }

    {
        int x=pad,y=pad+24*s;
        p.fill(x,y,112*s,(hud.edits?56:43)*s,ink);
        p.text(x+5*s,y+5*s,"GOAL",s,gold);
        p.text(x+55*s,y+5*s,"NOW",s,grey);
        p.text(x+82*s,y+5*s,"AIM",s,grey);
        auto row=[&](int top,std::string_view label,double value,int aim) {
            p.text(x+5*s,y+top*s,label,s,white);
            std::string actual=hud.edits?std::to_string(int(value*100))+"%":"-";
            p.text(x+(75-int(actual.size())*6)*s,y+top*s,actual,s,
                   hud.edits && value*100>=aim?green:white);
            p.text(x+82*s,y+top*s,std::to_string(aim)+"%",s,gold);
        };
        row(18,"DROP",frame.fallen,75);
        row(31,"IN ZONE",frame.contained,80);
        if(hud.edits) {
            p.text(x+5*s,y+44*s,"ASLEEP",s,grey);
            auto count=std::to_string(frame.sleeping)+"/"+std::to_string(frame.loose);
            p.text(x+(101-int(count.size())*6)*s,y+44*s,count,s,frame.settled()?green:white);
        }
    }
    for(int i=0;i<int(labels.size());++i) {
        int x=left(w,s)+itemWidth(w,s)*i,y=h-31*s;
        bool on=(keys[i]=='X' && hud.stress)||(keys[i]=='P' && hud.paused);
        p.fill(x,y,button*s,22*s,on?gold:ink);
        p.fill(x+3*s,y+4*s,11*s,14*s,on?ink:0x33434d);
        p.text(x+6*s,y+7*s,std::string_view(&keys[i],1),s,gold);
        p.text(x+17*s,y+7*s,keys[i]=='P' && hud.paused?"RUN":labels[i],s,on?ink:white);
    }
    std::string_view tip="CLICK TO CUT   /   DRAG TO ORBIT   /   WHEEL TO ZOOM";
    if(hud.stress) tip="JOINT LOAD   /   BLUE LOW   /   ORANGE HIGH";
    else if(frame.overloaded && frame.sleeping==frame.loose)
        tip="LOAD SHIFT   /   JOINTS UNDER STRAIN";
    else if(hud.paused) tip=". STEP  /  S SLOW  /  K SAVE PLAN  /  V TRACK  /  F HOME";
    else if(hud.edits && frame.settled())
        tip=frame.won()?"TARGET MET   /   Z OVERHEAD   /   T REPLAY":"STABLE   /   CUT AGAIN OR RESET";
    else if(hud.edits && !frame.loose) tip="STILL STANDING   /   TRY ANOTHER CUT";
    else if(hud.edits) tip="S SLOW  /  C CLOSE  /  Z TOP  /  F HOME  /  H HIDE";
    int width=(int(tip.size())*6+10)*s;
    p.fill((w-width)/2,h-48*s,width,14*s,ink);
    p.text((w-width)/2+5*s,h-44*s,tip,s,grey);
}
} // namespace voxics::game
