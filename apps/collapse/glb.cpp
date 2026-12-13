#include "glb.hpp"
#include "materials.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace voxics::game {
Recording::Recording(const Snapshot& initial):start_(initial.tick),tracks_(initial.poses.size()) {
    add(initial);
}
void Recording::add(const Snapshot& frame) {
    if(frame.tick<start_+end_ || frame.poses.size()!=tracks_.size())
        throw std::logic_error("a recording must start at reset");
    if(frame.tick-start_>limit) { truncated_=true;return; }
    end_=std::uint32_t(frame.tick-start_);
    for(const auto& p:frame.poses) {
        auto& track=tracks_.at(p.id);
        auto [v,q]=p.grid;
        Key k{end_,{float(v.x),float(v.y),float(v.z)},
              {float(q.x),float(q.y),float(q.z),float(q.w)},
              p.visible(),!frame.effects.broken(p.id)};
        if(!track.empty()) {
            const auto& last=track.back();
            if(last.tick==k.tick) continue;
            // Stay on the same quaternion hemisphere between adjacent keys.
            double product=0;
            for(int i=0;i<4;++i) product+=k.rotation[i]*last.rotation[i];
            if(product<0) for(float& x:k.rotation) x=-x;
            if(last.visible==k.visible && (!k.visible ||
               (last.glass==k.glass && last.position==k.position && last.rotation==k.rotation))) continue;
            if(end_>last.tick+1) {
                auto hold=last;
                hold.tick=end_-1;
                track.push_back(hold);
            }
        }
        track.push_back(k);
    }
}

namespace {
using namespace materials;
using std::string;
using std::vector;
using Key=Recording::Key;
using Table=vector<string>;

// glTF 2.0 binary buffers are little endian. PNG uses big endian chunk
// lengths and checksums. Avoid struct padding and host endianness.
void le(Bytes& out,std::uint32_t n) {
    for(int k=0;k<4;++k) out.push_back(std::uint8_t(n>>(k*8)));
}
void be(Bytes& out,std::uint32_t n) {
    for(int k=3;k>=0;--k) out.push_back(std::uint8_t(n>>(k*8)));
}
void number(Bytes& out,float value) { le(out,std::bit_cast<std::uint32_t>(value)); }
void pad(Bytes& out) { while(out.size()%4) out.push_back(0); }
void chunk(Bytes& out,const char* name,const Bytes& data) {
    be(out,std::uint32_t(data.size()));
    auto start=out.size();
    out.insert(out.end(),name,name+4);
    out.insert(out.end(),data.begin(),data.end());
    std::uint32_t crc=0xffffffff;
    for(size_t i=start;i<out.size();++i) {
        crc^=out[i];
        for(int k=0;k<8;++k) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    be(out,~crc);
}
Bytes tilePng(const Textures::Tile& t) {
    // One uncompressed DEFLATE block containing a 128x128 grayscale PNG.
    // Box-filter the same material samples used in the live renderer.
    constexpr int n=tile/2,count=n*(n+1);
    Bytes png{137,80,78,71,13,10,26,10},header;
    be(header,n);be(header,n);
    header.insert(header.end(),{8,0,0,0,0});
    chunk(png,"IHDR",header);
    Bytes z{0x78,1,1,std::uint8_t(count),std::uint8_t(count>>8),
            std::uint8_t(65535-count),std::uint8_t((65535-count)>>8)};
    std::uint32_t a=1,b=0;
    auto emit=[&](int value){
        z.push_back(std::uint8_t(value));
        a=(a+value)%65521;
        b=(b+a)%65521;
    };
    for(int y=0;y<n;++y) {
        emit(0);
        for(int x=0;x<n;++x) {
            int i=2*(tile*y+x);
            emit((t[i]+t[i+1]+t[i+tile]+t[i+tile+1]+2)/4);
        }
    }
    be(z,b*65536+a);
    chunk(png,"IDAT",z);chunk(png,"IEND",{});
    return png;
}

template<class... T> string join(T... data) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(10);
    (out<<...<<data);
    return out.str();
}
template<class Container> string list(const Container& c) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(10)<<'[';
    bool first=true;
    for(const auto& value:c) {
        if(!first) out<<',';
        out<<value;
        first=false;
    }
    out<<']';
    return out.str();
}
string vec(Vec3 p) {return list(std::array{p.x,p.y,p.z});}
int append(Table& t,string s) {
    t.push_back(std::move(s));
    return int(t.size())-1;
}
std::uint8_t linear(unsigned byte) {
    double v=double(byte&255)/255;
    return std::uint8_t(std::lround(255*(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4))));
}
const char* scale(bool visible) {return visible?"[1,1,1]":"[0,0,0]";}

