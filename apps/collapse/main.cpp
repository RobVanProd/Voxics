#include "art.hpp"
#include "hud.hpp"
#include "pipeline.hpp"
#include "render.hpp"
#include "sound.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef VOXICS_DESKTOP
#define SDL_MAIN_HANDLED
#include <SDL.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif
#endif

namespace voxics::game {
namespace {
using Clock=std::chrono::steady_clock;
double ms(Clock::duration d) { return std::chrono::duration<double,std::milli>(d).count(); }
constexpr double budget=1000./60;
constexpr int warmup=60;

struct Options {
    int width{1280},height{720},workers{3},physics_workers{1},frames{600},edit_at{30};
    bool bench{},window{},hud{true},paced{},muted{},verify{},fixed{},orbit{},point{},left{},mark{};
    PixelPath pixels{PixelPath::Auto};
    std::string output,raw,audio,skin,plan;
    Target scenario{Target::Pier};
};
Target targetFrom(std::string_view name) {
    if(name=="pier") return Target::Pier;
    if(name=="corner") return Target::Corner;
    if(name=="bay") return Target::Bay;
    if(name=="trim") return Target::Trim;
    if(name=="none") return Target::None;
    throw std::invalid_argument("unknown scenario");
}
Options options(int argc,char** argv) {
    Options o;
    bool preset=false;
    auto value=[&](int& i){
        if(++i>=argc) throw std::invalid_argument("missing option value");
        return std::string_view(argv[i]);
    };
    auto number=[&](int& i,int low,int high){
        auto s=value(i);
        int result=0;
        auto [end,error]=std::from_chars(s.data(),s.data()+s.size(),result);
        if(error!=std::errc{} || end!=s.data()+s.size() || result<low || result>high)
            throw std::invalid_argument("invalid numeric option");
        return result;
    };
    for(int i=1;i<argc;++i) {
        std::string_view key=argv[i];
        if(key=="--scenario" || key=="--edit-at") preset=true;
        if(key=="--bench") o.bench=true;
        else if(key=="--window") o.window=true;
        else if(key=="--paced") o.paced=true;
        else if(key=="--no-hud") o.hud=false;
        else if(key=="--mute") o.muted=true;
        else if(key=="--verify") o.verify=true;
        else if(key=="--fixed-camera") o.fixed=true;
        else if(key=="--orbit") o.orbit=true;
        else if(key=="--pointer") o.point=true;
        else if(key=="--left") o.left=true;
        else if(key=="--mark") o.mark=true;
        else if(key=="--portable") o.pixels=PixelPath::Portable;
        else if(key=="--width") o.width=number(i,640,4096);
        else if(key=="--height") o.height=number(i,360,2304);
        else if(key=="--render-workers") o.workers=number(i,1,64);
        else if(key=="--physics-workers") o.physics_workers=number(i,1,64);
        else if(key=="--frames") o.frames=number(i,1,60000);
        else if(key=="--edit-at") o.edit_at=number(i,0,59999);
        else if(key=="--scenario") o.scenario=targetFrom(value(i));
        else if(key=="--csv") o.output=value(i);
        else if(key=="--raw") o.raw=value(i);
        else if(key=="--audio") o.audio=value(i);
        else if(key=="--skin") o.skin=value(i);
        else if(key=="--plan") o.plan=value(i);
        else throw std::invalid_argument("unknown option "+std::string(key));
    }
    if(!o.bench) o.window=true;
    if(!o.plan.empty()) {
        if(preset || o.mark || o.point) throw std::invalid_argument("A plan replaces preset and pointer cuts");
        o.scenario=Target::None;
    }
    if(!o.bench && (o.orbit || o.point || o.mark))
        throw std::invalid_argument("orbit, pointer and marked cuts require --bench");
    if(o.point && (o.scenario!=Target::Pier || o.orbit || o.left || o.mark))
        throw std::invalid_argument("the pointer test uses the initial pier view");
    if(!o.bench && (!o.raw.empty() || !o.audio.empty() || !o.output.empty() || o.verify))
        throw std::invalid_argument("recording options require --bench");
    if(o.paced && (!o.raw.empty() || !o.audio.empty() || o.verify))
        throw std::invalid_argument("timed presentation cannot include offline recording or verification");
    return o;
}

struct Session {
    Camera camera;
    Hud hud;
    std::deque<int> cuts;
    bool step{},quit{},reset_clock{},follow{true};
    void restart() {
        hud.edits=hud.missed=0;
        hud.paused=false;
        hud.selected=-1;
        camera.shift=0;
        cuts.clear();
        reset_clock=true;
        step=false;
    }
    void command(int key,const Building& b,Pipeline& pipe,const Player& player) {
        if(key=='R' || (key>='1' && key<='4')) {
            pipe.reset();
            restart();
            if(key!='R') cuts.push_back(target(b,static_cast<Target>(key-'0')));
        } else if(key=='T' && !player.actions().empty()) {
            pipe.reset(true);
            restart();
        } else if(key=='X') hud.stress=!hud.stress;
        else if(key=='P' || key==' ') hud.paused=!hud.paused;
        else if(key=='S') hud.slow=!hud.slow;
        else if(key=='M') hud.muted=!hud.muted;
        else if(key=='H') hud.visible=!hud.visible;
        else if(key=='.') { hud.paused=true;step=true; }
        else if(key=='V') follow=!follow;
        else if(key=='F') {camera=Camera{};follow=true;}
        else if(key=='Z') {
            follow=false;
            camera=Camera{};
            camera.yaw=0;
            camera.pitch=1.48;
            camera.distance=32.;
            camera.focus.y=2.5;
        }
        else if(key=='C') {
            follow=false;
            camera.shift=0;
            camera.focus.y=2.5;
            camera.pitch=.41;
            camera.distance=31.;
        }
    }
};

#ifdef VOXICS_DESKTOP
std::string savePlan(const Player& player) {
    auto text=player.plan();
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if(!base) throw std::runtime_error("Could not find the game directory");
    std::string_view bytes(base.get());
    const std::filesystem::path dir(std::u8string(bytes.begin(),bytes.end()));
    for(int i=1;i<=9999;++i) {
        auto name="Yard-04-"+std::to_string(i)+".yard";
        auto path=dir/name;
        // Reserve the filename exclusively. Never replace a previous plan.
#ifdef _WIN32
        int fd=_wopen(path.c_str(),_O_BINARY|_O_CREAT|_O_EXCL|_O_WRONLY,_S_IREAD|_S_IWRITE);
        if(fd<0 && errno==EEXIST) continue;
        auto file=fd<0?nullptr:_fdopen(fd,"wb");
        if(fd>=0 && !file) _close(fd);
#else
        auto file=std::fopen(path.c_str(),"wbx");
        if(!file && errno==EEXIST) continue;
#endif
        if(!file) throw std::runtime_error("Move the game to a writable directory");
        bool ok=std::fwrite(text.data(),1,text.size(),file)==text.size();
        if(std::fclose(file)!=0 || !ok) {
            std::error_code error;
            std::filesystem::remove(path,error);
            throw std::runtime_error("Could not write the plan");
        }
        return name;
    }
    throw std::runtime_error("Move the saved plans to another directory");
}
#endif

class Display {
#ifdef VOXICS_DESKTOP
    SDL_Window* handle_{};
    SDL_Surface* surface_{};
    SDL_AudioDeviceID audio_{};
    Mixer mixer_;
    int anchor_x_{},anchor_y_{},mouse_x_{-1},mouse_y_{-1};
    bool down_{},drag_{};
    static void check(bool ok) { if(!ok) throw std::runtime_error(SDL_GetError()); }
#endif
public:
    explicit Display(const Options& o) {
        if(!o.window) return;
#ifdef VOXICS_DESKTOP
        SDL_SetMainReady();
        SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION,"0");
        check(SDL_Init(SDL_INIT_VIDEO)==0);
        handle_=SDL_CreateWindow("Voxics  /  Yard 04",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                                 o.width,o.height,SDL_WINDOW_SHOWN);
        check(handle_);
        surface_=SDL_GetWindowSurface(handle_);
        check(surface_);
        std::cout<<"SDL "<<SDL_GetCurrentVideoDriver()<<", "<<SDL_GetPixelFormatName(surface_->format->format)<<'\n';
        if(!o.muted && SDL_InitSubSystem(SDL_INIT_AUDIO)==0) {
            SDL_AudioSpec spec{};
            spec.freq=48000;spec.format=AUDIO_F32SYS;spec.channels=1;spec.samples=1024;
            audio_=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
            if(audio_) SDL_PauseAudioDevice(audio_,0);
        }
#else
        throw std::runtime_error("Build with SDL2 via make play, or use --bench for the headless renderer");
#endif
    }
    ~Display() {
#ifdef VOXICS_DESKTOP
        if(audio_) SDL_CloseAudioDevice(audio_);
        if(handle_) { SDL_DestroyWindow(handle_);SDL_Quit(); }
#endif
    }

