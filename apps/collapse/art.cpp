#include "art.hpp"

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
    struct Override {
        Mesh faces;
        bool replace{},replaceInfill{};
    };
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
                }
            }
        }
    }
    if(!result.triangles) throw std::runtime_error("No faces in objects named Y04_<piece ID>");
    Scenery next(kit);
    for(size_t i=0;i<edits.size();++i) {
        auto& slot=edits[i];
        if(slot.faces.empty()) continue;
        ++result.parts;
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
