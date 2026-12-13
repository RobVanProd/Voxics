#include "render.hpp"
#include "palette.hpp"
#include "pixels.hpp"

#ifndef __EMSCRIPTEN__
#include "voxics/narrowphase_executor.hpp"
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <limits>
#include <optional>
#include <cmath>
#include <stdexcept>

namespace voxics::millgame {
View::View(Camera c,int width,int height) {
    double ca=std::cos(c.yaw),sa=std::sin(c.yaw),cp=std::cos(c.pitch),sp=std::sin(c.pitch);
    right={ca,0,-sa};
    forward={-cp*sa,-sp,-cp*ca};
    down=cross(forward,right);
    eye=c.focus-forward*c.distance;
    focal=(height*.5)/std::tan(c.fov*.5);
    cx=(width-1)*.5;cy=(height-1)*.5;
}
Vec3 View::ray(double x,double y) const {
    return normalized(right*(x-cx)+down*(y-cy)+forward*focal);
}
Vec3 View::project(Vec3 p) const {
    Vec3 d=p-eye;
    double z=focal/dot(d,forward);
    return {cx+dot(d,right)*z,cy+dot(d,down)*z,z};
}

namespace {
#ifdef VOXICS_AVX2
namespace wide=voxics::game::pixels;
const bool fast=wide::available();
const auto shadowRow=__builtin_cpu_supports("avx512f")?scan::sunlight:wide::shadows;
#endif
using Clock=std::chrono::steady_clock;
constexpr int sunSize=896;
constexpr double sunScale=sunSize/40.;
const Vec3 light=normalized(Vec3{-.62,.85,.76});
const Vec3 east=normalized(cross(axes[1],light));
const Vec3 south=cross(east,light);
constexpr Vec3 target{0,5.,0};
constexpr int band=48;
constexpr int chipBand=24;
static_assert(band%chipBand==0);

// Projected coordinates are in the signed pixel range. Convert once.
// Truncation already rounds up negative positions at the viewport edge.
template<class T> int pixelCeil(T f) {
    int n=int(f);
    return n+int(T(n)<f);
}

struct Point {float x,y,z;};
Point point(Vec3 p) {return {float(p.x),float(p.y),float(p.z)};}
struct Map {
    float u,v,d;
    float w;
};
struct Paint {
    const unsigned char* tile{};
    Map u,v;
    Color color;
};
struct Poly {
    std::array<Point,4> vertices;
    int top,bottom;
    int start;
    Paint ink;
};

struct DrawList {
    std::vector<Poly> polygons;
    std::vector<std::vector<int>> rows;
    int w{},h{};
    void clear(int width,int height) {
        w=width;h=height;
        polygons.clear();
        rows.resize((h+band-1)/band);
        for(auto& r:rows) r.clear();
    }
    void quad(const std::array<Point,4>& p,const Paint& ink) {
        int top=p[0].y<p[1].y?0:1,other=p[2].y<p[3].y?2:3;
        if(p[other].y<p[top].y) top=other;
        float y0=p[top].y,y1=std::max({p[0].y,p[1].y,p[2].y,p[3].y});
        if(y1<=0 || y0>=h) return;
        int lo=std::max(0,pixelCeil(y0)),hi=std::min(h,pixelCeil(y1));
        if(lo>=hi) return;
        if(std::min({p[0].x,p[1].x,p[2].x,p[3].x})>=w ||
           std::max({p[0].x,p[1].x,p[2].x,p[3].x})<=0) return;
        int id=int(polygons.size());
        polygons.push_back({p,lo,hi,top,ink});
        for(int b=lo/band;b<=(hi-1)/band;++b) rows[b].push_back(id);
    }
};

struct Batch {DrawList screen,sun;};

struct Edge {
    float x{},dx{},z{},dz{};
    int end=-1,k;
    explicit Edge(int start):k(start) {}
    void setup(const Poly& poly,int y,int step) {
        for(int i=0;i<4;++i) {
            auto p=poly.vertices[k];
            k=(k+step)&3;
            auto q=poly.vertices[k];
            if(q.y<=y) continue;
            float scale=1/(q.y-p.y);
            dx=(q.x-p.x)*scale;
            dz=(q.z-p.z)*scale;
            x=p.x+dx*(y-p.y);
            z=p.z+dz*(y-p.y);
            end=pixelCeil(q.y);
            return;
        }
        throw std::logic_error("nonconvex mill face");
    }
    void next() {x+=dx;z+=dz;}
};

template<bool shadow>
void raster(const DrawList& list,int section,float* depth,Color* pixels) {
    int y0=section*band,y1=y0+band;
    for(int index:list.rows[section]) {
        auto& poly=list.polygons[index];
        Edge a(poly.start),b(poly.start);
        const auto& ink=poly.ink;
        for(int y=std::max(y0,poly.top);y<std::min(y1,poly.bottom);++y,a.next(),b.next()) {
            if(a.end<=y) a.setup(poly,y,1);
            if(b.end<=y) b.setup(poly,y,3);
            int l=std::max(0,pixelCeil(std::min(a.x,b.x)));
            int r=std::min(list.w,pixelCeil(std::max(a.x,b.x)));
            if(l>=r) continue;
            float dz=(b.z-a.z)/(b.x-a.x);
            float z=a.z+dz*(l-a.x);
            int off=y*list.w;
            float* line=depth+off;
            if constexpr(shadow) {
                for(int x=l;x<r;++x,z+=dz) line[x]=std::max(line[x],z);
            } else if(!ink.tile) {
                for(int x=l;x<r;++x,z+=dz) if(z>line[x]) {
                    line[x]=z;
                    pixels[off+x]=ink.color;
                }
            } else {
                const auto& u=ink.u;
                const auto& v=ink.v;
                float ut=u.d+u.v*y+u.u*l,vt=v.d+v.v*y+v.u*l;
                for(int x=l;x<r;++x,z+=dz,ut+=u.u,vt+=v.u) if(z>line[x]) {
                    float d=1/z;
                    int i=int(ut*d+u.w),j=int(vt*d+v.w);
                    pixels[off+x]=dim(ink.color,ink.tile[(i&255)+((j&255)<<8)]) | (ink.color&0xff000000u);
                    line[x]=z;
                }
            }
        }
    }
}

Point lit(Vec3 p) {
    Vec3 delta=p-target;
    return {float(sunSize*.5+dot(east,delta)*sunScale),float(sunSize*.5+dot(south,delta)*sunScale),
            float(dot(light,delta))};
}

Color illuminate(Color c,Vec3 n,double shade=1.) {
    double sun=std::max(0.,dot(n,light));
    double sky=.52+.16*n.y;
    unsigned power=unsigned(sun*170.);
    return (power<<24)|tint(c,(sky+.84*sun)*shade,(sky+.07+.70*sun)*shade,(sky+.17+.45*sun)*shade);
}

void structure(Batch& dst,const View& view,const Instance& instance,
               std::span<const Panel> panels,bool cast=true) {
    auto& pose=instance.pose;
    auto eye=pose.inverse(view.eye);
    auto r=inverseRotate(pose.rotation,view.right);
    auto d=inverseRotate(pose.rotation,view.down);
    auto f=inverseRotate(pose.rotation,view.forward);
    std::array<Vec3,3> basis;
    std::array<Map,3> uv;
    for(int k=0;k<3;++k) {
        basis[k]=rotate(pose.rotation,axes[k]);
        uv[k]={float(r[k]*80/view.focal),float(d[k]*80/view.focal),
               float((f[k]-(view.cx*r[k]+view.cy*d[k])/view.focal)*80),
               float(eye[k]*80+8192.)};
    }
    for(auto& q:panels) {
        int k=q.normal/2,j=(k+1)%3,l=(k+2)%3;
        double side=q.normal&1?-1.:1.;
        Vec3 n=basis[k]*side;
        bool visible=(eye[k]-q.origin[k]*lab::mill::pitch)*side>1.e-7;
        bool casts=cast && dot(light,n)>0;
        if(!visible && !casts) continue;
        Vec3 p=pose.apply(corner(q.origin));
        Vec3 u=basis[j]*(q.width*lab::mill::pitch),v=basis[l]*(q.height*lab::mill::pitch);
        if(casts) dst.sun.quad({lit(p),lit(p+u),lit(p+u+v),lit(p+v)},{});
        if(visible) {
            auto project=[&](Vec3 v){auto a=view.project(v);a.z/=view.focal;return point(a);};
            std::array<Point,4> pts{project(p),project(p+u),project(p+u+v),project(p+v)};
            bool close=false;
            for(auto& a:pts) close|=a.z<=0 || a.z>3;
            if(close) continue;
            if(j==1 || (k==1 && j==2)) std::swap(j,l);
            auto& tiles=palette::atlas().tile;
            auto tex=q.scar?palette::broken:int(q.material);
            auto base=palette::base(q.material,q.scar);
            if(q.material==Material::Glass && !q.scar) {
                // A little change in sky reflection as you orbit, with
                // different pane values in each storey and window bay.
                double angle=std::max(0.,-dot(n,view.forward));
                auto bay=unsigned((q.origin[j]+128)/16)+(q.origin.y/32)*451u;
                base=mix(base,0xa5c7db,.46*(1-angle)+.23*variation(bay));
            }
            if(q.material==Material::Trim && q.origin.y<25 && std::abs(q.origin[j])<11)
                base=0x486061;
            auto color=illuminate(base,n);
            dst.screen.quad(pts,{tiles[tex].data(),uv[j],uv[l],color});
        }
    }
}

// A chip triangle shares each scanline boundary with its neighbors.
struct Vertex {
    float x,y,z;
    int row;
    Vertex()=default;
    Vertex(Point p):x(p.x),y(p.y),z(p.z),row(pixelCeil(p.y)){}
};
struct Spall {
    // Small crushed pieces are six-vertex wedges. They share the parent
    // frame orientation on separation and keep turning after impact.
    Vertex a,b,c,d,e,f;
    Color stone;
    std::array<Color,3> sides;
    std::array<bool,3> front;
    bool top;
    int lo,hi;
};
struct PebbleShadow { float x,y,r,z; };
// A settled chip can be uncovered again by a moving piece. Keep its own
// covered pixels before depth testing or lighting, never the pixels that
// happened to win a previous frame. The camera must be identical too.
struct Stamp {
    struct Run {int at,end;float z,dz;Color color;};
    std::vector<Run> samples;
    Chip key{};
    bool ready=false,seen=false;
    bool matches(const Chip& c) const {
        return seen && key.seed==c.seed && key.material==c.material &&
           !std::memcmp(&key.position,&c.position,sizeof(Vec3)) &&
           !std::memcmp(&key.rotation,&c.rotation,sizeof(Quat)) &&
           !std::memcmp(&key.half,&c.half,sizeof(Vec3));
    }
    bool same(const Chip& c) {
        if(matches(c)) return true;
        key=c;
        ready=false;
        seen=true;
        return false;
    }
};
struct Gravel {
    int pieces{};
    std::vector<PebbleShadow> spots;
    std::vector<std::vector<Stamp::Run>> visible;
    std::array<std::vector<int>,(sunSize+band-1)/band> occluders;
    void clear(int height) {
        pieces=0;
        spots.clear();
        visible.resize((height+chipBand-1)/chipBand);
        for(auto& bin:visible) bin.clear();
        for(auto& bin:occluders) bin.clear();
    }
    void add(const View& view,const Chip& chip,Stamp& cache,int width,int height) {
        bool repeat=cache.same(chip);
        Vec3 delta=chip.position-view.eye;
        double depth=dot(view.forward,delta);
        if(depth<=.35) return;
        Vec3 p=view.project(chip.position);
        float size=float((chip.half.x+chip.half.y+chip.half.z)*.33);
        if(size>.047f) {
            auto s=lit(chip.position);
            spots.push_back({s.x,s.y,float(size*sunScale),s.z+.73f*size});
            auto& c=spots.back();
            int low=std::max(0,pixelCeil(c.y-c.r)),high=std::min(sunSize,pixelCeil(c.y+c.r));
            for(int j=low/band;j*band<high && low<high;++j)
                occluders[j].push_back(int(spots.size())-1);
        }
        if(p.x<-4*size*p.z || p.x>2*view.cx+4*size*p.z || p.y<-4*size*p.z ||
           p.y>2*view.cy+4*size*p.z) return;
        ++pieces;
        if(repeat && cache.ready) {
            for(auto& span:cache.samples)
                visible[span.at/(width*chipBand)].push_back(span);
            return;
        }
        auto color=properties(chip.material).albedo;
        auto base=tint(color,.88,.85,.80);
        double brightness=.82+.34*variation(chip.seed+6);
        int index=int(chip.seed%3);
        int u=index,v=(index+1)%3,w=(index+2)%3;
        Vec3 n=rotate(chip.rotation,axes[u]);
        Vec3 m=rotate(chip.rotation,axes[v]);
        Vec3 z=rotate(chip.rotation,axes[w]);
        auto project=[&](Vec3 axis) {
            double dz=dot(view.forward,axis)/depth;
            return Vec3{dot(view.right,axis)*p.z-dz*(p.x-view.cx),
                        dot(view.down,axis)*p.z-dz*(p.y-view.cy),-dz/depth};
        };
        Vec3 nx=project(n)*chip.half[u],ny=project(m)*chip.half[v],nz=project(z)*chip.half[w];
        p.z=1/depth;
        double lean=variation(chip.seed+9)-.5;
        auto a=p-nx-ny*.72,b=p+nx-ny*.72,c=p+nx*lean+ny*1.18;
        Spall g;
        g.a=point(a-nz);g.b=point(b-nz);g.c=point(c-nz);
        g.d=point(a+nz);g.e=point(b+nz);g.f=point(c+nz);
        double pad=std::abs(nz.y);
        g.lo=pixelCeil(std::min({a.y,b.y,c.y})-pad);
        g.hi=pixelCeil(std::max({a.y,b.y,c.y})+pad);
        // Projected vertices round to float. Bin by the actual rounded
        // triangles and keep the original coarse range test at draw.
        int low=std::min({g.a.row,g.b.row,g.c.row,g.d.row,g.e.row,g.f.row});
        int high=std::max({g.a.row,g.b.row,g.c.row,g.d.row,g.e.row,g.f.row});
        g.top=dot(delta,z)<0;
        g.stone=illuminate(base,g.top?z:-z,brightness);
        auto side=[&](int i,Vec3 normal) {
            g.front[i]=dot(delta,normal)<0;
            if(g.front[i]) g.sides[i]=illuminate(base,normal,brightness);
        };
        side(0,-m);
        side(1,normalized(n*(1.90*chip.half[v])+m*((1-lean)*chip.half[u])));
        side(2,normalized(-n*(1.90*chip.half[v])+m*((1+lean)*chip.half[u])));
        // Interpolate each face once in the original 48-line bands.
        // Queue exact horizontal runs in face order. Independent paint
        // jobs can then share a busy band without restarting the edges.
        // Depth stays incremental, including on a cache hit.
        bool save=repeat && size*p.z<=6;
        if(save) cache.samples.clear();
        for(int first=std::max(0,low)/band*band;first<height && first<high;first+=band) {
            triangles(g,width,first,std::min(height,first+band),
                [&](int y,int a,int b,float z,float dz,Color ink) {
                    Stamp::Run span{a,b,z,dz,ink};
                    visible[y/chipBand].push_back(span);
                    if(save)cache.samples.push_back(span);
                });
        }
        cache.ready=save;
    }

