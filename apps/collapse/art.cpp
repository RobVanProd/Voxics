#include "art.hpp"
#include "materials.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace voxics::game {
namespace {
struct Vertex {
    Vec3 p;
    Vec3 color;
    bool tinted{};
};
struct Material {
    Finish finish;
    Color color;
};

// The OBJ is self-contained. Recognize the Yard finish names and optional
// per-vertex sRGB values. Never fetch material files referenced by the OBJ.
Material material(std::string name) {
    for(auto& c:name) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    auto contains=[&](const char* s){return name.find(s)!=std::string::npos;};
    using enum Finish;
    if(contains("joint") || contains("hazard")) return {Hazard,0xffae39};
    if(contains("glass")) return {Pane,0x466676};
    if(contains("vent") || contains("louver")) return {Louvers,0x395562};
    if(contains("concrete") || contains("stone")) return {Stone,0xd5cbbd};
    if(contains("deck")) return {Block,0xb4a991};
    if(contains("siding")) return {Ribbed,0x457c82};
    if(contains("aggregate")) return {Broken,0xa59b86};
    if(contains("cladding") || contains("metal")) return {Metal,0x647782};
    return {Solid,0xc1c8cc};
}

Color shade(Vec3 rgb) {
    auto ch=[](double n) {return unsigned(std::clamp(n,0.,1.)*255.+.5);};
    return (ch(rgb.x)<<16)|(ch(rgb.y)<<8)|ch(rgb.z);
}
bool finiteVertex(Vec3 x) {
    return std::isfinite(x.x) && std::isfinite(x.y) && std::isfinite(x.z);
}

// The two fracture pieces in this kit are each a full-width run and a
// narrower lip. Clip the art only across the seam, so a decorative
// overhang outside the proxy still belongs to a fragment. A deck divides
// without losing volume. A pier also loses its crushed middle band.
struct Override {
    Mesh faces;
    bool replace{},replaceInfill{};
};

struct Corner {
    Vec3 p;
    UV uv;
};

struct Polygon {
    // A triangle clipped by two half-spaces has at most five vertices.
    std::array<Corner,5> points;
    int n{};
    void add(Corner v) {points.at(n++)=v;}
    Polygon clip(int axis,double boundary,int sign,bool keep_coplanar) const {
        Polygon out;
        if(!n) return out;
        auto distance=[&](Corner& v) {
            // Collapse round-off from Blender's float32 storage at a seam.
            if(std::abs(v.p[axis]-boundary)<1e-6) v.p[axis]=boundary;
            return sign*(v.p[axis]-boundary);
        };
        Corner p=points[n-1];
        double a=distance(p);
        bool on_plane=true;
        for(int i=0;i<n;++i) {
            Corner q=points[i];
            double b=distance(q);
            if(b!=0) on_plane=false;
            if((a<0 && b>0) || (a>0 && b<0)) {
                double t=a/(a-b);
                Vec3 pos=p.p+(q.p-p.p)*t;
                pos[axis]=boundary;
                out.add({pos,{float(p.uv.u+(q.uv.u-p.uv.u)*t),float(p.uv.v+(q.uv.v-p.uv.v)*t)}});
            }
            if(b<=0) out.add(q);
            p=q;
            a=b;
        }
        if(on_plane && !keep_coplanar) out.n=0;
        return out;
    }
};

struct Seam {
    int axis,across,sign;
    double kink,left,right;
    explicit Seam(const Part& part) {
        if(part.solids.size()!=2 || (part.kind!=Kind::Pier && part.kind!=Kind::Slab))
            throw std::runtime_error("Unsupported fracture shape");
        const auto& body=part.solids[0];
        const auto& lip=part.solids[1];
        auto grid=[](double x){return std::round(x/cell)*cell;};
        axis=part.kind==Kind::Pier?1:2;
        across=3-axis;
        sign=lip.center[axis]>body.center[axis]?1:-1;
        kink=grid(part.rest.x+lip.center.x+sign*lip.half.x);
        auto end=[&](const Cuboid& box) {
            return grid(part.rest[axis]+box.center[axis]+sign*box.half[axis]);
        };
        left=sign>0?end(lip):end(body);
        right=sign>0?end(body):end(lip);
    }