    void sound(Sounds sound,bool muted) {
#ifdef VOXICS_DESKTOP
        if(!audio_ || muted) return;
        std::array<float,800> samples;
        mixer_.render(sound,samples);
        if(SDL_GetQueuedAudioSize(audio_)<sizeof(samples)*4) SDL_QueueAudio(audio_,samples.data(),sizeof(samples));
#else
        (void)sound;(void)muted;
#endif
    }

    std::span<Color> target(const Renderer& r) const {
#ifdef VOXICS_DESKTOP
        // Re-acquire every frame. SDL may recycle surface storage after
        // presentation. RLE, padded or differently formatted surfaces
        // take the lock/convert path instead.
        if(surface_ && !SDL_MUSTLOCK(surface_) && surface_->pitch==r.width()*4 &&
           surface_->w==r.width() && surface_->h==r.height() &&
           surface_->format->format==SDL_PIXELFORMAT_XRGB8888 && surface_->pixels)
            return {static_cast<Color*>(surface_->pixels),r.pixels().size()};
#else
        (void)r;
#endif
        return {};
    }
    void present(const Renderer& r,bool direct) {
#ifdef VOXICS_DESKTOP
        if(!handle_) return;
        if(!direct) {
            check(SDL_LockSurface(surface_)==0);
            int ok=SDL_ConvertPixels(r.width(),r.height(),SDL_PIXELFORMAT_XRGB8888,r.pixels().data(),r.width()*4,
                                     surface_->format->format,surface_->pixels,surface_->pitch);
            SDL_UnlockSurface(surface_);
            check(ok==0);
        }
        check(SDL_UpdateWindowSurface(handle_)==0);
#else
        (void)r;(void)direct;
#endif
    }

