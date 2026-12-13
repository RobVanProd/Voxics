#include "render.hpp"
#include "hud.hpp"
#include "pixels.hpp"
#include "materials.hpp"
#ifndef __EMSCRIPTEN__
#include "voxics/narrowphase_executor.hpp"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>

namespace voxics::game {
namespace {
using namespace materials;
#ifdef __EMSCRIPTEN__
// Only the unaccelerated browser display uses this smaller atlas.
constexpr int sun_size=512;
#else
constexpr int sun_size=768;
#endif
constexpr float sun_scale=sun_size/43.f;
const Vec3 sun=normalized(Vec3{-.75,.96,.67});
const Vec3 light_x=normalized(cross(Y,sun));
const Vec3 light_y=cross(sun,light_x);
constexpr Vec3 origin{0,5.4,0};

Color color(double r,double g,double b) {
    return (byte(r)<<16)|(byte(g)<<8)|byte(b);
}
Color modulate(Color c,double r,double g,double b) {
    return color(((c>>16)&255)*r,((c>>8)&255)*g,(c&255)*b);
}
Color dim(Color c,unsigned k) {
    return (((c&0xff00ffu)*k>>8)&0xff00ffu)|(((c&0xff00u)*k>>8)&0xff00u);
}
Color mix(Color a,Color b,double t) {
    t=std::clamp(t,0.,1.);
    return color(((a>>16)&255)*(1-t)+((b>>16)&255)*t,((a>>8)&255)*(1-t)+((b>>8)&255)*t,
                 (a&255)*(1-t)+(b&255)*t);
}

// Coordinates reaching the clipped rasterizer fit in a signed int.
template<class T> int ceilPixel(T value) {
    int n=int(value);
    return n+(n<value);
}

struct Vertex { float x,y,z,u,v; };
struct RenderTiles : Textures {
#ifdef VOXICS_AVX2
    std::array<std::array<int,16385>,11> packed{};
    std::array<int,16385> fog{};
    RenderTiles() {
        std::memcpy(fog.data(),clouds.data(),clouds.size());
        for(size_t k=0;k<light.size();++k) std::memcpy(packed[k].data(),light[k].data(),light[k].size());
    }
#endif
};
struct Poly {
    std::array<Vertex,6> p;
    int count{},top{},bottom{};
    Color color{};
    const unsigned char* texture{};
#ifdef VOXICS_AVX2
    const int* packed{};
#endif
};

// Clip against the near plane before dividing. The object depth is
// reciprocal camera depth. Sun depth is an orthographic projection.
template<bool light>
bool project(Poly& poly,const Face& f,const View& view,const RenderTiles& maps) {
    const Vec3 c=f.center;
    const Vec3 normal=cross(f.u,f.v);
    if(dot(normal,light?sun:view.eye-c)<=1e-12) return false;
    double top=1e30,bottom=-1e30,left=1e30,right=-1e30;
    auto [u,v]=light?std::pair{0.,0.}:uvScale(f);
    constexpr double near_z=.17;
    int count=0;
    auto vertex=[&](Vec3 p,double x,double y,double depth) {
        double z=depth;
        double sx,sy;
        if(light) {
            sx=sun_size*.5+dot(p,light_x)*sun_scale;
            sy=sun_size*.5+dot(p,light_y)*sun_scale;
        } else {
            z=1/depth;
            sx=view.hw+dot(view.right,p)*view.focal*z;
            sy=view.cy-dot(view.up,p)*view.focal*z;
        }
        double tx=x*u,ty=y*v;
        if(!light && f.textured) {
            auto [a,b,c]=f.uv;
            tx=a.u+x*(b.u-a.u)+y*(c.u-a.u);
            ty=a.v+x*(b.v-a.v)+y*(c.v-a.v);
        }
        poly.p[count++]={float(sx),float(sy),float(z),float(tx*255),float(ty*255)};
        top=std::min(top,sy);bottom=std::max(bottom,sy);
        left=std::min(left,sx);right=std::max(right,sx);
    };
    Vec3 delta=c-(light?origin:view.eye);
    Vec3 prev=delta-f.u+f.v;
    Vec3 axis=light?sun:view.forward;
    double d0=dot(prev,axis),x0=0,y0=1;
    for(int k=0;k<(f.triangle?3:4);++k) {
        double x=(k==1 || (k==2 && !f.triangle)),y=k>=2;
        Vec3 p=delta+f.u*(2*x-1)+f.v*(2*y-1);
        double d=dot(p,axis);
        if(!light && (d>near_z)!=(d0>near_z)) {
            double t=(near_z-d0)/(d-d0);
            vertex(prev+(p-prev)*t,x0+(x-x0)*t,y0+(y-y0)*t,near_z);
        }
        if(light || d>near_z) vertex(p,x,y,d);
        prev=p; d0=d; x0=x; y0=y;
    }
    int w=light?sun_size:int(view.hw*2),h=light?sun_size:int(view.hh*2);
    if(count<3 || bottom<.5 || top>=h || left>=w || right<.5) return false;
    poly.count=count;
    poly.top=std::max(0,ceilPixel(top-.5));
    poly.bottom=std::min(h,ceilPixel(bottom-.5));
    if(poly.bottom<=poly.top || light) return poly.bottom>poly.top;
    const Vec3 n=normalized(normal);
    double direct=std::max(0.,dot(n,sun)),sky=.52+.12*n.y;
    double haze=std::clamp((dot(c-view.eye,view.forward)-42)/99.,0.,.88);
    Color lit=modulate(f.color,(sky*.87+direct*.89)*1.17,(sky*.95+direct*.78)*1.17,(sky*1.13+direct*.59)*1.17);
    if(f.finish==Finish::Pane) {
        Vec3 dir=normalized(c-view.eye);
        double reflection=std::clamp((dir.y-2*dot(n,dir)*n.y)*1.7+.36,0.,1.);
        lit=mix(modulate(f.color,.62,.75,.91),0xb5d8ed,reflection*.83);
        direct*=.52;
    }
    poly.color=mix(lit,0xb2cfde,haze);
    poly.color|=unsigned(byte(255*direct*.76/(sky+direct*.76)))<<24;
    poly.texture=maps.light[int(f.finish)].data();
#ifdef VOXICS_AVX2
    poly.packed=maps.packed[int(f.finish)].data();
#endif
    return true;
}

// The rasterizer traverses convex spans. The texture coordinate is only a
// decorative material sample. Geometry, visibility and shadows use true depth.
template<bool Light>
void raster(const Poly& p,int low,int high,int stride,float* z,Color* color_buffer,
            int row0=0,[[maybe_unused]] bool wide=false) {
    int begin=std::max(p.top,low),end=std::min(p.bottom,high);
    if(begin>=end) return;
    struct Edge { Vertex start,delta; int first,last; };
    // Two monotone chains bound a clipped convex face. Pair edges once
    // for the rows they share. This avoids per-pixel-row edge searches.
    std::array<Edge,6> left,right;
    int nl=0,nr=0;
    for(int k=0;k<p.count;++k) {
        Vertex a=p.p[k],b=p.p[k+1==p.count?0:k+1];
        bool from_left=(a.y<b.y)!=Light;
        if(a.y>b.y) std::swap(a,b);
        if(b.y-a.y<1.e-6f) continue;
        int first=std::max(begin,ceilPixel(a.y-.5f));
        int last=std::min(end,ceilPixel(b.y-.5f));
        if(last<=first) continue;
        float r=1.f/(b.y-a.y);
        auto& edge=from_left?left[nl++]:right[nr++];
        edge={a,{(b.x-a.x)*r,0,(b.z-a.z)*r,(b.u-a.u)*r,(b.v-a.v)*r},first,last};
    }
    for(int l=0;l<nl;++l) for(int r=0;r<nr;++r) {
        const Edge& lo=left[l];
        const Edge& hi=right[r];
        int first=std::max(lo.first,hi.first),last=std::min(lo.last,hi.last);
        for(int y=first;y<last;++y) {
            auto at=[y](const Edge& e) {
                float t=y+.5f-e.start.y;
                return Vertex{e.start.x+t*e.delta.x,0,e.start.z+t*e.delta.z,
                              e.start.u+t*e.delta.u,e.start.v+t*e.delta.v};
            };
            Vertex a=at(lo),b=at(hi);
            int from=std::max(0,ceilPixel(a.x-.5f));
            int to=std::min(stride,ceilPixel(b.x-.5f));
            if(from>=to || b.x<=a.x) continue;
            float inv=1.f/(b.x-a.x);
            float dz=(b.z-a.z)*inv;
            float offset=from+.5f-a.x;
            const int base=(y-row0)*stride+from;
            float value=a.z+offset*dz;
            if constexpr(Light) {
                for(int x=0;x<to-from;++x) z[base+x]=std::max(value+x*dz,z[base+x]);
            } else {
                constexpr float scale=4096;
                float du=(b.u-a.u)*inv,dv=(b.v-a.v)*inv;
                int u=int((a.u+du*offset)*scale),v=int((a.v+dv*offset)*scale);
                int iu=to-from==1?0:int(du*scale),iv=to-from==1?0:int(dv*scale);
                int first=0;
#ifdef VOXICS_AVX2
                if(wide && to-from>=16) first=pixels::paint(to-from,z+base,color_buffer+base,
                    p.packed,value,dz,u,v,iu,iv,p.color);
#endif
                for(int x=first;x<to-from;++x) {
                    float depth=value+x*dz;
                    if(depth<=z[base+x]) continue;
                    z[base+x]=depth;
                    int ix=((u+x*iu)>>12)&255,iy=((v+x*iv)>>12)&255;
                    color_buffer[base+x]=dim(p.color,p.texture[256*iy+ix]) | (p.color&0xff000000u);
                }
            }
        }
    }
}


// Each of the three glint frequencies is constant between adjacent
// multiples of 5 or 12. Sixty columns give sixteen runs. The second
// ripple uses y/2, so the complete pattern repeats every 512 rows.
struct SurfaceTiles {
    static constexpr int step=60,runs=16;
    static constexpr int limits[]={0,5,10,12,15,20,24,25,30,35,36,40,45,48,50,55,60};
    static constexpr Color gravel[]={0x999895,0xb4aca0,0xa7a19a};
    std::array<int,3*65536> apron;
    int stride;
    std::vector<double> ripple;
    SurfaceTiles(const Textures& textures,int width):
        stride((width+step-1)/step*runs),ripple(stride*512) {
        for(int t=0;t<3;++t) for(int i=0;i<65536;++i)
            apron[t*65536+i]=int(dim(gravel[t],textures.light[int(Finish::Asphalt)][i])|0x95000000u);
        for(int y=0;y<512;++y) for(int i=0;i<stride;++i) {
            int x=i/runs*step+limits[i%runs];
            double glint=noise(x/12,y)*.1+noise(x/5,y/2)*.082+noise(0,y)*.052;
            double line=std::max(0.,.16-std::abs(noise(x/24,y)))*.62;
            ripple[y*stride+i]=glint+line;
        }
    }
    void basin(Color* dst,int y,int left,int right,Color water,double clear,[[maybe_unused]] bool wide) const {
        if(left>=right) return;
        double r=water>>16,g=(water>>8)&255,b=water&255;
        const double* row=ripple.data()+(y&511)*stride;
        for(int x=left/step*step;x<right;x+=step) {
            const double* pattern=row+x/step*runs;
#ifdef VOXICS_AVX2
            if(wide && x>=left && x+step<=right) {
                pixels::water<limits,0>(dst+x,pattern,water,clear);
                pixels::water<limits,8>(dst+x,pattern,water,clear);
                continue;
            }
#endif
            for(int j=0;j<runs;++j) {
                int start=std::max(left,x+limits[j]),end=std::min(right,x+limits[j+1]);
                if(start>=end) continue;
                // t is in [0,1] by construction.
                double t=.12+pattern[j]*clear,a=1-t;
                Color c=(Color(r*a+228*t)<<16)|(Color(g*a+241*t)<<8)|Color(b*a+245*t);
                std::fill_n(dst+start,end-start,c);
            }
        }
    }
};

struct Buffer {
    std::vector<float> z;
    std::vector<Color> owned;
    std::span<Color> pixels;
    Buffer(int w,int h):z(w*h),owned(w*h),pixels(owned) {}
};

struct Axis {
    float x,y,z;
    Axis(Vec3 v):x(float(dot(v,light_x)*sun_scale)),y(float(dot(v,light_y)*sun_scale)),
                z(float(dot(v,sun))) {}
};
} // namespace

struct Renderer::Impl {
    const Scenery& scenery;
    RenderTime times;
#ifdef VOXICS_AVX2
    bool wide{};
#else
    static constexpr bool wide=false;
#endif
    int w,h,extra;
    Buffer frame,bg;
    std::optional<Camera> cached,previous;
    std::vector<float> shadow;
    struct Span { int first,last; };
    std::vector<Aabb> local;
    std::vector<Span> lit_region,near_region;
    // The renderer is re-created on changes of canvas resolution. The
    // weathered surfaces and clouds have no resolution-dependent data.
    static const RenderTiles& tiles() {
        static const RenderTiles maps;
        return maps;
    }
    const RenderTiles& textures=tiles();
    SurfaceTiles surface{textures,w};
    std::vector<Poly> draw_list,light_list;
#ifndef __EMSCRIPTEN__
    std::unique_ptr<DeterministicPairExecutor> pool;
#endif