struct Document {
    Bytes bin;
    Table views,accessors,meshes,materialsList,images,textures,objects,samplers,channels;
    vector<int> roots;
    std::array<int,11> ids{};
    std::unique_ptr<Textures> maps=std::make_unique<Textures>();
    Document(){ ids.fill(-1); }
    int view(size_t offset,int stride=0) {
        return append(views,join(R"({"buffer":0,"byteOffset":)",offset,
            R"(,"byteLength":)",bin.size()-offset,
            stride?join(R"(,"byteStride":)",stride,R"(,"target":34962)"):"","}"));
    }
    int accessor(int buffer,const char* type,size_t count,int offset=0,string extra={},bool bytes=false) {
        return append(accessors,join(R"({"bufferView":)",buffer,R"(,"byteOffset":)",offset,
            R"(,"count":)",count,R"(,"type":")",type,'"',
            bytes?R"(,"componentType":5121,"normalized":true)":R"(,"componentType":5126)",extra,"}"));
    }

    int material(int k) {
        if(ids[k]>=0) return ids[k];
        constexpr const char* names[]={"Paint","Concrete","Cladding","Glass","Vent","Joint",
                                      "Line","Deck","Siding","Paving","Aggregate"};
        auto png=tilePng(maps->light[k]);
        pad(bin);
        size_t offset=bin.size();
        bin.insert(bin.end(),png.begin(),png.end());
        int img=append(images,join(R"({"mimeType":"image/png","bufferView":)",view(offset),"}"));
        int texture=append(textures,join(R"({"source":)",img,"}"));
        bool glass=Finish(k)==Finish::Pane;
        return ids[k]=append(materialsList,join(R"({"name":"Yard / )",names[k],
            R"(","pbrMetallicRoughness":{"baseColorTexture":{"index":)",texture,
            R"(},"metallicFactor":)",glass?.40:Finish(k)==Finish::Metal?.22:0.,
            R"(,"roughnessFactor":)",glass?.18:Finish(k)==Finish::Metal?.52:.87,
            "}",glass?R"(,"doubleSided":true)":"","}"));
    }
    int mesh(const Mesh& faces,Vec3 origin,const string& name,bool glass) {
        Table primitives;
        for(int k=0;k<int(ids.size());++k) {
            pad(bin);
            size_t offset=bin.size();
            Aabb box;
            for(auto& f:faces) if(int(f.finish)==k && f.fragile==glass) {
                Vec3 n=normalized(cross(f.u,f.v));
                auto [u,v]=uvScale(f);
                constexpr int corners[]{0,1,3,0,3,2};
                for(int i=0;i<(f.triangle?3:6);++i) {
                    int corner=f.triangle?i:corners[i];
                    int x=corner&1,y=corner>>1;
                    Vec3 p=(f.center-origin)+f.u*(2*x-1)+f.v*(2*y-1);
                    box.include({float(p.x),float(p.y),float(p.z)});
                    for(int j=0;j<3;++j) number(bin,float(p[j]));
                    for(int j=0;j<3;++j) number(bin,float(n[j]));
                    number(bin,f.textured?f.uv[i].u:float(x*u));
                    number(bin,f.textured?f.uv[i].v:float(y*v));
                    bin.push_back(linear(f.color>>16));
                    bin.push_back(linear(f.color>>8));
                    bin.push_back(linear(f.color));
                    bin.push_back(255);
                }
            }
            if(bin.size()==offset) continue;
            int buffer=view(offset,36);
            size_t count=(bin.size()-offset)/36;
            int position=accessor(buffer,"VEC3",count,0,join(R"(,"min":)",vec(box.min),R"(,"max":)",vec(box.max)));
            int normal=accessor(buffer,"VEC3",count,12);
            int uv=accessor(buffer,"VEC2",count,24);
            int color=accessor(buffer,"VEC4",count,32,{},true);
            primitives.push_back(join(R"({"attributes":{"POSITION":)",position,R"(,"NORMAL":)",normal,
                R"(,"TEXCOORD_0":)",uv,R"(,"COLOR_0":)",color,R"(},"material":)",material(k),"}"));
        }
        if(primitives.empty()) return -1;
        return append(meshes,join(R"({"name":")",name,R"(","primitives":)",list(primitives),"}"));
    }

    int time(const vector<Key>& keys) {
        pad(bin);
        size_t start=bin.size();
        for(auto& k:keys) number(bin,float(k.tick*dt));
        return accessor(view(start),"SCALAR",keys.size(),0,
                        join(R"(,"min":[)",float(keys.front().tick*dt),R"(],"max":[)",float(keys.back().tick*dt),"]"));
    }
    void channel(int id,const char* property,int input,int output,bool step) {
        int sampler=append(samplers,join(R"({"input":)",input,R"(,"output":)",output,
                                          R"(,"interpolation":")",step?"STEP":"LINEAR",R"("})"));
        channels.push_back(join(R"({"sampler":)",sampler,R"(,"target":{"node":)",id,
                                R"(,"path":")",property,R"("}})"));
    }
    void animate(int node,int glass,vector<Key> keys,std::uint32_t end) {
        if(keys.size()<2) return;
        if(keys.back().tick<end) {
            auto hold=keys.back();
            hold.tick=end;
            keys.push_back(hold);
        }
        auto changed=[&](auto field){
            return std::any_of(keys.begin()+1,keys.end(),[&](const Key& k){
                return k.*field!=keys.front().*field;
            });
        };
        int input=-1;
        auto times=[&](){
            if(input<0) input=time(keys);
            return input;
        };
        auto motion=[&](auto field,const char* property,const char* type){
            if(!changed(field)) return;
            int in=times();
            size_t first=bin.size();
            for(auto& k:keys) for(float x:k.*field) number(bin,x);
            channel(node,property,in,accessor(view(first),type,keys.size()),false);
        };
        motion(&Key::position,"translation","VEC3");
        motion(&Key::rotation,"rotation","VEC4");
        auto visibility=[&](int id,auto field){
            if(id<0 || !changed(field)) return;
            // Use exact STEP transitions on the parent and child nodes.
            // Never interpolate between two different collision pieces.
            vector<Key> changes{keys.front()};
            for(const auto& k:keys) if(k.*field!=changes.back().*field) changes.push_back(k);
            if(changes.back().tick!=end) changes.push_back(keys.back());
            int in=time(changes);
            size_t first=bin.size();
            for(auto& k:changes) for(int j=0;j<3;++j) number(bin,k.*field?1.f:0.f);
            channel(id,"scale",in,accessor(view(first),"VEC3",changes.size()),true);
        };
        visibility(node,&Key::visible);
        visibility(glass,&Key::glass);
    }

    void part(const Building& kit,const Scenery& scene,const Recording& clip,int id) {
        constexpr const char* names[]={"Pier","Deck","Facade","Side","Trim","RoofUnit"};
        auto& p=kit.pieces[id];
        const auto& keys=clip.track(id);
        if(std::none_of(keys.begin(),keys.end(),[](auto& k){return k.visible;})) return;
        const auto& first=keys.front();
        Vec3 origin=metric(p.origin);
        string name=join("Y04_",id,"_",names[int(p.kind)],"_L",levelOf(p.node)+1);
        int primary=mesh(scene.skins[id],origin,name,false);
        int glass=-1;
        if(std::any_of(keys.begin(),keys.end(),[](auto& k){return k.glass && k.visible;})) {
            int secondary=mesh(scene.skins[id],origin,name+"_Infill",true);
            if(secondary>=0) glass=append(objects,join(R"({"name":")",name,R"(_Infill","mesh":)",secondary,
              R"(,"scale":)",scale(first.glass),R"(,"extras":{"owner":)",id,R"(,"role":"infill"}})"));
        }
        int node=append(objects,join(R"({"name":")",name,R"(","mesh":)",primary,
            R"(,"translation":)",list(first.position),R"(,"rotation":)",list(first.rotation),
            R"(,"scale":)",scale(first.visible),glass>=0?join(R"(,"children":[)",glass,"]"):"",
            R"(,"extras":{"piece":)",id,R"(,"parentPiece":)",p.parent,R"(,"childPieces":)",list(p.children),
            R"(,"floor":)",levelOf(p.node)+1,R"(,"bay":)",p.node,R"(,"kind":")",names[int(p.kind)],
            R"(","gridOrigin":)",vec(origin),R"(,"localCOM":)",vec(p.mass.center),
            R"(,"voxels":)",p.map.solidVoxelCount(),R"(,"cellSize":)",cell,"}}"));
        roots.push_back(node);
        animate(node,glass,keys,clip.duration());
    }
    Bytes file() {
        pad(bin);
        string animation;
        if(!channels.empty()) animation=join(R"(,"animations":[{"name":"Yard 04","samplers":)",list(samplers),
                                                R"(,"channels":)",list(channels),"}]");
        string json=join(R"({"asset":{"version":"2.0","generator":"Voxics Yard 04","extras":{"tickRate":60}},)",
            R"("scene":0,"scenes":[{"name":"Yard 04","nodes":)",list(roots),R"(}],"nodes":)",list(objects),
            R"(,"meshes":)",list(meshes),R"(,"images":)",list(images),R"(,"textures":)",list(textures),
            R"(,"materials":)",list(materialsList),R"(,"accessors":)",list(accessors),
            R"(,"bufferViews":)",list(views),R"(,"buffers":[{"byteLength":)",bin.size(),"}]",animation,"}");
        while(json.size()%4) json+=' ';
        Bytes out;
        out.reserve(json.size()+bin.size()+28);
        le(out,0x46546c67);le(out,2);le(out,std::uint32_t(json.size()+bin.size()+28));
        le(out,std::uint32_t(json.size()));le(out,0x4e4f534a);
        out.insert(out.end(),json.begin(),json.end());
        le(out,std::uint32_t(bin.size()));le(out,0x004e4942);
        out.insert(out.end(),bin.begin(),bin.end());
        return out;
    }
};
} // namespace

Bytes glb(const Building& kit,const Scenery& scene,const Recording& clip) {
    Document d;
    for(int id=0;id<int(kit.pieces.size());++id) d.part(kit,scene,clip,id);
    if(d.roots.empty()) throw std::runtime_error("no visible pieces to export");
    return d.file();
}

Bytes glbHarbor(const Scenery& scene) {
    Document d;
    int mesh=d.mesh(scene.yard,{},"Harbor",false);
    d.roots.push_back(append(d.objects,join(R"({"name":"Harbor","mesh":)",mesh,"}")));
    return d.file();
}
} // namespace voxics::game
