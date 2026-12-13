#include "gl.hpp"
#include "gl_api.hpp"
#include "gl_shaders.hpp"
#include "palette.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace voxics::millgame {
namespace {
using namespace graphics;
using Clock=std::chrono::steady_clock;
constexpr int shadowSize=2048;
constexpr int tagCount=int(Material::Count);
const Vec3 light=normalized(Vec3{-.62,.85,.76});
const Vec3 east=normalized(cross(axes[1],light));
const Vec3 south=cross(east,light);

struct Context {
    SDL_Window* window;
    SDL_GLContext handle;
    explicit Context(SDL_Window* w):window(w),handle(SDL_GL_CreateContext(w)) {
        if(!handle) throw std::runtime_error(std::string("OpenGL 3.3 context failed. ")+SDL_GetError());
    }
    // A single unshared context owns all the resources, including those
    // created before a failed shader compilation or framebuffer check.
    ~Context() {SDL_GL_DeleteContext(handle);}
    Context(const Context&)=delete;
};

struct Program {
    GLuint id;
    GLint eye,camera,scale,rotation,offset;
};

using Quad=std::array<GLint,8>;
static_assert(sizeof(GLint)==sizeof(GLfloat));
using ChipData=std::array<GLfloat,16>;
using Cloud=std::array<GLfloat,5>;
Quad encode(const Panel& p) {
    return {p.origin.x,p.origin.y,p.origin.z,p.width,p.height,p.normal,int(p.material),int(p.scar)};
}
ChipData encode(const Chip& p) {
    auto color=tint(properties(p.material).albedo,.88,.85,.80);
    auto q=p.rotation;
    return {float(p.position.x),float(p.position.y),float(p.position.z),float(p.seed%3),
            float(p.half.x),float(p.half.y),float(p.half.z),float(variation(p.seed+9)-.5),
            float(q.x),float(q.y),float(q.z),float(q.w),
            float((color>>16)&255)/255,float((color>>8)&255)/255,float(color&255)/255,
            float(.82+.34*variation(p.seed+6))};
}
struct Stream {
    GLuint vao{},buffer{};
    GLsizei count{};
};
struct Mesh {
    std::shared_ptr<const Skin> skin;
    Stream stream;
    bool used=false;
};

void vector(const Api& gl,GLint location,Vec3 p) {
    gl.Uniform3f(location,float(p.x),float(p.y),float(p.z));
}
void matrix(const Api& gl,GLint location,Vec3 a,Vec3 b,Vec3 c) {
    GLfloat values[]={float(a.x),float(a.y),float(a.z),
                      float(b.x),float(b.y),float(b.z),
                      float(c.x),float(c.y),float(c.z)};
    gl.UniformMatrix3fv(location,1,GL_FALSE,values);
}
} // namespace

struct GlScene::Impl {
    Context context;
    Api gl;
    int width,height;
    bool verify;
    Program panels{},pieces{},depthPanels{},depthPieces{},ground{},contact{},dust{},hud{};
    GLuint screen{},shadowMap{},shadow{},image{},depthMap{},scene{},overlayMap{},paletteMap{};
    Stream chips,clouds;
    std::unordered_map<const Skin*,Mesh> meshes;
    std::vector<Quad> quads,observed;
    std::vector<ChipData> stones,observedStones;
    std::vector<Cloud> smoke;