    Impl(const Scenery& scene,int width,int height,unsigned workers,[[maybe_unused]] PixelPath path):
        scenery(scene),w(width),h(height),extra(int(std::ceil(h*Camera::travel))),
        frame(w,h),bg(w,h+extra),shadow(sun_size*sun_size),
        lit_region(h),near_region(h) {
#ifdef VOXICS_AVX2
        wide=path==PixelPath::Auto && pixels::available();
#endif
#ifndef __EMSCRIPTEN__
        if(workers>1) pool=std::make_unique<DeterministicPairExecutor>(workers);
#else
        (void)workers;
#endif
        draw_list.reserve(5000);light_list.reserve(3500);
        refreshSkins();
    }
    void refreshSkins() {
        local.clear();
        for(const auto& mesh:scenery.skins) {
            auto& b=local.emplace_back();
            for(auto& f:mesh) {
                Vec3 span=abs(f.u)+abs(f.v);
                b.include(f.center-span);
                b.include(f.center+span);
            }
        }
    }
    template<class Job> void bands(int height,Job job) {
#ifndef __EMSCRIPTEN__
        if(pool) {
            size_t n=pool->threadCount()*5;
            pool->parallelFor(n,[&](size_t k){job(int(k*height/n),int((k+1)*height/n));});
            return;
        }
#endif
        job(0,height);
    }