    void poll(Session& s,const Building& kit,Scenery& scene,Renderer& renderer,
              Pipeline& pipe,const Player& player,bool bench) {
#ifdef VOXICS_DESKTOP
        if(!handle_) return;
        int w=surface_->w,h=surface_->h;
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT || (e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE)) s.quit=true;
            if(e.type==SDL_DROPFILE || e.type==SDL_DROPTEXT) {
                std::unique_ptr<char,decltype(&SDL_free)> file(e.drop.file,SDL_free);
                if(bench || e.type!=SDL_DROPFILE || !file) continue;
                try {
                    // SDL gives UTF-8 even on systems where the ANSI code
                    // page cannot represent the path.
                    const std::string_view bytes(file.get());
                    const std::filesystem::path path(std::u8string(bytes.begin(),bytes.end()));
                    auto ext=path.extension().string();
                    for(auto& c:ext) if(c>='A' && c<='Z') c+='a'-'A';
                    if(ext==".yard") {
                        pipe.loadPlan(readPlan(path));
                        s.restart();
                        SDL_SetWindowTitle(handle_,"Voxics  /  Yard 04  /  Playing cut plan");
                        continue;
                    }
                    if(ext!=".obj") throw std::runtime_error("Drop a Yard OBJ or .yard plan");
                    auto changes=loadArtFile(scene,kit,path);
                    renderer.refreshSkins();
                    auto title="Voxics  /  Yard 04  /  Custom art on "+std::to_string(changes.parts)+
                               " pieces  /  O to restore";
                    SDL_SetWindowTitle(handle_,title.c_str());
                } catch(const std::exception& ex) {
                    auto error=std::string("Voxics  /  Import failed  /  ")+ex.what();
                    SDL_SetWindowTitle(handle_,error.c_str());
                    std::cerr<<error<<'\n';
                }
                continue;
            }
            if(bench) continue;
            if(e.type==SDL_KEYDOWN && !e.key.repeat) {
                int key=e.key.keysym.sym;
                if(key>='a' && key<='z') key+='A'-'a';
                if(key=='K') {
                    std::string title="Voxics  /  Yard 04  /  ";
                    try {title+="Saved "+savePlan(player)+" next to the game";}
                    catch(const std::exception& ex) {title+=ex.what();}
                    SDL_SetWindowTitle(handle_,title.c_str());
                } else if(key=='O') {
                    scene=Scenery(kit);
                    renderer.refreshSkins();
                    SDL_SetWindowTitle(handle_,"Voxics  /  Yard 04");
                } else s.command(key,kit,pipe,player);
            }
            if(e.type==SDL_MOUSEBUTTONDOWN) {
                anchor_x_=mouse_x_=e.button.x;
                anchor_y_=mouse_y_=e.button.y;
                down_=true;drag_=false;
            }
            if(e.type==SDL_MOUSEMOTION) {
                mouse_x_=e.motion.x;mouse_y_=e.motion.y;
                if(down_ && (drag_ || std::abs(mouse_x_-anchor_x_)+std::abs(mouse_y_-anchor_y_)>4)) {
                    drag_=true;
                    s.camera.yaw-=e.motion.xrel*.006;
                    s.camera.pitch=std::clamp(s.camera.pitch+e.motion.yrel*.005,.035,1.48);
                }
            }
            if(e.type==SDL_MOUSEBUTTONUP) {
                down_=false;
                if(!drag_ && e.button.button==SDL_BUTTON_LEFT) {
                    int key=s.hud.visible?toolAt(e.button.x,e.button.y,w,h):0;
                    if(key) s.command(key,kit,pipe,player);
                    else {
                        int id=player.pick(scene,View(s.camera,w,h),e.button.x,e.button.y);
                        if(id>=0) s.cuts.push_back(id);
                    }
                }
                drag_=false;
            }
            if(e.type==SDL_MOUSEWHEEL)
                s.camera.distance=std::clamp(s.camera.distance*std::exp(-.112*e.wheel.y),15.,58.);
        }
        if(!bench && mouse_x_>=0)
            s.hud.selected=down_ || (s.hud.visible && toolAt(mouse_x_,mouse_y_,w,h))?-1:
                           player.pick(scene,View(s.camera,w,h),mouse_x_,mouse_y_);
#else
        (void)s;(void)kit;(void)scene;(void)renderer;(void)pipe;(void)player;(void)bench;
#endif
    }
};