    void shadow(float* map,int first,int last) const {
        for(int i:occluders[first/band]) {
            const auto& c=spots[i];
            int y0=std::max(first,pixelCeil(c.y-c.r));
            int y1=std::min(last,pixelCeil(c.y+c.r));
            for(int y=y0;y<y1;++y) {
                float dy=y-c.y;
                float dx=std::sqrt(std::max(0.f,c.r*c.r-dy*dy));
                int x0=std::max(0,pixelCeil(c.x-dx));
                int x1=std::min(sunSize,pixelCeil(c.x+dx));
                float* row=map+y*sunSize;
                for(int x=x0;x<x1;++x) row[x]=std::max(row[x],c.z);
            }
        }
    }

    template<class Emit>
    static void tri(Vertex a,Vertex b,Vertex c,Color ink,int w,int first,int last,Emit emit) {
        if(a.y>b.y) std::swap(a,b);
        if(b.y>c.y) std::swap(b,c);
        if(a.y>b.y) std::swap(a,b);
        int low=std::max(first,a.row);
        int high=std::min(last,c.row);
        if(low>=high) return;
        int mid=b.row;
        float f=1/(c.y-a.y);
        float dx=(c.x-a.x)*f,dz=(c.z-a.z)*f;
        auto strip=[&](int y0,int y1,Vertex p,Vertex q) {
            if(y0>=y1) return;
            float h=1/(q.y-p.y),s=(q.x-p.x)*h,t=(q.z-p.z)*h;
            float u=a.x+(y0-a.y)*dx,v=a.z+(y0-a.y)*dz,
                  r=p.x+(y0-p.y)*s,k=p.z+(y0-p.y)*t;
            for(int y=y0;y<y1;++y,u+=dx,v+=dz,r+=s,k+=t) {
                int begin=std::max(0,pixelCeil(std::min(u,r)));
                int end=std::min(w,pixelCeil(std::max(u,r)));
                if(begin>=end) continue;
                float step=(v-k)/(u-r);
                float z=v+(begin-u)*step;
                int off=y*w;
                emit(y,off+begin,off+end,z,step,ink);
            }
        };
        strip(low,std::min(high,mid),a,b);
        strip(std::max(low,mid),high,b,c);
    }