    void environment(const View& view,int lo,int hi,Buffer& dst,int row0) {
        // This infinite ground is the same horizontal plane as the physics.
        // The far quay and skyline are decoration outside the play area.
        for(int y=lo;y<hi;++y) {
            Vec3 dir=view.forward+view.up*((view.cy-y-.5)/view.focal);
            int k=(y-row0)*w;
            if(dir.y>-.001) {
                double tone=std::clamp(-dir.y*3.6+1.,0.,1.);
                Color sky=mix(0x4581b3,0xd1e1e5,tone*tone);
                int row=int((y+view.cy)*.51);
                int last=std::numeric_limits<int>::min();
                Color color=sky;
                std::fill_n(dst.z.data()+k,w,0.f);
                for(int x=0;x<w;++x) {
                    int i=int((x+view.hw)*.119+view.forward.x*83);
                    if(i!=last) {
                        last=i;
                        double cloud=std::max(0,int(textures.clouds[((row&255)<<8)+(i&255)])-87)/270.;
                        color=mix(sky,0xfffcf0,cloud);
                        double hill=(textures.clouds[(64<<8)+(i&255)]+textures.clouds[(87<<8)+((i*4)&255)]*.16)*.00045;
                        if(dir.y<hill) color=mix(0x9dbacb,0xc7dde4,1.-dir.y/.09);
                    }
                    dst.pixels[k+x]=color;
                }
                continue;
            }
            double depth=-view.eye.y/dir.y;
            Vec3 start=view.eye+dir*depth;
            Vec3 dx=view.right*(depth/view.focal);
            double fog=std::clamp((depth-37.)/103.,0.,1.);
            Color water=mix(0x316175,0xc4dae3,fog);
            std::fill_n(dst.z.data()+k,w,float(1/depth));
            // Intersect the row with the quay once. The three glint
            // frequencies have constant values inside each of these runs.
            int first=0,last=w;
            auto clip=[&](double c,double step,double lo,double hi) {
                if(step==0.) {
                    if(c<lo || c>hi) last=0;
                    return;
                }
                double a=(lo-c)/step+view.hw-.5,b=(hi-c)/step+view.hw-.5;
                if(a>b) std::swap(a,b);
                first=std::max(first,int(std::clamp(std::ceil(a),0.,double(w))));
                last=std::min(last,int(std::clamp(std::floor(b)+1,0.,double(w))));
            };
            clip(start.x,dx.x,-39.,39.);
            clip(start.z,dx.z,-18.2,36.);
            if(last<=first) first=last=0;
            surface.basin(dst.pixels.data()+k,y,0,first,water,1-fog,wide);
            surface.basin(dst.pixels.data()+k,y,last,w,water,1-fog,wide);
#ifdef VOXICS_AVX2
            if(wide) first=pixels::apron(first,last,dst.pixels.data()+k,surface.apron.data(),
                                        view.hw,start.x,start.z,dx.x,dx.z);
#endif
            for(int x=first;x<last;++x) {
                double wx=start.x+dx.x*(x+.5-view.hw),wz=start.z+dx.z*(x+.5-view.hw);
                int u=int((wx+80)*52),v=int((wz+80)*52);
                int band=std::abs(wx)<10.2 && std::abs(wz)<6.15 ? 1 : 0;
                if(std::abs(wz)>8.95 && std::abs(wz)<9.55) band=2;
                dst.pixels[k+x]=surface.apron[band*65536+(u&255)+((v&255)<<8)];
            }
        }
    }