struct Sample {
    double frame{},render{},present{},interval{};
    StepReport step;
    RenderTime stages;
    std::uint64_t hash{};
    double fallen{},contained{};
    double submission{},spacing{};
};

void writeCsv(const Options& o,const std::vector<Sample>& samples) {
    if(o.output.empty()) return;
    std::ofstream out(o.output);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<"tick,frame_ms,physics_ms,structure_ms,collision_ms,solve_ms,effects_update_ms,render_ms,"
         "project_ms,sun_ms,paint_ms,draw_effects_ms,present_ms,interval_ms,miss,loose,awake,sleeping,"
         "released,fractures,links,rubble_impacts,refinements,pairs,contacts,overlap_mm,peak_travel,drop,contained,hash,"
         "submitted_at_ms,submit_interval_ms\n";
    out.precision(10);
    int tick=0;
    for(auto& a:samples) {
        auto& m=a.step.metrics;
        out<<++tick<<','<<a.frame<<','<<a.step.physics_ms<<','<<m.structure_ms<<','<<m.collision_ms
           <<','<<m.solver_ms<<','<<a.step.effects_ms<<','<<a.render<<','<<a.stages.project
           <<','<<a.stages.sun<<','<<a.stages.paint<<','<<a.stages.effects<<','<<a.present<<','<<a.interval
           <<','<<(a.frame>budget)<<','<<m.loose<<','<<m.awake<<','<<m.sleeping<<','<<m.releases
           <<','<<m.fractures<<','<<m.links_failed<<','<<m.rubble_impacts<<','<<m.refinements<<','<<m.pairs<<','<<m.contacts
           <<','<<m.peak_overlap*1000<<','<<m.peak_motion<<','<<a.fallen<<','<<a.contained<<',';
        if(o.verify) out<<a.hash;
        out<<','<<a.submission<<','<<a.spacing<<'\n';
    }
}

void summarize(std::string_view label,const std::vector<Sample>& samples,bool active) {
    std::vector<double> frames,physics;
    double total=0;
    for(auto& a:samples) {
        if(active && !a.step.metrics.awake) continue;
        frames.push_back(a.frame);
        physics.push_back(a.step.physics_ms);
        total+=a.frame;
    }
    if(frames.empty()) return;
    std::cout<<label<<' '<<frames.size()<<" frames, "<<frames.size()*1000/total<<" FPS throughput";
    auto show=[](auto& v,double limit) {
        std::sort(v.begin(),v.end());
        auto at=[&](double q){return v[size_t(std::ceil(v.size()*q))-1];};
        std::cout<<at(.5)<<'/'<<at(.95)<<'/'<<at(.99)<<'/'<<v.back()<<" ms, "
                 <<std::count_if(v.begin(),v.end(),[&](double x){return x>limit;})<<" over "<<limit<<" ms";
    };
    std::cout<<", frame p50/95/99/max ";show(frames,budget);
    std::cout<<", physics ";show(physics,4.5);
    std::cout<<'\n';
}

