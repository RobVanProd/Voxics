#include "pipeline.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>

#ifdef VOXICS_DESKTOP
#include "gl.hpp"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif
#endif

namespace voxics::millgame {
namespace {
using Clock=std::chrono::steady_clock;
using Time=Clock::time_point;
double ms(Time a,Time b) {return std::chrono::duration<double,std::milli>(b-a).count();}
constexpr double budget=1000./60;
constexpr int warm=60;
struct Options {
    int w=1280,h=720,frames=2220;
    unsigned draw=3,physics=2;
    bool prepareReleases=true,glass=false;
    bool bench{},demo{},headless{},bare{},paced{},hash{},orbit{},none{},direct{},gl{};
    std::string csv,raw,plan;
};
Options parse(int argc,char** argv) {
    Options o;
    for(int i=1;i<argc;++i) {
        std::string arg=argv[i];
        auto value=[&] {
            if(++i>=argc) throw std::invalid_argument("missing value for "+arg);
            return std::string(argv[i]);
        };
        auto number=[&](int a,int b){
            auto s=value();
            int v;
            auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),v);
            if(e!=std::errc{}||p!=s.data()+s.size()||v<a||v>b)
                throw std::invalid_argument("invalid value for "+arg);
            return v;
        };
        if(arg=="--bench") o.bench=true;
        else if(arg=="--demo") o.demo=true;
        else if(arg=="--none") o.none=true;
        else if(arg=="--headless") o.headless=true;
        else if(arg=="--gl") o.gl=true;
        else if(arg=="--no-hud") o.bare=true;
        else if(arg=="--paced") o.paced=true;
        else if(arg=="--direct") o.direct=true;
        else if(arg=="--no-prepare") o.prepareReleases=false;
        else if(arg=="--glass") o.glass=true;
        else if(arg=="--verify") o.hash=true;
        else if(arg=="--orbit") o.orbit=true;
        else if(arg=="--frames") o.frames=number(1,216000);
        else if(arg=="--width") o.w=number(320,4096);
        else if(arg=="--height") o.h=number(180,4096);
        else if(arg=="--workers") o.draw=number(1,32);
        else if(arg=="--physics-workers") o.physics=number(1,32);
        else if(arg=="--csv") o.csv=value();
        else if(arg=="--raw") o.raw=value();
        else if(arg=="--plan") o.plan=value();
        else if(arg=="--help"||arg=="-h") {
            std::cout<<"Voxics / The Mill\n"
                        "  --demo | --plan file.mill    Play a sequence or click to cut\n"
#ifdef VOXICS_DESKTOP
                        "  --gl    Draw immutable panels and chips using OpenGL 3.3\n"
#endif
                        "  --width N --height N --workers N --physics-workers N --no-hud\n"
                        "  --direct    Paint each completed tick without overlapping physics\n"
                        "  --no-prepare    Build release products only when the split occurs\n"
                        "  --glass    Brittle glass: panes shatter whole into shards\n"
                        "  --bench [--headless] [--none] [--orbit] [--paced] [--verify]\n"
                        "          [--frames N] [--csv path] [--raw path-or-dash]\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown option "+arg);
    }
#ifndef VOXICS_DESKTOP
    o.bench=o.headless=true;
#endif
    if(o.gl && o.headless) throw std::invalid_argument("--gl needs a desktop window");
    if(o.none && (!o.plan.empty()||o.demo)) throw std::invalid_argument("conflicting mill plans");
    if(!o.bench && (o.headless||!o.csv.empty()||!o.raw.empty()||o.hash||o.orbit||o.none))
        throw std::invalid_argument("capture and profiling options require --bench");
    return o;
}
Tape readFile(const std::string& path) {
    std::filesystem::path source(std::u8string(path.begin(),path.end()));
    std::ifstream in(source,std::ios::ate|std::ios::binary);
    auto size=in.tellg();
    if(size<0 || size>1024*1024) throw std::invalid_argument("unreadable take");
    std::string text(size_t(size),'\0');
    in.seekg(0);
    if(!in.read(text.data(),size)) throw std::invalid_argument("read failed");
    return parseTape(text);
}