    void background(View view,Buffer& dst,int row0,int rows) {
        // Cache the extra strip once. Following a fall only shifts the
        // optical center and reads a different range of these same rays.
        view.hh+=extra*.5;
        draw_list.clear();
        for(auto& f:scenery.yard) {
            auto& poly=draw_list.emplace_back();
            if(!project<false>(poly,f,view,textures)) draw_list.pop_back();
        }
        bands(rows,[&](int lo,int hi){
            environment(view,lo+row0,hi+row0,dst,row0);
            for(auto& p:draw_list) raster<false>(p,lo+row0,hi+row0,w,dst.z.data(),dst.pixels.data(),row0,wide);
        });
    }

    // Screen-space work bounds only. Every shadow caster is inside its mesh
    // bounds and its shadow on a receiver above ground is inside the prism
    // between those corners and their projections onto the yard.
    void include(const View& view,const Transform& transform,const Aabb& box) {
        Aabb area;
        bool close=false;
        auto accumulate=[&](Vec3 corner) {
            auto screen=view.project(corner);
            if(screen.z<=.18) close=true;
            else area.include(screen);
        };
        auto add=[&](std::vector<Span>& spans,int pad) {
            int from=close?0:std::max(0,int(area.min.y)-pad);
            int to=close?h:std::min(h,int(area.max.y)+pad+1);
            int x0=close?0:std::max(0,int(area.min.x)-pad);
            int x1=close?w:std::min(w,int(area.max.x)+pad+1);
            if(x0>=x1) return;
            for(int y=from;y<to;++y) {
                spans[y].first=std::min(spans[y].first,x0);
                spans[y].last=std::max(spans[y].last,x1);
            }
        };
        std::array<Vec3,8> corners;
        for(int i=0;i<8;++i) {
            corners[i]=transform.apply({i&1?box.max.x:box.min.x,i&2?box.max.y:box.min.y,
                                        i&4?box.max.z:box.min.z});
            accumulate(corners[i]);
        }
        add(near_region,12);
        for(auto p:corners) accumulate(p-sun*((p.y+.1)/sun.y));
        add(lit_region,10);
    }

