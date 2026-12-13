// Single-owner Wasm bridge. One Web Worker owns the unmodified C++ game,
// including picking, fracture, the input tape, particles and audio. Only
// copies of immutable vertex and instance data cross the worker boundary.
#include "art.hpp"
#include "glb.hpp"
#include "player.hpp"
#include "render.hpp"
#include "sound.hpp"

#include <emscripten/emscripten.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>

namespace voxics::game {
namespace {
struct Browser {
    Building kit;
    Scenery scene{kit};
    Player player{kit};
    Camera camera;
    Snapshot frame;
    Mixer mixer;
    std::unique_ptr<Renderer> software,previous;
    std::unique_ptr<Recording> recording;
    Bytes model;
    std::string art,art_error,plan,plan_error;
    std::vector<float> faces,poses,particles,audio;
    std::vector<Color> rgba;
    std::array<double,23> stats{};
    int w{},h{},impacts{};
    double peak{};
    bool running{};

    static void xyz(std::vector<float>& data,Vec3 p) {
        data.insert(data.end(),{float(p.x),float(p.y),float(p.z)});
    }
    static void rgb(std::vector<float>& data,Color c) {
        data.insert(data.end(),{float(c>>16&255)/255,float(c>>8&255)/255,float(c&255)/255});
    }
    void packFaces() {
        faces.clear();
        auto emit=[&](const Mesh& mesh,int id) {
            for(auto& f:mesh) {
                xyz(faces,f.center);
                xyz(faces,f.u);
                xyz(faces,f.v);
                rgb(faces,f.color);
                faces.insert(faces.end(),{float(f.finish),float(id),float(f.fragile),float(f.casts),
                                           float(f.joint),f.textured?2.f:float(f.triangle)});
                for(auto uv:f.uv) faces.insert(faces.end(),{uv.u,uv.v});
            }
        };
        emit(scene.yard,-1);
        for(int i=0;i<int(scene.skins.size());++i) emit(scene.skins[i],i);
    }
    Browser() {
        packFaces();
        poses.reserve(kit.pieces.size()*12);
        particles.reserve(8192*9);
        reset(false);
    }
    int applyArt() {
        std::string source;
        source.swap(art);
        ArtResult changes;
        try {
            if(source.empty()) scene=Scenery(kit);
            else changes=loadArt(scene,kit,source);
        } catch(const std::exception& e) {
            art_error=e.what();
            return -1;
        }
        if(software) software->refreshSkins();
        if(previous) previous->refreshSkins();
        packFaces();
        return int(changes.parts);
    }
    void reset(bool replay) {
        if(replay) player.replay();
        else player.reset();
        startRecording();
    }
    void startRecording() {
        frame.capture(player.simulation(),{});
        recording=std::make_unique<Recording>(frame);
        mixer={};
        stats={};
        impacts=0;
        peak=0;
        running=player.playingBack();
    }

    void advance(int count,int cut,bool sound) {
        double physics=0;
        audio.clear();
        for(int k=0;k<count;++k) {
            auto report=player.advance(1,k==0?cut:-1,frame);
            recording->add(frame);
            physics+=report.physics_ms;
            peak=std::max(peak,report.metrics.peak_overlap);
            impacts+=report.metrics.rubble_impacts;
            if(sound) {
                audio.resize(audio.size()+800);
                mixer.render(report.sounds,std::span<float>(audio).last(800));
            }
        }
        if(count) {
            running=frame.loose!=frame.sleeping || frame.overloaded ||
                    !frame.effects.particles.empty() || player.playingBack();
        }
        stats[0]=double(frame.tick);
        stats[1]=frame.loose;
        stats[2]=frame.sleeping;
        stats[3]=frame.fallen;
        stats[4]=frame.contained;
        stats[5]=double(player.actions().size());
        stats[6]=count?physics/count:0;
        stats[7]=peak*1000;
        stats[8]=impacts;
        stats[9]=running;
        stats[10]=player.playingBack();
        stats[11]=frame.won();
        stats[12]=frame.settled();
        stats[13]=frame.height;
        stats[14]=frame.poses.size();
        stats[20]=frame.overloaded;
        stats[21]=recording->duration();
        stats[22]=recording->full();
    }

    int pick(double x,double y) {
        return x<0 || y<0?-1:player.pick(scene,View(camera,w,h),x,y);
    }
    void select(int id) {
        stats[15]=id;
        stats[16]=id<0?-1:int(kit.pieces[id].kind);
        stats[17]=id<0?-1:levelOf(kit.pieces[id].node)+1;
        stats[18]=id<0?0:frame.stress[id];
        stats[19]=id>=0 && frame.poses[id].phase==Phase::Loose;
    }

    void pack() {
        poses.clear();
        for(const auto& p:frame.poses) {
            const auto& t=p.from_rest;
            const auto& q=t.rotation;
            poses.insert(poses.end(),{float(q.x),float(q.y),float(q.z),float(q.w)});
            xyz(poses,t.position);
            poses.insert(poses.end(),{p.visible()?float(p.phase):0.f,frame.stress[p.id],
                                       float(frame.effects.broken(p.id)),float(p.sleeping),float(p.parent)});
        }
        particles.clear();
        auto push=[&](Vec3 p,double size,Color color,unsigned seed,double alpha) {
            xyz(particles,p);
            particles.push_back(float(size));
            rgb(particles,color);
            particles.push_back(float(seed&65535u)/65535);
            particles.push_back(float(alpha));
        };
        for(const auto& chip:frame.effects.chips)
            push(chip.center,chip.size,chip.color,chip.seed,-1);
        for(const auto& p:frame.effects.particles) if(!p.dust)
            push(p.center,p.size,p.color,p.seed,-2-p.age);
        for(const auto& p:frame.effects.particles) if(p.dust) {
            double life=1-p.age/p.life;
            push(p.center,p.size,p.color,p.seed,life);
        }
    }