    template<class Emit>
    static void triangles(const Spall& g,int w,int first,int last,Emit emit) {
        if(g.lo>=last || g.hi<=first) return;
        auto face=[&](Vertex a,Vertex b,Vertex c,Color color) {
            tri(a,b,c,color,w,first,last,emit);
        };
        if(g.top) face(g.d,g.e,g.f,g.stone);
        else face(g.a,g.b,g.c,g.stone);
        auto side=[&](int i,Vertex a,Vertex b,Vertex c,Vertex d) {
            if(!g.front[i]) return;
            face(a,b,c,g.sides[i]);
            face(a,c,d,g.sides[i]);
        };
        side(0,g.a,g.b,g.e,g.d);side(1,g.b,g.c,g.f,g.e);side(2,g.c,g.a,g.d,g.f);
    }

    void draw(float* depth,Color* pixels,int section,[[maybe_unused]] int limit) const {
#ifdef VOXICS_AVX2
        if(fast) return scan::debris(visible[section],depth,pixels,limit);
#endif
        for(auto& row:visible[section]) {
            float z=row.z;
            for(int j=row.at;j<row.end;++j,z+=row.dz)
                if(depth[j]<z) {depth[j]=z;pixels[j]=row.color;}
        }
    }
};
} // namespace


struct Renderer::Impl {
    int width,height;
    std::vector<float> depth,shadows;
    std::vector<Color> baseColor;
    std::vector<float> baseDepth,baseShadows;
    struct Tile {
        std::shared_ptr<const Skin> skin;
        Transform pose;
        Batch geometry;
        bool update;
        bool matches(const Instance& p) const {
            return skin==p.skin && !std::memcmp(&pose.position,&p.pose.position,sizeof(Vec3)) &&
                   !std::memcmp(&pose.rotation,&p.pose.rotation,sizeof(Quat));
        }
    };
    std::vector<Tile> fixed;
    std::vector<int> project;
    std::vector<char> dirty,cast;
    std::vector<Clock::time_point> completed;
    // The background depth is constant across each row.
    std::vector<Color> pavement;
    std::vector<float> planeDepth;
    std::optional<Camera> previous,cached;
    std::vector<Batch> batches;
    int visibleFixed{},castingFixed{};
    struct Ridge { float far,mid,near; };
    std::vector<Ridge> horizon;
    std::vector<Gravel> gravel;
    std::vector<Stamp> chipCoverage;
    std::optional<Camera> chipCamera;
    std::vector<float> chipDepth;
    std::vector<Color> chipColor;
    std::vector<char> occupied;
    bool prepared{},layer{};
    double projectedMs{},drawnMs{};
    std::vector<int> ends;
#ifndef __EMSCRIPTEN__
    std::unique_ptr<DeterministicPairExecutor> pool;
#endif
    Impl(int w,int h,unsigned workers):width(w),height(h),depth(w*h),shadows(sunSize*sunSize) {
        if(w<=0||h<=0||w>4096||h>4096||!workers||workers>32) throw std::invalid_argument("mill renderer");
#ifndef __EMSCRIPTEN__
        if(workers>1) pool=std::make_unique<DeterministicPairExecutor>(workers);
#else
        workers=1;
#endif
        batches.resize(workers*4);
        gravel.resize(batches.size());
        baseShadows.resize(shadows.size(),-1000.f);
        chipColor.resize(depth.size());
        chipDepth.resize(depth.size());
        occupied.resize((height+chipBand-1)/chipBand);
        (void)palette::atlas();
    }
    // Assignment order affects load balance only. Each band still
    // walks the exact source and material order. Start deep rubble
    // bands first so a dense strip is less likely to stall the join.
    std::vector<std::pair<std::size_t,int>> queue;
    template<class Cost,class F> void costFirst(int n,Cost cost,F f) {
        queue.clear();
        for(int i=0;i<n;++i)queue.emplace_back(cost(i),i);
        std::sort(queue.rbegin(),queue.rend());
        jobs(n,[&](int i){f(queue[i].second);});
    }
    template<class F> void jobs(int n,F f) {
#ifndef __EMSCRIPTEN__
        if(pool) {pool->parallelFor(n,f);return;}
#endif
        for(int i=0;i<n;++i) f(i);
    }