    void shadows(const View& view,int lo,int hi) {
        Axis step(view.right/view.focal),eye(view.eye-origin);
        for(int y=lo;y<hi;++y) {
            int base=y*w;
            Axis start(view.forward+view.up*((view.cy-y-.5)/view.focal)-view.right*((view.hw-.5)/view.focal));
            int first=lit_region[y].first;
#ifdef VOXICS_AVX2
            if(wide) first=pixels::shadows(first,lit_region[y].last,frame.pixels.data()+base,
                frame.z.data()+base,shadow.data(),sun_size,sun_size*.5f-.5f+eye.x,
                sun_size*.5f-.5f+eye.y,eye.z,start.x,start.y,start.z,step.x,step.y,step.z);
#endif
            for(int x=first;x<lit_region[y].last;++x) {
                Color& c=frame.pixels[base+x];
                unsigned power=c>>24;
                if(!power) continue;
                float z=1/frame.z[base+x];
                float u=sun_size*.5f-.5f+eye.x+(start.x+x*step.x)*z;
                float v=sun_size*.5f-.5f+eye.y+(start.y+x*step.y)*z;
                if(u<0 || v<0 || u>=sun_size-1 || v>=sun_size-1) continue;
                int a=int(u),b=int(v);
                float d=eye.z+(start.z+x*step.z)*z+.068f;
                const float* p=shadow.data()+b*sun_size+a;
                float fx=u-a,fy=v-b;
                float occluded=((d<p[0])*(1-fx)+(d<p[1])*fx)*(1-fy)
                              +((d<p[sun_size])*(1-fx)+(d<p[sun_size+1])*fx)*fy;
                if(occluded>0) {
                    unsigned factor=unsigned(power*occluded);
                    c=dim(c,256-factor*23/25)+(factor/16)*0x010203u;
                }
            }
        }
    }