    void check(const char* stage) {
        if(auto error=gl.GetError())
            throw std::runtime_error("OpenGL error "+std::to_string(error)+" during "+stage);
    }
    Program program(const char* vertex,const char* fragment,bool cast=false,bool lit=false) {
        auto head=std::string("#version 330 core\n")+
            (cast?"#define CAST\n":"")+
            "#define TAG_COUNT "+std::to_string(tagCount)+"\n"+
            "#define PITCH "+std::to_string(lab::mill::pitch)+"\n"+
            "#define GLASS "+std::to_string(int(Material::Glass))+"\n"+
            "#define TRIM "+std::to_string(int(Material::Trim))+"\n";
        auto id=gl.CreateProgram();
        auto attach=[&](GLenum stage,const char* code) {
            auto unit=gl.CreateShader(stage);
            const char* sections[]={head.c_str(),shader::coordinates,
                                      lit && stage==GL_FRAGMENT_SHADER?shader::lighting:"",code};
            gl.ShaderSource(unit,4,sections,nullptr);
            gl.CompileShader(unit);
            GLint ok=0;
            gl.GetShaderiv(unit,GL_COMPILE_STATUS,&ok);
            if(!ok) {
                GLchar info[4096]{};
                gl.GetShaderInfoLog(unit,sizeof(info),nullptr,info);
                throw std::runtime_error(std::string("Mill shader compilation failed. ")+info);
            }
            gl.AttachShader(id,unit);
            gl.DeleteShader(unit);
        };
        attach(GL_VERTEX_SHADER,vertex);
        attach(GL_FRAGMENT_SHADER,fragment);
        gl.LinkProgram(id);
        GLint ok=0;
        gl.GetProgramiv(id,GL_LINK_STATUS,&ok);
        if(!ok) {
            GLchar info[4096]{};
            gl.GetProgramInfoLog(id,sizeof(info),nullptr,info);
            throw std::runtime_error(std::string("Mill shader link failed. ")+info);
        }
        auto slot=[&](const char* name){return gl.GetUniformLocation(id,name);};
        gl.UseProgram(id);
        gl.Uniform1i(slot("atlas"),0);
        gl.Uniform1i(slot("shade"),1);
        gl.Uniform1i(slot("image"),2);
        gl.Uniform1i(slot("distanceMap"),3);
        matrix(gl,slot("sun"),east,south,light);
        if(auto location=slot("palette");location>=0) {
            std::array<float,6*tagCount> values{};
            for(int i=0;i<2*tagCount;++i) {
                auto c=palette::base(Material(i%tagCount),i>=tagCount);
                for(int k=0;k<3;++k) values[i*3+k]=float((c>>(16-8*k))&255)/255;
            }
            gl.Uniform3fv(location,2*tagCount,values.data());
        }
        return {id,slot("eye"),slot("camera"),slot("scale"),slot("rotation"),slot("offset")};
    }
    GLuint texture(int w,int h,bool depth,bool compare=false) {
        GLuint id=0;
        gl.GenTextures(1,&id);
        gl.BindTexture(GL_TEXTURE_2D,id);
        gl.TexImage2D(GL_TEXTURE_2D,0,depth?GL_DEPTH_COMPONENT24:GL_RGBA8,w,h,0,
                      depth?GL_DEPTH_COMPONENT:GL_RGBA,depth?GL_UNSIGNED_INT:GL_UNSIGNED_BYTE,nullptr);
        gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,compare?GL_LINEAR:GL_NEAREST);
        gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,compare?GL_LINEAR:GL_NEAREST);
        gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        if(compare) gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
        return id;
    }
    GLuint target(GLuint depth,GLuint color=0) {
        GLuint id=0;
        gl.GenFramebuffers(1,&id);
        gl.BindFramebuffer(GL_FRAMEBUFFER,id);
        gl.FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth,0);
        if(color) gl.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color,0);
        else {
            gl.DrawBuffer(GL_NONE);
            gl.ReadBuffer(GL_NONE);
        }
        if(gl.CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("incomplete Mill framebuffer");
        gl.BindFramebuffer(GL_FRAMEBUFFER,0);
        return id;
    }
    void allocate(Stream& stream,GLsizei stride,int attributes,bool integers) {
        gl.GenVertexArrays(1,&stream.vao);
        gl.GenBuffers(1,&stream.buffer);
        gl.BindVertexArray(stream.vao);
        gl.BindBuffer(GL_ARRAY_BUFFER,stream.buffer);
        for(int i=0;i<attributes;++i) {
            gl.EnableVertexAttribArray(i);
            auto start=i*4*sizeof(float);
            auto p=reinterpret_cast<const void*>(start);
            if(integers) gl.VertexAttribIPointer(i,4,GL_INT,stride,p);
            else {
                auto fields=std::min(4,int(stride/sizeof(float))-i*4);
                gl.VertexAttribPointer(i,fields,GL_FLOAT,GL_FALSE,stride,p);
            }
            gl.VertexAttribDivisor(i,1);
        }
    }
    Impl(SDL_Window* window,int w,int h,bool audit):context(window),width(w),height(h),verify(audit) {
        SDL_GL_SetSwapInterval(0);
        int dw=0,dh=0;
        SDL_GL_GetDrawableSize(window,&dw,&dh);
        if(dw!=w || dh!=h) throw std::runtime_error("unexpected OpenGL drawable size");
        std::cerr<<"SDL "<<SDL_GetCurrentVideoDriver()<<" GL "<<gl.GetString(GL_VERSION)
                 <<" "<<gl.GetString(GL_RENDERER)<<" swap "<<SDL_GL_GetSwapInterval()
                 <<(verify?" check buffers":"")<<'\n';
        panels=program(shader::panel,shader::material,false,true);
        pieces=program(shader::chip,shader::material,false,true);
        depthPanels=program(shader::panel,"void main(){}",true);
        depthPieces=program(shader::chip,"void main(){}",true);
        ground=program(shader::screen,shader::ground,false,true);
        contact=program(shader::screen,shader::contact);
        dust=program(shader::puff,shader::smoke);
        hud=program(shader::screen,shader::overlay);
        gl.GenVertexArrays(1,&screen);
        allocate(chips,sizeof(ChipData),4,false);
        allocate(clouds,sizeof(Cloud),2,false);
        shadowMap=texture(shadowSize,shadowSize,true,true);
        shadow=target(shadowMap);
        image=texture(w,h,false);
        depthMap=texture(w,h,true);
        scene=target(depthMap,image);
        overlayMap=texture(w,h,false);
        gl.GenTextures(1,&paletteMap);
        gl.BindTexture(GL_TEXTURE_2D_ARRAY,paletteMap);
        auto& tiles=palette::atlas().tile;
        gl.TexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_R8,256,256,GLsizei(tiles.size()),0,
                      GL_RED,GL_UNSIGNED_BYTE,tiles.data());
        gl.GenerateMipmap(GL_TEXTURE_2D_ARRAY);
        gl.TexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        gl.TexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        check("initialization");
    }

    template<class T>
    void upload(Stream& stream,const std::vector<T>& data,GLenum usage) {
        if(data.size()>std::size_t(std::numeric_limits<GLsizei>::max()))
            throw std::runtime_error("too many Mill instances");
        stream.count=GLsizei(data.size());
        if(!stream.count) return;
        gl.BindBuffer(GL_ARRAY_BUFFER,stream.buffer);
        gl.BufferData(GL_ARRAY_BUFFER,GLsizeiptr(data.size()*sizeof(T)),data.data(),usage);
    }
    template<class T>
    void readback(const Stream& stream,std::vector<T>& data) {
        data.resize(stream.count);
        if(data.empty()) return;
        gl.BindBuffer(GL_ARRAY_BUFFER,stream.buffer);
        gl.GetBufferSubData(GL_ARRAY_BUFFER,0,GLsizeiptr(data.size()*sizeof(T)),data.data());
    }

    // A retained skin is immutable. Keeping a strong reference prevents
    // the allocator from recycling a key while its old VBO is live. The
    // current Frame alone selects the instances, their poses and order.
    int stage(const Frame& frame) {
        for(auto& [key,mesh]:meshes) mesh.used=false;
        int faces=0;
        for(auto& part:frame.parts) {
            if(!part.skin) throw std::logic_error("null Mill skin");
            auto [it,inserted]=meshes.try_emplace(part.skin.get());
            auto& mesh=it->second;
            mesh.used=true;
            auto& src=part.skin->panels;
            if(inserted) {
                mesh.skin=part.skin;
                quads.clear();
                quads.reserve(src.size());
                for(auto& p:src) quads.push_back(encode(p));
                allocate(mesh.stream,sizeof(Quad),2,true);
                upload(mesh.stream,quads,GL_STATIC_DRAW);
            }
            if(mesh.stream.count!=int(src.size()))
                throw std::logic_error("changed immutable panel list");
            if(verify) {
                readback(mesh.stream,observed);
                for(std::size_t i=0;i<src.size();++i) {
                    auto [x,y,z,w,h,axis,material,broken]=observed[i];
                    const auto& p=src[i];
                    if(p.origin!=IVec3{x,y,z} || p.width!=w || p.height!=h || p.normal!=axis ||
                       int(p.material)!=material || int(p.scar)!=broken)
                        throw std::logic_error("GL panel differs from current owner "+std::to_string(part.id));
                }
            }
            faces+=mesh.stream.count;
        }
        std::erase_if(meshes,[&](auto& entry) {
            auto& mesh=entry.second;
            if(mesh.used) return false;
            gl.DeleteVertexArrays(1,&mesh.stream.vao);
            gl.DeleteBuffers(1,&mesh.stream.buffer);
            return true;
        });
        stones.clear();
        stones.reserve(frame.chips.size());
        for(auto& chip:frame.chips) stones.push_back(encode(chip));
        upload(chips,stones,GL_STREAM_DRAW);
        if(verify) {
            readback(chips,observedStones);
            if(observedStones.size()!=frame.chips.size()) throw std::logic_error("GL chip count");
            for(std::size_t i=0;i<frame.chips.size();++i)
                if(observedStones[i]!=encode(frame.chips[i]))
                    throw std::logic_error("GL chip differs from current fragment");
        }
        smoke.clear();
        for(auto& p:frame.dust)
            smoke.push_back({float(p.position.x),float(p.position.y),float(p.position.z),
                             float(p.size),float(p.opacity)});
        upload(clouds,smoke,GL_STREAM_DRAW);
        check("material upload");
        return faces+chips.count;
    }
    void use(const Program& program,const View& view) {
        gl.UseProgram(program.id);
        vector(gl,program.eye,view.eye);
        matrix(gl,program.camera,view.right,-view.down,view.forward);
        gl.Uniform2f(program.scale,float(2*view.focal/width),float(2*view.focal/height));
    }
    void geometry(const Frame& frame,const View& view,bool casting) {
        gl.Enable(GL_CULL_FACE);
        auto& program=casting?depthPanels:panels;
        use(program,view);
        for(auto& part:frame.parts) {
            auto& stream=meshes.at(part.skin.get()).stream;
            if(!stream.count) continue;
            auto q=part.pose.rotation;
            vector(gl,program.offset,part.pose.position);
            matrix(gl,program.rotation,rotate(q,axes[0]),rotate(q,axes[1]),rotate(q,axes[2]));
            gl.BindVertexArray(stream.vao);
            gl.DrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,stream.count);
        }
        if(chips.count) {
            use(casting?depthPieces:pieces,view);
            gl.BindVertexArray(chips.vao);
            gl.DrawArraysInstanced(GL_TRIANGLES,0,24,chips.count);
        }
        gl.Disable(GL_CULL_FACE);
    }
    void bind(int unit,GLuint tex) {
        gl.ActiveTexture(GL_TEXTURE0+unit);
        gl.BindTexture(GL_TEXTURE_2D,tex);
    }
    void fullScreen() {
        gl.BindVertexArray(screen);
        gl.DrawArrays(GL_TRIANGLES,0,3);
    }
    Timings draw(const Frame& frame,const Controls& ui,std::span<Color> scratch,
                 const std::function<void()>& beforePaint,bool finish) {
        Timings times;
        auto start=Clock::now();
        auto elapsed=[&] {
            auto now=Clock::now();
            double amount=std::chrono::duration<double,std::milli>(now-start).count();
            start=now;
            return amount;
        };
        View view(ui.camera,width,height);
        times.faces=times.casters=stage(frame);
        times.project=elapsed();
        gl.Enable(GL_DEPTH_TEST);
        gl.BindFramebuffer(GL_FRAMEBUFFER,shadow);
        gl.Viewport(0,0,shadowSize,shadowSize);
        gl.Clear(GL_DEPTH_BUFFER_BIT);
        geometry(frame,view,true);
        gl.BindFramebuffer(GL_FRAMEBUFFER,0);
        times.shadow=elapsed();

        if(beforePaint) {
            beforePaint();
            times.wait=elapsed();
        }
        gl.BindFramebuffer(GL_FRAMEBUFFER,scene);
        gl.Viewport(0,0,width,height);
        gl.Clear(GL_DEPTH_BUFFER_BIT);
        bind(1,shadowMap);
        use(ground,view);
        gl.DepthFunc(GL_ALWAYS);
        fullScreen();
        gl.DepthFunc(GL_LESS);
        geometry(frame,view,false);
        times.paint=elapsed();

        gl.BindFramebuffer(GL_FRAMEBUFFER,0);
        gl.Disable(GL_DEPTH_TEST);
        bind(2,image);
        bind(3,depthMap);
        gl.UseProgram(contact.id);
        fullScreen();
        times.light=elapsed();
        if(clouds.count) {
            gl.Enable(GL_BLEND);
            gl.BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            use(dust,view);
            gl.BindVertexArray(clouds.vao);
            gl.DrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,clouds.count);
            gl.Disable(GL_BLEND);
        }
        times.dust=elapsed();
        if(ui.visible) {
            std::fill(scratch.begin(),scratch.end(),0);
            overlay(scratch,width,height,frame,ui,true);
            bind(2,overlayMap);
            gl.TexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,scratch.data());
            gl.Enable(GL_BLEND);
            gl.BlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            gl.UseProgram(hud.id);
            fullScreen();
            gl.Disable(GL_BLEND);
        }
        // Benchmark wall time must include the driver's remaining work.
        // Individual pass timers above measure CPU command submission.
        if(finish) gl.Finish();
        check("drawing");
        return times;
    }
};

void GlScene::configure() {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
}
GlScene::GlScene(SDL_Window* window,int width,int height,bool verify)
    :scene_(std::make_unique<Impl>(window,width,height,verify)) {}
GlScene::~GlScene()=default;
Timings GlScene::draw(const Frame& frame,const Controls& ui,std::span<Color> scratch,
                      const std::function<void()>& beforePaint,bool finish) {
    if(scratch.size()!=std::size_t(scene_->width)*scene_->height)
        throw std::invalid_argument("wrong overlay dimensions");
    return scene_->draw(frame,ui,scratch,beforePaint,finish);
}
void GlScene::read(std::span<Color> output) {
    auto& s=*scene_;
    if(output.size()!=std::size_t(s.width)*s.height) throw std::invalid_argument("wrong readback dimensions");
    s.gl.ReadPixels(0,0,s.width,s.height,GL_BGRA,GL_UNSIGNED_BYTE,output.data());
    s.check("image readback");
    for(int y=0;y<s.height/2;++y)
        std::swap_ranges(output.data()+y*s.width,output.data()+(y+1)*s.width,
                         output.data()+(s.height-1-y)*s.width);
}
void GlScene::show() {SDL_GL_SwapWindow(scene_->context.window);}
} // namespace voxics::millgame