int run(const Options& o) {
    Building kit;
    Scenery scene(kit);
    if(!o.skin.empty()) {
        auto changes=loadArtFile(scene,kit,o.skin);
        std::cout<<"Loaded "<<changes.triangles<<" triangles on "<<changes.parts<<" pieces\n";
    }
    Renderer renderer(scene,o.width,o.height,o.workers,o.pixels);
    Player player(kit,o.physics_workers);
    Pipeline pipeline(player);
    Display display(o);
    Session session;
    session.follow=!o.fixed;
    if(o.left) session.camera.yaw=-session.camera.yaw;
    session.hud.visible=o.hud;
    session.hud.muted=o.muted;
    auto paint=[&] {
        auto target=o.raw.empty()?display.target(renderer):std::span<Color>{};
        if(target.empty()) renderer.draw(pipeline.front(),session.camera,session.hud);
        else renderer.drawTo(target,pipeline.front(),session.camera,session.hud);
        return !target.empty();
    };
    std::ofstream raw,audio;
    if(!o.raw.empty()) { raw.open(o.raw,std::ios::binary);raw.exceptions(std::ios::badbit|std::ios::failbit); }
    if(!o.audio.empty()) { audio.open(o.audio,std::ios::binary);audio.exceptions(std::ios::badbit|std::ios::failbit); }
    Mixer mixer;
    Sounds displayed;
    std::vector<Sample> samples;
    if(o.bench) {
        samples.reserve(o.frames);
        for(int i=0;i<warmup;++i) {
            pipeline.begin(1,-1);
            display.present(renderer,paint());
            pipeline.finish();
        }
        pipeline.reset();
    }
    if(!o.plan.empty()) {
        pipeline.loadPlan(readPlan(o.plan));
        // Raw capture draws the previous completed snapshot, so the
        // last requested edit needs a following image to appear on screen.
        if(!o.raw.empty() && player.actions().back().tick>=std::uint64_t(o.frames-1))
            throw std::invalid_argument("Plan extends beyond recording. Increase --frames");
    }
    auto start=Clock::now(),last=start,fps_start=start,prior_submission=start;
    unsigned fps_count=0;
    double debt=0;
    int n=0;
    while(!session.quit && (!o.bench || n<o.frames)) {
        auto begin=Clock::now();
        double elapsed=ms(begin-last);
        last=begin;
        if(session.follow) session.camera.track(pipeline.front().fallen);
        else session.camera.shift=0;
        display.poll(session,kit,scene,renderer,pipeline,player,o.bench);
        if(session.quit) break;
        if(o.orbit) {
            // The camera can move during a benchmark or a recording.
            // All falling, fracture and scoring still use live physics.
            double phase=double(n)/std::max(1,o.frames-1);
            auto& v=session.camera;
            v.yaw=(o.left?-1.:1.)*(.72-.46*phase);
            v.pitch=.163+.093*phase+.063*pipeline.front().fallen;
            v.distance=37.5-4.8*phase;
        }
        if(o.mark) {
            session.hud.selected=n<=o.edit_at && n+30>=o.edit_at && o.scenario!=Target::None?
                                 target(kit,o.scenario):-1;
        }
        if(o.point) {
            session.hud.selected=player.pick(scene,View(session.camera,o.width,o.height),
                                             643.*o.width/1280.,541.*o.height/720.);
        }
        if(o.bench && n==o.edit_at && o.scenario!=Target::None) {
            const int id=target(kit,o.scenario);
            if(o.point && session.hud.selected!=id)
                throw std::runtime_error("pointer missed the marked pier");
            session.cuts.push_back(o.point?session.hud.selected:id);
        }
        int steps=1;
        if(!o.bench) {
            // Let the user inspect the intact model as long as needed. The
            // recorded simulation starts on the first cut, so replay never
            // makes the user sit through idle time at the start.
            bool idle=player.actions().empty() && session.cuts.empty();
            if(session.reset_clock || idle) debt=0;
            session.reset_clock=false;
            if(!session.hud.paused && !idle) debt+=elapsed*(session.hud.slow?.25:1.);
            // Center the 60 Hz sampling window. A little jitter around the
            // deadline used to alternate zero and double steps on a live cut.
            // Carry the signed remainder, including any multi-frame backlog.
            steps=session.hud.paused?0:int(std::clamp(debt/budget+.5,0.,6.));
            if(session.cuts.size()>1) steps=std::min(steps,1);
            debt-=steps*budget;
            if(!steps && (session.step || (!session.cuts.empty() && session.hud.paused))) steps=1;
        }
        if(steps) {
            int edit=-1;
            if(!session.cuts.empty()) {
                edit=session.cuts.front();
                session.cuts.pop_front();
            }
            pipeline.begin(steps,edit);
            session.step=false;
        }
        const auto before=Clock::now();
        bool direct=paint();
        const auto after=Clock::now();
        display.present(renderer,direct);
        auto shown=Clock::now();
        StepReport report;
        if(steps) {
            report=pipeline.finish();
            session.hud.edits=int(player.actions().size());
            session.hud.missed=int(player.missed());
            display.sound(report.sounds,session.hud.muted);
        }
        auto end=Clock::now();
        if(o.bench) {
            const auto& result=pipeline.front();
            Sample a{ms(end-begin),ms(after-before),ms(shown-after),elapsed,report,
                     renderer.timing(),0,result.fallen,result.contained};
            a.submission=ms(shown-start);
            a.spacing=n?ms(shown-prior_submission):0.;
            prior_submission=shown;
            // Deliberately outside the benchmark clock. Captures are offline
            // illustrations and cannot establish the renderer's frame rate.
            if(o.verify) a.hash=player.simulation().hash();
            if(raw.is_open()) raw.write(reinterpret_cast<const char*>(renderer.pixels().data()),
                                        std::streamsize(renderer.pixels().size_bytes()));
            if(audio.is_open()) {
                std::array<float,800> pcm;
                // The image is the previous complete simulation snapshot.
                mixer.render(displayed,pcm);
                displayed=report.sounds;
                audio.write(reinterpret_cast<const char*>(pcm.data()),sizeof(pcm));
            }
            samples.push_back(a);
        }
        ++fps_count;
        if(ms(end-fps_start)>=350) {
            session.hud.fps=fps_count*1000./ms(end-fps_start);
            fps_count=0;
            fps_start=end;
        }
        ++n;
        if(o.paced || !o.bench) {
            auto next=start+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(n*dt));
            if(!o.bench && end>next+std::chrono::milliseconds(100)) start+=end-next;
            else std::this_thread::sleep_until(next);
        }
    }
    if(o.bench && !samples.empty()) {
        double wall=ms(Clock::now()-start);
        writeCsv(o,samples);
        std::cout<<"CPU pixels "<<(renderer.acceleratedPixels()?"AVX2":"portable")<<", "
                 <<(o.raw.empty() && !display.target(renderer).empty()?"direct surface":"internal buffer")<<'\n';
        std::cout<<o.width<<'x'<<o.height<<"  render workers "<<o.workers<<"  physics workers "
                 <<o.physics_workers<<"  warmup "<<warmup<<"  steps "<<n<<"  discarded ticks 0"
                 <<"  elapsed "<<wall<<" ms, "<<n*1000/wall<<" presented or produced per second\n";
        summarize("all",samples,false);
        summarize("active",samples,true);
        auto& state=pipeline.front();
        std::cout<<"Drop "<<state.fallen*100<<"%, inside zone "<<state.contained*100<<"%, sleeping "
                 <<state.sleeping<<'/'<<state.loose<<'\n';
        if(!o.plan.empty())
            std::cout<<"Missed cuts "<<player.missed()<<", pending cuts "<<player.pending()<<'\n';
    }
    return o.bench && n!=o.frames?1:0;
}
} // namespace
} // namespace voxics::game

int main(int argc,char** argv) try {
    if(argc==2 && std::string_view(argv[1])=="--help") {
        std::cout<<"voxics_collapse [--bench [--window] [--paced] [--scenario pier|corner|bay|trim|none]\n"
                    "  [--edit-at TICK] [--frames COUNT] [--csv FILE] [--verify] [--raw FILE] [--audio FILE]\n"
                    "  [[--orbit] [--mark] | --pointer]] [--plan FILE.yard] [--left] [--fixed-camera] [--skin FILE.obj]\n"
                    "  [--width PX] [--height PX] [--physics-workers N] [--render-workers N] [--portable] [--no-hud] [--mute]\n";
        return 0;
    }
    return voxics::game::run(voxics::game::options(argc,argv));
} catch(const std::exception& e) {
    std::cerr<<"Voxics: "<<e.what()<<'\n';
    return 1;
}