    // Opposite depth taps largely cancel on slopes. Sample at half size and
    // apply to the same surface only, avoiding halos on foreground edges.
    void contactShade(int lo,int hi) {
        const int r=std::clamp(h/90,4,16);
        for(int y=2*std::max(lo,(r+1)/2);y<std::min(2*hi,h-r);y+=2) {
            int end=std::min(w-r,near_region[y].last);
            int first=(std::max(r,near_region[y].first)+1)&~1;
#ifdef VOXICS_AVX2
            if(wide) first=pixels::contact(first,end,frame.pixels.data()+y*w,frame.z.data()+y*w,w,r);
#endif
            for(int x=first;x<end;x+=2) {
                int i=y*w+x;
                auto z=&frame.z[i];
                float center=*z;
                if(center<.013f) continue;
                float unit=1.f/((center*center)*.25f);
                auto sample=[&](int k){
                    float d=(z[k]-center)*unit;
                    return std::clamp(d,-1.f,1.f)*std::max(0.f,1.f-std::abs(d)*.115f);
                };
                auto pair=[&](int k){return std::max(0.f,sample(k)+sample(-k)-.035f);};
                float amount=pair(r)+pair(r*w)+pair(2+2*w)+pair(2-2*w);
                if(amount>.08f) {
                    unsigned k=256-unsigned(22*amount);
                    for(int offset:{0,1,w,w+1}) if(std::abs(z[offset]-center)*unit<1.7f)
                        frame.pixels[i+offset]=dim(frame.pixels[i+offset],k);
                }
            }
        }
    }

    struct Puff {
        int x,y,r;
        float depth,opacity;
        Color color;
        unsigned seed;
    };
    std::vector<Puff> dust;

    void particles(const Effects& effects,const View& view) {
        dust.clear();
        auto grit=[&](Vec3 center,double size,Color col,unsigned seed,double age) {
            Vec3 p=view.project(center);
            if(!(p.z>.25 && p.z<100.)) return;
            int r=std::clamp(int(.5+size*view.focal/(2*p.z)),1,14);
            int cx=int(p.x),cy=int(p.y);
            if(cx<=r*2 || cx>=w-r*2 || cy<=r*2 || cy>=h-r*2) return;
            float z=1.f/float(p.z);
            int skew=int(hash(seed+unsigned(age*17))%5)-2;
            Color lit=dim(col,212+(seed&63)),shade=dim(col,104+(seed&63));
            for(int j=-r;j<=r;++j) {
                int start=cx+(j*skew)/3;
                int low=start-r+std::abs(j)/2,high=start+r-std::abs(j)/3;
                for(int i=low;i<high;++i) {
                    int a=(j+cy)*w+i;
                    if(frame.z[a]>=z) continue;
                    frame.pixels[a]=j<=0 && (i<start || skew<0)?lit:shade;
                    if(age==0 && j==r && frame.z[a+w]<=z*1.01f)
                        frame.pixels[a+w]=dim(frame.pixels[a+w],152);
                }
            }
        };
        for(auto& p:effects.chips) grit(p.center,p.size,p.color,p.seed,0);
        for(auto& p:effects.particles) {
            if(!p.dust) { grit(p.center,p.size,p.color,p.seed,p.age); continue; }
            Vec3 center=view.project(p.center);
            if(center.z<.5) continue;
            int r=std::min(w/3,int(view.focal*p.size/center.z));
            if(r<2 || center.x+r<0 || center.y+r<0 || center.x-r>=w || center.y-r>=h) continue;
            float weight=float(1-p.age/p.life);
            float alpha=(.45f+.55f*weight)*weight*.58f;
            dust.push_back({int(center.x),int(center.y),r,float(1/center.z),alpha,
                            mix(p.color,0xd2c6af,.64),p.seed});
        }
    }