    // The core exposed by a broken skin is the physical run footprint.
    // Artists may instead supply either child's mesh to author the cap.
    void caps(Mesh& mesh,const Part& child) const {
        const auto& box=child.solids[0];
        Vec3 center=child.rest+box.center;
        Vec3 breadth{};
        breadth[across]=box.half[across];
        auto quad=[&](Vec3 c,Vec3 u,int axis) {
            if(cross(u,breadth)[axis]*sign<0) u=-u;
            mesh.push_back({c,u,breadth,0xad9980,Finish::Broken,false,true});
        };
        for(int side:{-1,1}) {
            auto p=center;
            double outer=center.x+side*box.half.x;
            p.x=(outer+kink)*.5;
            p[axis]=side<0?left:right;
            quad(p,X*(.5*std::abs(outer-kink)),axis);
        }
        center.x=kink;
        center[axis]=.5*(left+right);
        Vec3 width{};
        width[axis]=.5*std::abs(left-right);
        quad(center,width,0);
    }
};

void inherit(Override& dest,const Override& source,const Part& child,size_t& generated) {
    if(source.faces.empty() || (dest.replace && dest.replaceInfill)) return;
    Seam seam(child);
    bool solid=false,infill=false;
    for(const Face& f:source.faces) {
        if(f.fragile?dest.replaceInfill:dest.replace) continue;
        std::array<UV,3> uv=f.uv;
        if(!f.textured) {
            auto [u,v]=materials::uvScale(f);
            uv={UV{},UV{float(u),0},UV{0,float(v)}};
        }
        Polygon tri;
        tri.add({f.center-f.u-f.v,uv[0]});
        tri.add({f.center+f.u-f.v,uv[1]});
        tri.add({f.center-f.u+f.v,uv[2]});
        for(int side:{1,-1}) {
            auto half=tri.clip(0,seam.kink,side,side>0);
            auto clipped=half.clip(seam.axis,side>0?seam.left:seam.right,seam.sign,
                                   seam.sign>0 || child.kind==Kind::Pier);
            for(int i=2;i<clipped.n;++i) {
                const auto& a=clipped.points[0];
                const auto& b=clipped.points[i-1];
                const auto& c=clipped.points[i];
                Vec3 u=(b.p-a.p)*.5,v=(c.p-a.p)*.5;
                if(lengthSquared(cross(u,v))<1e-20) continue;
                if(++generated>131072) throw std::runtime_error("Too many triangles after fracture clipping");
                dest.faces.push_back({a.p+u+v,u,v,f.color,f.finish,f.fragile,f.casts,-1,true,true,
                                      {a.uv,b.uv,c.uv}});
                (f.fragile?infill:solid)=true;
            }
        }
    }
    if(solid && source.replace) {
        dest.replace=true;
        seam.caps(dest.faces,child);
    }
    if(infill && source.replaceInfill) dest.replaceInfill=true;
}
} // namespace