    // Low-contrast distant hills give a stable horizon while orbiting.
    // Compute one angular profile per column on camera changes only.
    void skyline(const View& v) {
        horizon.resize(width);
        if(v.forward.y<-.48) return;
        double angle=std::atan2(-v.forward.x,-v.forward.z);
        double origin=v.cy-v.focal*v.forward.y/v.down.y;
        for(int x=0;x<width;++x) {
            double u=(x-v.cx)/v.focal;
            double a=angle-std::atan(u);
            double scale=v.focal*std::sqrt(1+u*u);
            auto ridge=[&](double phase,double base,double rise) {
                double z=a+phase;
                double h=base+rise*(.45*std::sin(z*9)+.29*std::sin(z*23)+
                         .12*std::sin(z*51)+.07*std::sin(z*83)+.04*std::sin(z*171));
                return float(origin-h*scale);
            };
            horizon[x]={ridge(0,.022,.036),ridge(1.3,.004,.021),ridge(3.1,-.013,.012)};
        }
    }
    void ground(const View& v,int first,int end,Color* pixels) {
        auto& tile=palette::atlas().tile[palette::paving];
        for(int y=first;y<end;++y) {
            int at=y*width;
            Vec3 ray=v.forward*v.focal+v.down*(y-v.cy)-v.right*v.cx;
            double z=-ray.y/v.eye.y;
            std::fill_n(depth.data()+at,width,float(std::max(0.,z/v.focal)));
            double elevation=ray.y/v.focal;
            if(elevation>-.045) {
                auto sky=mix(0xe1e9e7,0x679bce,1-std::exp(-std::max(0.,elevation)*8));
                auto land=mix(0xc8ccca,0xdad8cf,(-elevation-.015)/.03);
                for(int x=0;x<width;++x) {
                    auto h=horizon[x];
                    pixels[at+x]=y>=h.near?land:y>=h.mid?0xc3cccf:y>=h.far?0xcdd8da:sky;
                }
                continue;
            }
            auto haze=std::clamp(std::max((v.focal/z-55)*.008,1+(elevation+.045)*9.),0.,1.);
            auto color=mix(0xd2c3ad,0xdad8cf,haze);
            if(haze>=1.) {
                std::fill_n(pixels+at,width,color);
                continue;
            }
            Vec3 p=(v.eye+ray/z)*42.;
            Vec3 step=v.right*(42./z);
            float u=float(p.x+8192),t=float(p.z+8192);
            float du=float(step.x),dt=float(step.z);
            int amount=int(256*(1.-haze));
            for(int x=0;x<width;++x,u+=du,t+=dt) {
                int texel=tile[(int(u)&255)+((int(t)&255)<<8)];
                int light=256-(((256-texel)*amount)>>8);
                pixels[at+x]=dim(color,light)|(132u<<24);
            }
        }
    }