    // Low frequency volumetric layer. Resolve dust on a quarter-width,
    // quarter-height grid against the opaque depth buffer. Particles and
    // the 3D simulation are unchanged when the render resolution changes.
    std::vector<unsigned short> haze;
    std::vector<Span> haze_span;
    void smoke(int lo,int hi) {
        constexpr int scale=4;
        const int stride=(w+scale-1)/scale+1;
        int from_row=lo/scale,to_row=(hi+scale-1)/scale;
        for(auto p:dust) {
            if(p.y+p.r<lo || p.y-p.r>=hi) continue;
            int step=65536/p.r;
            int from=std::max(0,(p.x-p.r+scale-1)/scale);
            int to=std::min(w/scale,(p.x+p.r+scale-1)/scale);
            for(int y=std::max(from_row,(p.y-p.r+scale-1)/scale);
                y<std::min(to_row,(p.y+p.r+scale-1)/scale);++y) {
                int v=(((y*scale-p.y)*step+65536)>>9);
                unsigned oy=unsigned(v+(p.seed>>8))&255;
                float att=1-((v-128)*(v-128))*(1.f/16384);
                int base=w*y*scale;
                auto& span=haze_span[y];
                span.first=std::min(span.first,from);
                span.last=std::max(span.last,to);
                int begin=from;
#ifdef VOXICS_AVX2
                if(wide) begin=pixels::smoke(from,to,frame.z.data()+base,haze.data()+y*stride,
                                             textures.fog.data(),p.x,step,oy,p.seed,att,p.opacity,p.depth*1.012f);
#endif
                for(int x=begin;x<to;++x) {
                    if(frame.z[base+x*scale]>p.depth*1.012f) continue;
                    int u=(((x*scale-p.x)*step+65536)>>9);
                    float cover=att-((u-128)*(u-128))*(1.f/16384);
                    if(cover<=0) continue;
                    unsigned grain=textures.clouds[oy*256+((u+p.seed)&255)];
                    unsigned alpha=unsigned(cover*p.opacity*(grain+63));
                    auto& a=haze[y*stride+x];
                    a+=((256-a)*alpha)>>8;
                }
            }
        }
    }
    void composite(int lo,int hi) {
        const int stride=(w+3)/4+1;
        for(int y=lo;y<hi;++y) {
            const auto& row=haze_span[y/4];
            const auto& next=haze_span[y/4+1];
            int first=std::max(0,std::min(row.first,next.first)-1);
            int last=std::max(row.last,next.last);
            if(last<=first) continue;
            int v=y&3;
            const auto* top=haze.data()+(y/4)*stride;
#ifdef VOXICS_AVX2
            if(wide) first=pixels::composite(first,last,frame.pixels.data()+y*w,top,top+stride,v);
#endif
            const auto* a=top+first;
            const auto* b=a+stride;
            int left=a[0]*(4-v)+b[0]*v;
            for(int x=first*4;x<last*4;x+=4,++a,++b) {
                int right=a[1]*(4-v)+b[1]*v;
                if((left|right)>0) for(int i=0;i<4 && x+i<w;++i) {
                    int alpha=(left*(4-i)+right*i)>>4;
                    auto& c=frame.pixels[y*w+x+i];
                    c=dim(c,256-alpha)+dim(0xc9b69b,alpha);
                }
                left=right;
            }
        }
    }