struct Window {
    int w,h;
    std::vector<Color> storage;
    std::span<Color> pixels;
#ifdef VOXICS_DESKTOP
    SDL_Window* window{};
    SDL_Surface* surface{};
    std::unique_ptr<GlScene> gpu;
    bool direct{};
#endif
    explicit Window(const Options& o):w(o.w),h(o.h),storage(w*h),pixels(storage) {
#ifdef VOXICS_DESKTOP
        if(o.headless) return;
        SDL_SetMainReady();
        SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION,"0");
        if(SDL_Init(SDL_INIT_VIDEO)!=0) throw std::runtime_error(SDL_GetError());
        if(o.gl) GlScene::configure();
        window=SDL_CreateWindow("Voxics / The Mill",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                                w,h,o.gl?SDL_WINDOW_OPENGL:0);
        if(!window) throw std::runtime_error(SDL_GetError());
        if(o.gl) {
            try {gpu=std::make_unique<GlScene>(window,w,h,o.hash);}
            catch(...) {SDL_DestroyWindow(window);SDL_Quit();throw;}
            return;
        }
        surface=SDL_GetWindowSurface(window);
        if(!surface) throw std::runtime_error(SDL_GetError());
        auto format=surface->format->format;
        direct=!SDL_MUSTLOCK(surface) && format==SDL_PIXELFORMAT_RGB888 && surface->pitch==4*w &&
               surface->w==w && surface->h==h;
        std::cerr<<"SDL "<<SDL_GetCurrentVideoDriver()<<" "<<SDL_GetPixelFormatName(format)
                 <<(direct?" direct":" copy")<<'\n';
#endif
    }
    ~Window() {
#ifdef VOXICS_DESKTOP
        gpu.reset();
        if(window) {SDL_DestroyWindow(window);SDL_Quit();}
#endif
    }
    void begin() {
#ifdef VOXICS_DESKTOP
        if(window && direct) pixels={static_cast<Color*>(surface->pixels),size_t(w)*h};
#endif
    }
    void show() {
#ifdef VOXICS_DESKTOP
        if(!window) return;
        if(gpu) {gpu->show();return;}
        if(!direct) {
            if(SDL_MUSTLOCK(surface) && SDL_LockSurface(surface)) throw std::runtime_error(SDL_GetError());
            int result=SDL_ConvertPixels(w,h,SDL_PIXELFORMAT_RGB888,pixels.data(),4*w,
                                         surface->format->format,surface->pixels,surface->pitch);
            if(SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
            if(result) throw std::runtime_error(SDL_GetError());
        }
        if(SDL_UpdateWindowSurface(window)) throw std::runtime_error(SDL_GetError());
#endif
    }
};