    void lighting(const View& view,int first,int end,Color* pixels) const {
        auto origin=lit(view.eye);
        auto project=[](Vec3 d){return point({dot(d,east)*sunScale,dot(d,south)*sunScale,dot(d,light)});};
        auto step=project(view.right/view.focal);
        for(int y=first;y<end;++y) {
            int offset=y*width;
            auto p=project(view.down*((y-view.cy)/view.focal)+view.forward-view.right*(view.cx/view.focal));
            int x=0;
#ifdef VOXICS_AVX2
            if(fast) x=shadowRow(0,width,pixels+offset,depth.data()+offset,shadows.data(),sunSize,
                                     origin.x,origin.y,origin.z,p.x,p.y,p.z,step.x,step.y,step.z);
#endif
            for(;x<width;++x) {
                int at=offset+x;
                unsigned power=pixels[at]>>24;
                if(!power) continue;
                float z=1/std::max(depth[at],1.e-20f);
                float u=origin.x+(p.x+x*step.x)*z;
                float v=origin.y+(p.y+x*step.y)*z;
                if(u<0 || v<0 || u>=sunSize-1 || v>=sunSize-1) continue;
                int i=int(u),j=int(v);
                auto row=shadows.data()+i+j*sunSize;
                float d=origin.z+(p.z+x*step.z)*z+.068f;
                float fx=u-i,fy=v-j;
                float cover=((d<row[0])*(1-fx)+(d<row[1])*fx)*(1-fy)
                           +((d<row[sunSize])*(1-fx)+(d<row[sunSize+1])*fx)*fy;
                if(cover>0) {
                    unsigned k=unsigned(power*cover);
                    pixels[at]=dim(pixels[at],256-k*23/25)+(k/16)*0x010203u;
                }
            }
        }
    }