    void draw(const Snapshot& sim,const Camera& camera,const Hud& hud) {
        using Clock=std::chrono::steady_clock;
        auto stamp=Clock::now();
        auto elapsed=[&]{
            auto t=Clock::now();
            double ms=std::chrono::duration<double,std::milli>(t-stamp).count();
            stamp=t;
            return ms;
        };
        View view(camera,w,h);
        Camera base=camera;
        base.shift=0;
        const int crop=int(view.hh-view.cy);
        const int offset=crop*w;
        // When rotating, project only the visible background rows straight
        // into the output. Cache the entire extra strip for a held camera.
        const bool moving=previous && base!=*previous && (!cached || base!=*cached);
        previous=base;
        if(moving) background(View(base,w,h),frame,crop,h);
        else if(!cached || base!=*cached) {
            background(View(base,w,h),bg,0,h+extra);
            cached=base;
        }
        draw_list.clear();
        light_list.clear();
        std::fill(lit_region.begin(),lit_region.end(),Span{w,0});
        std::fill(near_region.begin(),near_region.end(),Span{w,0});
        for(int id=0;id<int(scenery.skins.size());++id) {
            const auto& pose=sim.poses[id];
            if(!pose.visible()) continue;
            include(view,pose.from_rest,local[id]);
            const Mat3 rotation=rotationMatrix(pose.from_rest.rotation);
            for(const auto& skin:scenery.skins[id]) {
                if(skin.fragile && sim.effects.broken(id)) continue;
                Face f=skin;
                f.center=pose.from_rest.position+rotation*f.center;
                f.u=rotation*f.u;f.v=rotation*f.v;
                const int target=sim.targetOf(id,skin);
                if(hud.stress && pose.phase==Phase::Fixed)
                    f.color=mix(0x308695,0xf05121,sim.stress[target]);
                if(target==hud.selected) f.color=mix(f.color,0xffb72e,.62);
                if(f.casts) {
                    auto& p=light_list.emplace_back();
                    if(!project<true>(p,f,view,textures)) light_list.pop_back();
                }
                auto& p=draw_list.emplace_back();
                if(!project<false>(p,f,view,textures)) draw_list.pop_back();
            }
        }
        times.project=elapsed();
        bands(sun_size,[&](int lo,int hi) {
            std::fill(shadow.begin()+lo*sun_size,shadow.begin()+hi*sun_size,-1000.f);
            for(auto& p:light_list) raster<true>(p,lo,hi,sun_size,shadow.data(),nullptr);
        });
        times.sun=elapsed();
        bands(h,[&](int lo,int hi) {
            if(!moving) {
                int start=lo*w,end=hi*w;
                std::copy_n(bg.z.begin()+start+offset,end-start,frame.z.begin()+start);
                std::copy_n(bg.pixels.begin()+start+offset,end-start,frame.pixels.begin()+start);
            }
            for(auto& p:draw_list) raster<false>(p,lo,hi,w,frame.z.data(),frame.pixels.data(),0,wide);
            shadows(view,lo,hi);
        });
        bands(h/2,[&](int lo,int hi){contactShade(lo,hi);});
        times.paint=elapsed();
        particles(sim.effects,view);
        if(!dust.empty()) {
            const int lines=(h+3)/4;
            haze_span.assign(lines+1,Span{w,0});
            haze.assign((lines+1)*((w+3)/4+1),0);
            bands(lines,[&](int lo,int hi){smoke(lo*4,hi*4);});
            bands(h,[&](int lo,int hi){composite(lo,hi);});
        }
        overlay(frame.pixels,w,h,sim,hud);
        times.effects=elapsed();
    }
};

Renderer::Renderer(const Scenery& s,int w,int h,unsigned workers,PixelPath path):
    impl_(std::make_unique<Impl>(s,w,h,workers,path)) {}
Renderer::~Renderer()=default;
bool Renderer::acceleratedPixels() const {return impl_->wide;}
void Renderer::refreshSkins() {impl_->refreshSkins();}
RenderTime Renderer::timing() const {return impl_->times;}
int Renderer::width() const {return impl_->w;}
int Renderer::height() const {return impl_->h;}
std::span<const Color> Renderer::pixels() const { return impl_->frame.owned; }
void Renderer::draw(const Snapshot& s,const Camera& c,const Hud& hud) { impl_->draw(s,c,hud); }
void Renderer::drawTo(std::span<Color> target,const Snapshot& s,const Camera& c,const Hud& hud) {
    auto& frame=impl_->frame;
    if(target.size()!=frame.owned.size()) throw std::invalid_argument("incorrect frame storage size");
    frame.pixels=target;
    try {impl_->draw(s,c,hud);}
    catch(...) {frame.pixels=frame.owned;throw;}
    frame.pixels=frame.owned;
}
} // namespace voxics::game