    // The optional CPU display worker has its own private Wasm heap. It
    // receives the same compact buffers as WebGL. Neither renderer writes
    // back to the high-precision physics state.
    void unpack() {
        auto& fx=frame.effects;
        fx.clear();
        fx.shattered.resize(frame.poses.size());
        for(auto& p:frame.poses) {
            const float* data=poses.data()+12*p.id;
            p.from_rest={{data[4],data[5],data[6]},{data[3],data[0],data[1],data[2]}};
            p.phase=static_cast<Phase>(int(data[7]));
            frame.stress[p.id]=data[8];
            fx.shattered[p.id]=std::uint8_t(data[9]);
        }
        for(size_t i=0;i<particles.size();i+=9) {
            const float* data=particles.data()+i;
            Vec3 p{data[0],data[1],data[2]};
            Color color=(unsigned(data[4]*255+.5f)<<16)|(unsigned(data[5]*255+.5f)<<8)|unsigned(data[6]*255+.5f);
            unsigned seed=unsigned(data[7]*65535+.5f);
            if(data[8]==-1) fx.chips.push_back({p,data[3],color,seed});
            else fx.particles.push_back({p,{},data[3],data[8]<0?-2.-data[8]:1.-data[8],
                                         1.,color,seed,data[8]>=0});
        }
    }

    const Color* raster(int selected,bool load) {
        // Reuse the cached sky and ground when switching between the
        // full-size inspection view and the real-time action view.
        auto matches=[&](const auto& r) {return r && r->width()==w && r->height()==h;};
        if(!matches(software) && matches(previous)) software.swap(previous);
        if(!matches(software)) {
            previous=std::move(software);
            software=std::make_unique<Renderer>(scene,w,h);
        }
        Hud hud;
        hud.selected=selected;
        hud.stress=load;
        hud.visible=false;
        software->draw(frame,camera,hud);
        auto input=software->pixels();
        rgba.resize(input.size());
        for(size_t i=0;i<input.size();++i) {
            Color c=input[i];
            rgba[i]=0xff000000|((c&255)<<16)|(c&0xff00)|((c>>16)&255);
        }
        return rgba.data();
    }
};
std::unique_ptr<Browser> app;
} // namespace
} // namespace voxics::game

using namespace voxics::game;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API void vx_init() { app=std::make_unique<Browser>(); }
API int vx_face_size() { return int(app->faces.size()); }
API const float* vx_faces() { return app->faces.data(); }
API char* vx_art_buffer(unsigned bytes) {
    if(bytes>artBytes) return nullptr;
    app->art.resize(bytes);
    return app->art.data();
}
API int vx_apply_art() {return app->applyArt();}
API const char* vx_art_error() {return app->art_error.c_str();}
API char* vx_plan_buffer(unsigned bytes) {
    if(bytes>planBytes) return nullptr;
    app->plan.resize(bytes);
    return app->plan.data();
}
API int vx_apply_plan() {
    try {app->player.loadPlan(app->plan);}
    catch(const std::exception& e) {app->plan_error=e.what();return -1;}
    app->startRecording();
    return int(app->player.actions().size());
}
API const char* vx_plan_error() {return app->plan_error.c_str();}
API int vx_missed() {return int(app->player.missed());}
API const char* vx_save_plan() {
    if(app->player.actions().empty()) return nullptr;
    app->plan=app->player.plan();
    return app->plan.c_str();
}
API void vx_view(int w,int h,double yaw,double pitch,double y,double distance,double fov,double shift) {
    app->w=w;
    app->h=h;
    app->camera={{0,y,0},yaw,pitch,distance,fov,shift};
}
API double vx_track() {return app->camera.track(app->frame.fallen);}
API void vx_reset(int replay) { app->reset(replay!=0); }
API int vx_pick(double x,double y) { return app->pick(x,y); }
API int vx_target(int preset) { return target(app->kit,static_cast<Target>(preset)); }
API void vx_step(int steps,int cut,int sound) { app->advance(steps,cut,sound!=0); }
API const double* vx_stats(int selected) { app->select(selected);return app->stats.data(); }
API const float* vx_poses() { app->pack();return app->poses.data(); }
API int vx_particle_size() { return int(app->particles.size()); }
API const float* vx_particles() { return app->particles.data(); }
API const float* vx_audio() { return app->audio.data(); }
API float* vx_bind_poses() {
    app->poses.resize(app->frame.poses.size()*12);
    return app->poses.data();
}
API float* vx_bind_particles(int n) {
    app->particles.resize(n);
    return app->particles.data();
}
API void vx_unpack() { app->unpack(); }
API const Color* vx_pixels(int id,int load) { return app->raster(id,load!=0); }
API std::uint64_t vx_hash() { return app->player.simulation().hash(); }
API const std::uint8_t* vx_save(int animation) {
    if(animation) app->model=glb(app->kit,app->scene,*app->recording);
    else app->model=glb(app->kit,app->scene,Recording(app->frame));
    return app->model.data();
}
API int vx_bytes() { return int(app->model.size()); }
API void vx_free_model() { Bytes().swap(app->model); }