struct Input {
    Controls ui;
    std::deque<Edit> cuts;
    int x=-1,y=-1,button{},x0{},y0{};
    bool quit{},step{},restart{},drag{};
    Time clear{};
    void notice(std::string s) {
        ui.notice=std::move(s);
        clear=Clock::now()+std::chrono::seconds(2);
    }
    void load(Player& player,Pipeline& pipe,Tape take) {
        ui.demo=!take.empty();
        ui.planned=int(take.size());
        player.reset(std::move(take));
        pipe.sync();
        cuts.clear();
        ui.edits=ui.misses=0;
        ui.paused=ui.slow=ui.help=false;
        ui.notice.clear();
        restart=true;
    }
#ifdef VOXICS_DESKTOP
    void save(const Tape& tape) {
        if(tape.empty()) {notice("NO CUTS YET");return;}
        char* dir=SDL_GetBasePath();
        if(!dir) {notice("SAVE FAILED");return;}
        std::string_view nameBytes=dir;
        std::filesystem::path path(std::u8string(nameBytes.begin(),nameBytes.end()));
        SDL_free(dir);
        auto text=writeTape(tape);
        for(int i=1;i<=9999;++i) {
            auto name="Mill-"+std::to_string(i)+".mill";
            auto target=path/name;
#ifdef _WIN32
            int fd=_wopen(target.c_str(),_O_BINARY|_O_CREAT|_O_EXCL|_O_WRONLY,_S_IREAD|_S_IWRITE);
            if(fd<0 && errno==EEXIST) continue;
            auto f=fd<0?nullptr:_fdopen(fd,"wb");
            if(fd>=0 && !f) _close(fd);
#else
            auto f=std::fopen(target.c_str(),"wbx");
            if(!f && errno==EEXIST) continue;
#endif
            if(!f) break;
            bool ok=std::fwrite(text.data(),1,text.size(),f)==text.size();
            if(std::fclose(f)==0 && ok) {
                notice("SAVED MILL-"+std::to_string(i)+".MILL");
                return;
            }
            std::error_code ec;
            std::filesystem::remove(target,ec);
            break;
        }
        notice("SAVE FAILED");
    }
    void action(Tool tool,Player& p,Pipeline& pipe) {
        switch(tool) {
            case Tool::Larger:ui.scale(1);break;
            case Tool::Smaller:ui.scale(-1);break;
            case Tool::Pause:ui.paused=!ui.paused;break;
            case Tool::Slow:ui.slow=!ui.slow;break;
            case Tool::Replay:
                if(!p.actions().empty()) load(p,pipe,p.actions());
                else notice("NO CUTS YET");
                break;
            case Tool::Demo:load(p,pipe,demonstration());ui.home();break;
            case Tool::Reset:load(p,pipe,{});break;
            case Tool::Help:ui.help=!ui.help;ui.visible=true;break;
            default:break;
        }
    }
    void events(const Options& o,Player& player,Pipeline& pipe) {
        if(o.headless) return;
        if(!ui.notice.empty() && Clock::now()>clear) ui.notice.clear();
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) {quit=true;break;}
            if(event.type==SDL_DROPFILE) {
                std::string file=event.drop.file?event.drop.file:"";
                SDL_free(event.drop.file);
                if(!o.bench) {
                    try {load(player,pipe,readFile(file));notice("TAKE LOADED");}
                    catch(const std::invalid_argument&) {notice("INVALID TAKE");}
                }
            }
            if(event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE) {
                if(ui.help) ui.help=false;
                else quit=true;
                continue;
            }
            if(o.bench) continue;
            if(event.type==SDL_KEYDOWN && !event.key.repeat) {
                auto key=event.key.keysym.sym;
                auto use=[&](Tool t){action(t,player,pipe);};
                switch(key) {
                    case SDLK_EQUALS:case SDLK_KP_PLUS:case SDLK_RIGHTBRACKET:use(Tool::Larger);break;
                    case SDLK_MINUS:case SDLK_KP_MINUS:case SDLK_LEFTBRACKET:use(Tool::Smaller);break;
                    case SDLK_1:ui.radius=.45;break;
                    case SDLK_2:ui.radius=1.2;break;
                    case SDLK_3:ui.radius=2.25;break;
                    case SDLK_4:ui.radius=3.4;break;
                    case SDLK_PERIOD:ui.paused=true;step=true;break;
                    case SDLK_r:use(Tool::Reset);break;
                    case SDLK_t:use(Tool::Replay);break;
                    case SDLK_d:use(Tool::Demo);break;
                    case SDLK_s:use(Tool::Slow);break;
                    case SDLK_k:save(player.actions());break;
                    case SDLK_SPACE:use(Tool::Pause);break;
                    case SDLK_h:ui.visible=!ui.visible;ui.help=false;break;
                    case SDLK_SLASH:case SDLK_F1:use(Tool::Help);break;
                    case SDLK_f:ui.home();break;
                    default:break;
                }
            }
            if(event.type==SDL_MOUSEWHEEL) {
                if(SDL_GetModState()&KMOD_SHIFT) ui.scale(event.wheel.y);
                else ui.zoom(event.wheel.y);
            }
            if(event.type==SDL_MOUSEBUTTONDOWN && !button) {
                button=event.button.button;
                x=x0=event.button.x;y=y0=event.button.y;
                drag=false;
            }
            if(event.type==SDL_MOUSEMOTION) {
                auto& m=event.motion;
                x=m.x;y=m.y;
                if(button && std::abs(x-x0)+std::abs(y-y0)>4) drag=true;
                if(button && drag) {
                    if(button==SDL_BUTTON_MIDDLE) ui.pan(m.xrel,m.yrel,o.h);
                    else ui.orbit(m.xrel,m.yrel);
                }
            }
            if(event.type==SDL_MOUSEBUTTONUP && event.button.button==button) {
                x=event.button.x;y=event.button.y;
                if(!drag && button==SDL_BUTTON_LEFT) {
                    auto t=ui.visible?toolAt(x,y,o.w,o.h):Tool::None;
                    if(ui.help) ui.help=false;
                    else if(t!=Tool::None) action(t,player,pipe);
                    else {
                        ui.aim(pipe.frame(),x,y,o.w,o.h);
                        if(ui.hit.valid) {cuts.push_back(ui.hit.brush(ui.radius));ui.demo=false;}
                    }
                }
                button=0;
            }
            if(event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_LEAVE && !button)
                x=y=-1;
        }
    }
#endif
};