    void contact(int first,int end,Color* pixels) const {
        int r=std::clamp(height/90,4,16);
        for(int y=std::max(first,(r+1)&~1);y<std::min(end,height-r);y+=2) {
            int x=(r+1)&~1;
            int off=y*width;
#ifdef VOXICS_AVX2
            if(fast) x=wide::contact(x,width-r,pixels+off,depth.data()+off,width,r);
#endif
            for(;x<width-r;x+=2) {
                auto z=depth.data()+off+x;
                float center=z[0];
                if(center<.013f) continue;
                float unit=1.f/((center*center)*.25f);
                auto tap=[&](int k){
                    float d=(z[k]-center)*unit;
                    return std::clamp(d,-1.f,1.f)*std::max(0.f,1.f-std::abs(d)*.115f);
                };
                auto pair=[&](int k){return std::max(0.f,tap(k)+tap(-k)-.035f);};
                float a=pair(r)+pair(r*width)+pair(2+2*width)+pair(2-2*width);
                if(a>.08f) {
                    unsigned k=256-unsigned(22*a);
                    for(int j:{0,1,width,width+1}) if(std::abs(z[j]-center)*unit<1.7f)
                        pixels[off+x+j]=dim(pixels[off+x+j],k);
                }
            }
        }
    }

    void smoke(const Frame& f,const View& view,int first,int end,Color* pixels) const {
        for(auto& dust:f.dust) {
            auto pos=view.project(dust.position);
            if(pos.z<=0 || pos.z>view.focal*2) continue;
            double size=dust.size*pos.z;
            int y0=std::max(first,int(pos.y-size)),y1=std::min(end,int(pos.y+size));
            if(y0>=y1) continue;
            int x0=std::max(0,int(pos.x-size)),x1=std::min(width,int(pos.x+size));
            for(int y=y0;y<y1;++y) {
                float dy=float((y-pos.y)/size);
                int x=x0;
#ifdef VOXICS_AVX2
                if(fast) x=scan::smoke(x,x1,depth.data()+width*y,pixels+width*y,
                                          view.focal,pos.z*1.015,pos.x,size,dy,dust.opacity);
#endif
                for(;x<x1;++x) {
                    int i=width*y+x;
                    if(depth[i]*view.focal>pos.z*1.015) continue;
                    float dx=float((x-pos.x)/size);
                    float t=1-dx*dx-dy*dy;
                    if(t<=0) continue;
                    int k=int(dust.opacity*t*t*57);
                    pixels[i]=dim(pixels[i],256-k)+dim(0xddc7ae,k);
                }
            }
        }
    }
    void beginChips(Camera camera,std::size_t count) {
        if(!chipCamera || *chipCamera!=camera) {
            chipCamera=camera;
            chipCoverage.clear();
        }
        chipCoverage.resize(count);
    }
    void projectChips(std::span<const Chip> chips,const View& view,int k) {
        int n=int(gravel.size());
        gravel[k].clear(height);
        for(int i=int(chips.size())*k/n;i<int(chips.size())*(k+1)/n;++i)
            gravel[k].add(view,chips[i],chipCoverage[i],width,height);
    }
    void prepare(std::span<const Chip> chips,Camera camera,const std::function<bool()>& building) {
        prepared=false;
        if(chips.empty()) return;
        auto start=Clock::now();
        View view(camera,width,height);
        beginChips(camera,chips.size());
        jobs(int(gravel.size()),[&](int k){projectChips(chips,view,k);});
        auto projected=Clock::now();
        projectedMs=std::chrono::duration<double,std::milli>(projected-start).count();
        layer=!building || building();
        if(!layer) {
            drawnMs=0;
            prepared=true;
            return;
        }
        // First-wins depth order within the fragments. Leave a tie with
        // the later structural pass to the structure, exactly as if we
        // had drawn every fragment after the complete structural image.
        jobs(int(occupied.size()),[&](int j) {
            occupied[j]=std::any_of(gravel.begin(),gravel.end(),[&](auto& g){return !g.visible[j].empty();});
            if(!occupied[j]) return;
            int first=j*chipBand,last=std::min(height,first+chipBand);
            std::fill_n(chipDepth.data()+first*width,(last-first)*width,-std::numeric_limits<float>::infinity());
            for(auto& g:gravel) g.draw(chipDepth.data(),chipColor.data(),j,last*width);
        });
        drawnMs=std::chrono::duration<double,std::milli>(Clock::now()-projected).count();
        prepared=true;
    }
    Timings draw(const Frame& f,Camera camera,std::span<Color> pixels,
                 const std::function<void()>& beforePaint,const std::function<bool()>& awaitingIndex) {
        if(pixels.size()!=depth.size()) throw std::invalid_argument("mill frame dimensions");
        Timings times{};
        auto start=Clock::now();
        auto elapsed=[&] {
            auto t=Clock::now();
            double dt=std::chrono::duration<double,std::milli>(t-start).count();
            start=t;
            return dt;
        };
        View view(camera,width,height);
        int groups=int(batches.size());
        bool ready=prepared && camera==*chipCamera && chipCoverage.size()==f.chips.size() &&
            std::equal(chipCoverage.begin(),chipCoverage.end(),f.chips.begin(),
                [](const Stamp& stamp,const Chip& chip){return stamp.matches(chip);});
        prepared=false;
        if(!ready) beginChips(camera,f.chips.size());
        else times.early=projectedMs+drawnMs;
        times.prepared=ready;
        times.layer=ready && layer;
        // Keep unlit structural surfaces, never a composited frame.
        // Each changed part invalidates both its old and new bands.
        // Rasterize *all* candidates there, in original frame order,
        // so removing the nearest face can expose any previous layer.
        int n=(height+band-1)/band;
        int ns=(sunSize+band-1)/band;
        bool remember=previous && *previous==camera;
        bool reuse=remember && cached && *cached==camera;
        if(!remember) {
            skyline(view);
            cached.reset();
        } else if(!reuse) {
            baseColor.resize(pixels.size());
            baseDepth.resize(pixels.size());
            planeDepth.resize(height);
            pavement.resize(pixels.size());
            cached=camera;
        }
        previous=camera;
        dirty.assign(n,!reuse);
        cast.assign(ns,false);
        project.clear();
        auto invalidate=[&](const Batch& batch) {
            if(reuse) for(int j=0;j<int(batch.screen.rows.size());++j)
                dirty[j]|=!batch.screen.rows[j].empty();
            for(int j=0;j<int(batch.sun.rows.size());++j) cast[j]|=!batch.sun.rows[j].empty();
        };
        // Only a prefix can join the standing cache without changing
        // depth ties. Sleep is a hint. Recheck the skin and pose before
        // reuse and invalidate both old and new spans on a wake.
        int split=0;
        while(split<int(f.parts.size()) && (!f.parts[split].id || f.parts[split].sleeping)) ++split;
        // A tile that becomes empty disappears from the frame. Match a
        // monotone subsequence of the old list so a deletion needn't
        // evict all later tiles. Replacements still invalidate both sets
        // of bands below. Never reuse two tiles in a different tie order.
        if(split<int(fixed.size())) {
            int old=0;
            for(int i=0;i<split;++i,++old) {
                int last=int(fixed.size())-(split-i);
                if(old<last) {
                    int j=old;
                    while(j<=last && fixed[j].skin!=f.parts[i].skin) ++j;
                    if(j<=last) while(old<j) invalidate(fixed[old++].geometry);
                }
                if(old!=i) std::swap(fixed[i],fixed[old]);
            }
            while(old<int(fixed.size())) invalidate(fixed[old++].geometry);
        }
        fixed.resize(split);
        for(int i=0;i<split;++i) {
            auto& t=fixed[i];
            const auto& instance=f.parts[i];
            t.update=!t.matches(instance);
            if(t.update) {
                invalidate(t.geometry);
                t.skin=instance.skin;
                t.pose=instance.pose;
            }
            if(t.update || !reuse) project.push_back(i);
        }
        ends.clear();
        int count=0;
        for(int i=split;i<int(f.parts.size());++i) {
            count+=int(f.parts[i].skin->panels.size());
            ends.push_back(count);
        }
        jobs(groups+int(project.size()),[&](int k) {
            if(k>=groups) {
                int i=project[k-groups];
                auto& t=fixed[i];
                t.geometry.screen.clear(width,height);
                if(t.update) t.geometry.sun.clear(sunSize,sunSize);
                structure(t.geometry,view,f.parts[i],t.skin->panels,t.update);
                return;
            }
            auto& b=batches[k];
            b.screen.clear(width,height);
            b.sun.clear(sunSize,sunSize);
            // Split the ordered panel stream even inside one large
            // release. Each batch is still drawn in original face order.
            int lo=k*count/groups,hi=(k+1)*count/groups;
            auto it=std::upper_bound(ends.begin(),ends.end(),lo);
            for(;lo<hi;++it) {
                int start=it==ends.begin()?0:it[-1];
                int next=std::min(hi,*it);
                if(lo<next) {
                    auto& p=f.parts[split+(it-ends.begin())];
                    structure(b,view,p,std::span(p.skin->panels).subspan(lo-start,next-lo));
                }
                lo=next;
            }
            if(!ready) projectChips(f.chips,view,k);
        });
        visibleFixed=castingFixed=0;
        for(auto& t:fixed) {
            if(t.update) invalidate(t.geometry);
            visibleFixed+=int(t.geometry.screen.polygons.size());
            castingFixed+=int(t.geometry.sun.polygons.size());
        }
        times.faces=visibleFixed;
        times.casters=castingFixed;
        for(auto& b:batches) {
            times.faces+=int(b.screen.polygons.size());
            times.casters+=int(b.sun.polygons.size());
        }
        for(auto& g:gravel) {times.faces+=g.pieces;times.casters+=int(g.spots.size());}
        times.project=elapsed()+(ready?projectedMs:0);
        completed.resize(n);
        std::array<Clock::time_point,(sunSize+band-1)/band> shadowDone;
        auto occludeCost=[&](int j) {
            std::size_t size=0;
            for(auto& b:batches) size+=b.sun.rows[j].size();
            if(cast[j]) for(auto& t:fixed) size+=t.geometry.sun.rows[j].size();
            for(auto& g:gravel)size+=g.occluders[j].size();
            return size;
        };
        auto occlude=[&](int j) {
            int first=j*band,end=std::min(sunSize,first+band);
            if(cast[j]) {
                std::fill(baseShadows.begin()+first*sunSize,baseShadows.begin()+end*sunSize,-1000.f);
                for(auto& t:fixed) raster<true>(t.geometry.sun,j,baseShadows.data(),nullptr);
            }
            std::copy_n(baseShadows.data()+first*sunSize,(end-first)*sunSize,shadows.data()+first*sunSize);
            for(auto& b:batches) raster<true>(b.sun,j,shadows.data(),nullptr);
            for(auto& g:gravel) g.shadow(shadows.data(),first,end);
            shadowDone[j]=Clock::now();
        };
        auto paintGravel=[&](int j) {
            int first=j*chipBand,last=std::min(height,first+chipBand);
            if(times.layer) {
                if(!occupied[j]) return;
                int i=first*width;
#ifdef VOXICS_AVX2
                if(fast) i=scan::compose(i,last*width,depth.data(),pixels.data(),chipDepth.data(),chipColor.data());
#endif
                for(;i<last*width;++i)
                    if(depth[i]<chipDepth[i]) {
                        depth[i]=chipDepth[i];
                        pixels[i]=chipColor[i];
                    }
            } else for(auto& g:gravel) g.draw(depth.data(),pixels.data(),j,last*width);
        };
        auto paintCost=[&](int j) {
            std::size_t size=0;
            if(dirty[j])for(auto& t:fixed)size+=t.geometry.screen.rows[j].size();
            for(auto& b:batches) size+=b.screen.rows[j].size();
            // A projected quad covers several rows. A fragment run
            // is already a single scanline.
            size*=5;
            if(!times.layer)for(auto& g:gravel)
                for(int c=j*band/chipBand;c*chipBand<std::min(height,(j+1)*band);++c)
                    size+=g.visible[c].size();
            return size;
        };
        auto paint=[&](int j) {
            int first=j*band,last=std::min(height,first+band);
            int offset=first*width,area=(last-first)*width;
            if(!dirty[j]) {
                std::copy_n(baseColor.data()+offset,area,pixels.data()+offset);
                std::copy_n(baseDepth.data()+offset,area,depth.data()+offset);
            } else {
                if(reuse) {
                    std::copy_n(pavement.data()+offset,area,pixels.data()+offset);
                    for(int y=first;y<last;++y) std::fill_n(depth.data()+y*width,width,planeDepth[y]);
                } else {
                    ground(view,first,last,pixels.data());
                    if(remember) {
                        std::copy_n(pixels.data()+offset,area,pavement.data()+offset);
                        for(int y=first;y<last;++y) planeDepth[y]=depth[y*width];
                    }
                }
                for(auto& t:fixed) raster<false>(t.geometry.screen,j,depth.data(),pixels.data());
                if(remember) {
                    std::copy_n(pixels.data()+offset,area,baseColor.data()+offset);
                    std::copy_n(depth.data()+offset,area,baseDepth.data()+offset);
                }
            }
            for(auto& b:batches) raster<false>(b.screen,j,depth.data(),pixels.data());
            if(!f.chips.empty())
                for(int c=first/chipBand;c*chipBand<last;++c) paintGravel(c);
        };
        bool shadowsReady=false;
        if(beforePaint) {
            try {
                // Projection can finish before collision construction. Use
                // that interval only for the private light-space image.
                if(awaitingIndex && awaitingIndex()) {
                    costFirst(ns,occludeCost,occlude);
                    times.shadow=elapsed();
                    shadowsReady=true;
                }
                beforePaint();
            }
            catch(...) {
                // The draft may have replaced cached shadow bands. Drop
                // them even when the next visible list is empty.
                fixed.clear();
                std::fill(baseShadows.begin(),baseShadows.end(),-1000.f);
                previous.reset();
                cached.reset();
                throw;
            }
            times.wait=elapsed();
        }
        // A shadow band and a screen band write disjoint buffers.
        // Let idle workers help the other pass. Neither reads the
        // other's output until the barrier before lighting.
        if(shadowsReady) costFirst(n,paintCost,paint);
        else costFirst(n+ns,[&](int j) {
            return j<ns?occludeCost(j)*8:paintCost(j-ns);
        },[&](int j) {
            if(j<ns) occlude(j);
            else paint(j-ns);
        });

        // Wall times are deltas between the last bands to finish each
        // stage. An earlier band's work may overlap the preceding stage.
        auto milestone=[&](const auto& bands) {
            auto t=*std::max_element(bands.begin(),bands.end());
            double dt=std::chrono::duration<double,std::milli>(t-start).count();
            start=t;
            return dt;
        };
        if(!shadowsReady) times.shadow=milestone(shadowDone);
        times.paint=elapsed()+(ready?drawnMs:0);
        static_assert(band%2==0); // contact writes whole 2 x 2 quads
        jobs(n,[&](int j) {
            int lo=j*band,hi=std::min(height,(j+1)*band);
            lighting(view,lo,hi,pixels.data());
            contact(lo,hi,pixels.data());
            completed[j]=Clock::now();
            smoke(f,view,lo,hi,pixels.data());
        });
        times.light=milestone(completed);
        times.dust=elapsed();
        return times;
    }
};

Renderer::Renderer(int w,int h,unsigned workers):renderer_(std::make_unique<Impl>(w,h,workers)) {}
Renderer::~Renderer()=default;
void Renderer::prepare(std::span<const Chip> chips,Camera camera,const std::function<bool()>& building) {
    renderer_->prepare(chips,camera,building);
}
Timings Renderer::draw(const Frame& frame,Camera camera,std::span<Color> pixels,
                       const std::function<void()>& beforePaint,const std::function<bool()>& awaitingIndex) {
    return renderer_->draw(frame,camera,pixels,beforePaint,awaitingIndex);
}
} // namespace voxics::millgame