ArtResult loadArt(Scenery& scene,const Building& kit,std::string_view source) {
    if(source.empty() || source.size()>artBytes)
        throw std::runtime_error("Choose a nonempty OBJ up to 16 MiB");
    std::istringstream obj{std::string(source)};
    std::istringstream fields;
    fields.imbue(std::locale::classic());
    std::string line,tag;
    std::vector<Vertex> vertices;
    std::vector<UV> uv;
    std::vector<Override> edits(kit.pieces.size());
    int id=-1;
    size_t lineNo=0;
    bool fragile=false,detail=false;
    ArtResult result;
    auto bad=[&](const char* message) {
        throw std::runtime_error("OBJ line "+std::to_string(lineNo)+". "+message);
    };
    auto indexOf=[&](std::string_view ref,size_t size) {
        const char* end=ref.data()+ref.size();
        int index=0;
        auto [after,err]=std::from_chars(ref.data(),end,index);
        if(err!=std::errc{} || after!=end || !index) bad("Invalid face index");
        int actual=index>0?index-1:int(size)+index;
        if(actual<0 || size_t(actual)>=size) bad("Face index out of range");
        return actual;
    };
    Material mat=material("");
    while(std::getline(obj,line)) {
        ++lineNo;
        if(auto pos=line.find('#');pos!=std::string::npos) line.resize(pos);
        fields.clear();
        fields.str(line);
        if(!(fields>>tag)) continue;
        if(tag=="v") {
            Vertex v{};
            if(!(fields>>v.p.x>>v.p.y>>v.p.z) || !finiteVertex(v.p) ||
               std::max({std::abs(v.p.x),std::abs(v.p.y),std::abs(v.p.z)})>128.)
                bad("Use assembled positions in meters within the yard");
            v.tinted=bool(fields>>v.color.x>>v.color.y>>v.color.z);
            if(v.tinted && !finiteVertex(v.color)) bad("Invalid vertex color");
            if(vertices.size()>=200000) bad("Use at most 200000 vertices per file");
            vertices.push_back(v);
        } else if(tag=="vt") {
            float u=0,v=0;
            if(!(fields>>u>>v) || !(std::abs(u)<=256 && std::abs(v)<=256))
                bad("Expected finite UVs within 256 tiles");
            if(uv.size()>=200000) bad("Use at most 200000 texture coordinates");
            uv.push_back({u,1.f-v});
        } else if(tag=="o" || tag=="g") {
            std::string name;
            fields>>name;
            if(!name.starts_with("Y04_")) {
                if(tag=="o") id=-1;
                continue;
            }
            const char* end=name.data()+name.size();
            auto [after,err]=std::from_chars(name.data()+4,end,id);
            if(err!=std::errc{} || (after!=end && *after!='_' && *after!='.') ||
               id<0 || size_t(id)>=kit.pieces.size()) bad("Unknown Yard piece number");
            fragile=name.find("_Infill")!=std::string::npos;
            detail=name.find("_Detail")!=std::string::npos;
        } else if(tag=="usemtl") {
            std::string name;
            std::getline(fields,name);
            mat=material(name);
        } else if(tag=="f" && id>=0) {
            std::array<int,4> indices,tex;
            size_t n=0;
            for(std::string ref;fields>>ref;) {
                if(n==indices.size()) bad("Triangulate polygons with more than four sides");
                std::string_view spec(ref);
                auto slash=spec.find('/');
                indices[n]=indexOf(spec.substr(0,slash),vertices.size());
                tex[n]=-1;
                if(slash!=spec.npos) {
                    spec.remove_prefix(slash+1);
                    auto coord=spec.substr(0,spec.find('/'));
                    if(!coord.empty()) tex[n]=indexOf(coord,uv.size());
                }
                if(n && (tex[n]<0)!=(tex[0]<0)) bad("Incomplete face UVs");
                ++n;
            }
            if(n<3) bad("Expected a triangle or convex quad");
            auto& slot=edits[id];
            const auto& piece=kit.pieces[id];
            for(size_t i=2;i<n;++i) {
                const auto& a=vertices[indices[0]];
                const auto& b=vertices[indices[i-1]];
                const auto& c=vertices[indices[i]];
                Vec3 u=(b.p-a.p)*.5,v=(c.p-a.p)*.5;
                if(lengthSquared(cross(u,v))<1.e-20) continue;
                Color color=a.tinted && b.tinted && c.tinted?
                            shade((a.color+b.color+c.color)/3.):mat.color;
                int joint=mat.finish==Finish::Hazard && piece.kind==Kind::Front?
                          kit.cells[piece.node].pier:-1;
                if(!detail) (fragile?slot.replaceInfill:slot.replace)=true;
                if(++result.triangles>65536) bad("Use at most 65536 triangles per file");
                slot.faces.push_back({a.p+u+v,u,v,color,mat.finish,fragile,!fragile,joint,true});
                if(tex[0]>=0) {
                    Face& f=slot.faces.back();
                    f.textured=true;
                    f.uv={uv[tex[0]],uv[tex[i-1]],uv[tex[i]]};
                } else if(n==4) {
                    // Preserve one chart across the diagonal of an OBJ
                    // quad even when the artist omitted texture indices.
                    Face& f=slot.faces.back();
                    auto chart=f;
                    chart.u=(vertices[indices[1]].p-a.p)*.5;
                    chart.v=(vertices[indices[3]].p-a.p)*.5;
                    auto [w,h]=materials::uvScale(chart);
                    const UV high{float(w),float(h)};
                    f.textured=true;
                    f.uv={UV{},i==2?UV{float(w),0}:high,i==2?high:UV{0,float(h)}};
                }
            }
        }
    }
    if(!result.triangles) throw std::runtime_error("No faces in objects named Y04_<piece ID>");
    // Import once, including the dormant fracture library. An explicit
    // child takes precedence. Counts describe the artist's input file.
    size_t generated=0;
    for(size_t i=0;i<edits.size();++i) {
        const auto& part=kit.pieces[i];
        if(!edits[i].faces.empty()) ++result.parts;
        if(part.parent>=0) inherit(edits[i],edits[part.parent],part,generated);
    }
    Scenery next(kit);
    for(size_t i=0;i<edits.size();++i) {
        auto& slot=edits[i];
        if(slot.faces.empty()) continue;
        auto& mesh=next.skins[i];
        std::erase_if(mesh,[&](const Face& f){return f.fragile?slot.replaceInfill:slot.replace;});
        mesh.insert(mesh.end(),slot.faces.begin(),slot.faces.end());
    }
    scene.skins.swap(next.skins);
    return result;
}

#ifndef __EMSCRIPTEN__
ArtResult loadArtFile(Scenery& scene,const Building& kit,const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if(!in) throw std::runtime_error("Cannot open the OBJ file");
    auto n=in.tellg();
    if(n<=0 || n>std::streamoff(artBytes)) throw std::runtime_error("Choose a nonempty OBJ up to 16 MiB");
    std::string source(size_t(n),'\0');
    in.seekg(0);
    if(!in.read(source.data(),n)) throw std::runtime_error("Could not read the OBJ file");
    return loadArt(scene,kit,source);
}
#endif
} // namespace voxics::game