struct Sample {
    double frame,render,present,submitted,begin,commit;
    Step step;
    Timings draw;
    std::uint64_t hash,revision,paintedTick,paintedRevision,poseTick;
};
void output(const std::vector<Sample>& data,const Options& o,double elapsed) {
    std::cerr<<o.w<<'x'<<o.h;
    if(o.gl) std::cerr<<" GL with finish, physics workers "<<o.physics;
    else std::cerr<<" workers "<<o.draw<<'+'<<o.physics;
    std::cerr<<(o.direct?" direct":" before motion")<<" warmup "<<warm
             <<" steps "<<data.size()<<" discarded 0 elapsed "<<elapsed<<" ms\n";
    auto report=[](const char* name,auto& v,double limit) {
        if(v.empty()) return;
        std::sort(v.begin(),v.end());
        auto q=[&](double p){return v[size_t(std::ceil(v.size()*p))-1];};
        std::cerr<<"  "<<name<<" median "<<q(.5)<<" p95 "<<q(.95)<<" p99 "<<q(.99)
                 <<" max "<<v.back()<<" above "<<limit<<" ms "
                 <<std::count_if(v.begin(),v.end(),[&](double x){return x>limit;})<<'\n';
    };
    auto summarize=[&](std::span<const Sample> rows,const char* label,bool motion=false) {
        std::vector<double> total,physics,render;
        double sum=0;
        for(auto& f:rows) if(!motion || f.step.metrics.awake) {
            total.push_back(f.frame);
            sum+=f.frame;
            physics.push_back(f.step.physics);
            render.push_back(f.render);
        }
        if(total.empty()) return;
        std::cerr<<label<<' '<<total.size()<<" samples at "
                 <<total.size()*1000/sum<<" work fps\n";
        report("whole",total,budget);report("physics",physics,4.5);report("render",render,budget);
    };
    summarize(data,"all");
    summarize(data,"moving",true);
    // The most expensive five seconds of a player's own take need not
    // coincide with the main release in the demonstration.
    constexpr size_t window=300;
    size_t first=0,peak=0,revision=0;
    double sum=0,worst=0;
    std::vector<double> ready,commit,submit,frame;
    for(size_t i=0;i<data.size();++i) {
        auto& row=data[i];
        sum+=row.frame;
        if(i>=window) sum-=data[i-window].frame;
        if(i+1>=window && sum>worst) {
            first=i+1-window;
            worst=sum;
        }
        auto& m=row.step.metrics;
        if(m.transfers) {
            revision=i+1;
            if(m.transfers>data[peak].step.metrics.transfers) peak=i;
            ready.push_back(m.ready_ms);
            commit.push_back(row.commit);
            submit.push_back(row.submitted-row.begin);
            frame.push_back(row.frame);
        }
        if(row.revision!=revision || row.paintedRevision!=revision || row.paintedTick!=i+1)
            throw std::logic_error("benchmark displayed a stale material revision at tick "+std::to_string(i+1));
    }
    if(data.size()>=window) {
        std::cerr<<"slowest window ticks "<<first+1<<'-'<<first+window<<"\n";
        summarize(std::span(data).subspan(first,window),"window");
    }
    std::cerr<<"material updates "<<ready.size()<<'\n';
    if(!ready.empty()) {
        report("step to ready",ready,budget);
        report("frame to commit",commit,budget);
        report("frame to submission",submit,budget);
        report("changed frame",frame,budget);
        auto& row=data[peak];
        std::cerr<<"largest transfer tick "<<peak+1<<" cells "<<row.step.metrics.transfers
                 <<" commit "<<row.commit<<" submit "<<row.submitted-row.begin
                 <<" whole "<<row.frame<<" ms\n";
    }
    if(o.csv.empty()) return;
    std::ofstream out(o.csv);
    out.precision(12);
    out<<"tick,frame_ms,physics_ms,snapshot_ms,render_ms,present_ms,submitted_ms,"
         "edit_ms,structure_ms,mesh_ms,collision_ms,solve_ms,chips_ms,projection_ms,shadow_ms,"
         "paint_ms,light_ms,dust_ms,cut,crushed,shed,released,fractures,broken,bodies,awake,"
         "chips,fixed,detached,grains,patches,queries,witnesses,rubble_hits,impacts,overlap_mm,"
         "travel,speed,stress,drop,polygons,casters,substeps,retries,active_chips,transfers,rebuilt_cells,"
         "rebuilt_tiles,new_boxes,new_panels,ownership_ms,ready_ms,tree_ms,tree_caller_cpu_ms,"
         "begin_ms,world_revision,painted_tick,painted_revision,pose_tick,early_render_ms,"
         "surfaces_ms,commit_wait_ms,frame_to_commit_ms,prepare_ms,prepared_cells,reused_cells,hash\n";
    int tick=0;
    for(auto& row:data) {
        auto& s=row.step;
        auto& m=s.metrics;
        auto& v=row.draw;
        out<<++tick<<','<<row.frame<<','<<s.physics<<','<<s.snapshot<<','<<row.render<<','<<row.present
           <<','<<row.submitted<<','<<m.edit_ms<<','<<m.structure_ms<<','<<m.build_ms<<','<<m.collision_ms
           <<','<<m.solve_ms<<','<<m.chips_ms<<','<<v.project<<','<<v.shadow<<','<<v.paint<<','<<v.light
           <<','<<v.dust<<','<<m.removed<<','<<m.crushed<<','<<m.shed<<','<<m.released<<','<<m.fractures
           <<','<<m.bonds_failed<<','<<m.bodies<<','<<m.awake<<','<<m.debris<<','<<m.fixed<<','<<m.detached
           <<','<<m.grains<<','<<m.patches<<','<<m.pairs<<','<<m.witnesses<<','<<m.rubble_hits
           <<','<<m.impacts<<','<<m.overlap*1000<<','<<m.travel<<','<<m.max_speed<<','<<m.stress
           <<','<<m.vertical_loss<<','<<v.faces<<','<<v.casters<<','<<m.substeps<<','<<m.retries<<','
           <<m.active_chips<<','<<m.transfers<<','<<m.rebuilt_cells<<','<<m.rebuilt_tiles<<','
           <<m.new_boxes<<','<<m.new_panels<<','<<m.ownership_ms<<','<<m.ready_ms<<','<<m.tree_ms<<','<<m.tree_caller_cpu_ms<<','
           <<row.begin<<','<<row.revision<<','<<row.paintedTick<<','<<row.paintedRevision<<','<<row.poseTick<<','
           <<v.early<<','<<m.surfaces_ms<<','<<v.wait<<','<<row.commit<<','
           <<m.prepare_ms<<','<<m.prepared_cells<<','<<m.reused_cells<<',';
        if(o.hash) out<<row.hash;
        out<<'\n';
    }
    out.close();
    if(!out) throw std::runtime_error("mill CSV write failed");
}
int run(const Options& o) {
    Site site;
    Window window(o);
    std::unique_ptr<Renderer> renderer;
    if(!o.gl) renderer=std::make_unique<Renderer>(o.w,o.h,o.draw);
    Player player(site,o.physics,o.prepareReleases,o.glass);
    Pipeline pipe(player);
    Input in;
    auto& ui=in.ui;
    ui.visible=!o.bare;
    std::ofstream raw;
    if(!o.raw.empty() && o.raw!="-") {
        raw.open(o.raw,std::ios::binary);
        if(!raw) throw std::runtime_error("cannot open raw file");
    }
#ifdef _WIN32
    if(o.raw=="-") _setmode(_fileno(stdout),_O_BINARY);
#endif
    auto paint=[&](const Frame& frame,bool staged=false) {
        window.begin();
        std::function<void()> wait;
        if(staged) wait=[&] {
            if(&pipe.published()!=&frame) throw std::logic_error("changed surface snapshot");
        };
#ifdef VOXICS_DESKTOP
        if(window.gpu) return window.gpu->draw(frame,ui,window.pixels,wait,o.bench);
#endif
        auto v=renderer->draw(frame,ui.camera,window.pixels,wait,[&]{return pipe.awaitingIndex();});
        overlay(window.pixels,o.w,o.h,frame,ui);
        return v;
    };
    if(o.bench) for(int i=0;i<warm;++i) {
        pipe.begin(1,{},!o.direct);
        if(o.direct) pipe.finish();
        paint(o.direct?pipe.frame():pipe.published());
        window.show();
        if(!o.direct) pipe.finish();
    }
    if(!o.plan.empty()) in.load(player,pipe,readFile(o.plan));
    else if(o.bench||o.demo) in.load(player,pipe,o.none?Tape{}:demonstration());

    int n=0;
    std::vector<Sample> data;
    if(o.bench) data.reserve(o.frames);
    Time start=Clock::now(),last=start,clock=start,deadline=start;
    const auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(tickTime));
    double debt=0;
    int count=0;
    while(!in.quit && (!o.bench || n<o.frames)) {
        auto begin=Clock::now();
        double dt=ms(last,begin);
        last=begin;
#ifdef VOXICS_DESKTOP
        in.events(o,player,pipe);
        if(in.quit) break;
#endif
        if(o.bench) {
            if(o.orbit) ui.camera.yaw=.72+n*.0029;
            in.x=o.w/2;in.y=o.h/2;
        }
        int steps=1;
        if(!o.bench) {
            bool idle=in.cuts.empty() && player.actions().empty();
            if(in.restart || idle) debt=0;
            if(!idle && !in.restart && !ui.paused) debt+=dt*(ui.slow?.25:1.);
            in.restart=false;
            steps=ui.paused?0:int(std::clamp(debt/budget+.5,0.,6.));
            if(in.cuts.size()>1) steps=std::min(steps,1);
            if(!ui.paused && !in.cuts.empty()) steps=std::max(steps,1);
            debt-=steps*budget;
            if(!steps && (in.step || (ui.paused && !in.cuts.empty()))) steps=1;
            in.step=false;
        }
        // Both paths paint this update. For explicit single steps
        // include the integrated motion too.
        bool direct=o.direct || (!o.bench && ui.paused);
        if(!steps && ui.paused && pipe.frame().poseTick!=pipe.frame().tick) pipe.sync();
        Step result{};
        Time committed=begin;
        auto finish=[&] {
            result=pipe.finish(&committed);
            ui.edits=player.played();
            ui.misses+=result.misses;
            ui.demo=player.pending();
        };
        if(steps) {
            std::optional<Edit> edit;
            if(!in.cuts.empty()) {edit=in.cuts.front();in.cuts.pop_front();}
            pipe.begin(steps,edit,!direct);
            if(direct) finish();
            else if(renderer) {
                if(auto chips=pipe.fragments();!chips.empty())
                    renderer->prepare(chips,ui.camera,[&]{return pipe.building();});
            }
        }
        const auto& view=steps && !direct?pipe.surfaces():pipe.frame();
        if(steps && !direct) {
            // The edit cursor is final before publication. Integration
            // touches only the world, while the HUD reads the tape.
            ui.edits=player.played();
            ui.demo=player.pending();
        }
        ui.aim(view,in.x,in.y,o.w,o.h);
        auto paintedTick=view.tick,paintedRevision=view.revision,poseTick=view.poseTick;
        auto before=Clock::now();
        auto timing=paint(view,steps && !direct);
        auto after=Clock::now();
        if(!o.raw.empty()) {
#ifdef VOXICS_DESKTOP
            if(window.gpu) window.gpu->read(window.pixels);
#endif
            auto& s=o.raw=="-"?std::cout:raw;
            s.write(reinterpret_cast<const char*>(window.pixels.data()),o.w*o.h*4);
            if(!s) throw std::runtime_error("failed writing raw frame");
        }
        window.show();
        auto shown=Clock::now();
        if(steps && !direct) finish();
        auto stop=Clock::now();
        if(o.bench) data.push_back({ms(begin,stop),ms(before,after)+timing.early,ms(after,shown),ms(start,shown),
                                    ms(start,begin),ms(begin,committed),result,timing,o.hash?player.simulation().hash():0,
                                    pipe.frame().revision,paintedTick,paintedRevision,poseTick});
        ++n;
        if(++count>=20) {
            if(o.raw.empty()) ui.fps=count*1000/std::max(1.,ms(clock,stop));
            clock=stop;count=0;
        }
        if(!o.bench || o.paced) {
            // Keep the cadence after a late frame. The interactive
            // accumulator above still repays all outstanding world time.
            deadline+=period;
            if(!o.bench) deadline=std::max(deadline,begin-period);
            std::this_thread::sleep_until(deadline);
        }
    }
    if(o.bench) {
        output(data,o,ms(start,Clock::now()));
        std::cerr<<"tick "<<player.simulation().tick()<<" hash "<<player.simulation().hash()
                 <<" edits "<<player.played()<<" missed "<<ui.misses<<" pending "
                 <<player.actions().size()-player.played()<<'\n';
    }
    return o.bench && n!=o.frames?1:0;
}
} // namespace
} // namespace voxics::millgame

int main(int argc,char** argv) {
    try {
        return voxics::millgame::run(voxics::millgame::parse(argc,argv));
    } catch(const std::exception& e) {
        std::cerr<<"The Mill / "<<e.what()<<'\n';
        return 1;
    }
}
