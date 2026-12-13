#include "game.hpp"
#include "voxics/lab/publish/capture.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>

namespace {
namespace pub=voxics::lab::publish;
namespace game=voxics::millgame;
namespace mill=voxics::lab::mill;
namespace fs=std::filesystem;

void require(bool ok,const std::string& why) {
    if(!ok) throw std::runtime_error(why);
}
struct Options {
    std::string record,replay,plan,receipt,expect,csv;
    int workers=2,ticks=2700,repeat=1;
    bool audit=false;
};

Options options(int argc,char** argv) {
    Options o;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        auto arg=[&]() {
            require(++i<argc && *argv[i],"missing value for "+a);
            return std::string(argv[i]);
        };
        auto count=[&](int limit) {
            auto word=arg();
            int n;
            auto [end,err]=std::from_chars(word.data(),word.data()+word.size(),n);
            require(err==std::errc{} && end==word.data()+word.size() && n>0 && n<=limit,"bad "+a);
            return n;
        };
        if(a=="--workers") o.workers=count(32);
        else if(a=="--repeat") o.repeat=count(10000);
        else if(a=="--ticks") o.ticks=count(216000);
        else if(a=="--record") o.record=arg();
        else if(a=="--replay") o.replay=arg();
        else if(a=="--plan") o.plan=arg();
        else if(a=="--receipt") o.receipt=arg();
        else if(a=="--expect") o.expect=arg();
        else if(a=="--csv") o.csv=arg();
        else if(a=="--audit") o.audit=true;
        else if(a=="--help" || a=="-h") {
            std::cout<<"mill_events --record path [--plan file.mill] [--ticks N] [--receipt path]\n"
                       "mill_events --replay path [--repeat N] [--audit] [--expect path] [--csv path]\n"
                       "  --workers N    total CPU lanes including the caller (default 2)\n"
                       "  --receipt path writes one independent receipt per revision\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown option "+a);
    }
    require(o.record.empty()!=o.replay.empty(),"choose --record or --replay");
    if(o.record.empty()) require(o.plan.empty() && o.ticks==2700,"--plan and --ticks require --record");
    else require(!o.audit && o.repeat==1 && o.expect.empty() && o.csv.empty(),"invalid recording flags");
    std::vector<std::string> names;
    for(auto& s:{o.record,o.replay,o.plan,o.receipt,o.expect,o.csv}) if(!s.empty()) {
        for(auto& t:names) require(fs::weakly_canonical(s)!=fs::weakly_canonical(t) &&
            !(fs::exists(s) && fs::exists(t) && fs::equivalent(s,t)),"file paths must be distinct");
        names.push_back(s);
    }
    return o;
}
std::ofstream output(const std::string& path) {
    std::ofstream f;
    if(!path.empty()) {
        f.exceptions(std::ios::failbit|std::ios::badbit);
        f.open(path,std::ios::binary);
    }
    return f;
}

// Receipts are never consulted by the builder. Hash fields in a defined
// order, without padding or pointer identity. The poses and contacts are
// compared separately by the simulation reference probe.
struct Hash {
    std::uint64_t h=14695981039346656037ull;
    void put(std::uint64_t n) {h=(h^n)*1099511628211ull;}
    void real(double x) {put(std::bit_cast<std::uint64_t>(x));}
    void vec(voxics::Vec3 p) {real(p.x);real(p.y);real(p.z);}
};
struct Digest {
    Hash owner,solid,face,stock;
    template<class Material> void shape(int id,const pub::Skin<Material>& s) {
        solid.put(id);solid.put(s.count);solid.real(s.mass);solid.vec(s.center);
        solid.vec(s.bounds.min);solid.vec(s.bounds.max);solid.real(s.radius);
        for(auto x:s.inertia.a) solid.real(x);
        for(auto x:s.inverse.a) solid.real(x);
        solid.put(s.solids.size());
        for(auto& b:s.solids) {solid.vec(b.center);solid.vec(b.half);}
        face.put(id);face.put(s.panels.size());
        for(auto& f:s.panels) {
            face.put(f.origin.x);face.put(f.origin.y);face.put(f.origin.z);
            face.put(f.normal);face.put(f.width);face.put(f.height);
            face.put(std::uint64_t(f.material));face.put(f.scar);
        }
    }
    void secondary(int id,int parent,int cause,int n) {
        stock.put(id);stock.put(parent);stock.put(cause);stock.put(n);
    }
    void cell(int c,int tag,int id) {
        owner.put(c);owner.put(tag);owner.put(id);
    }
    std::string line(std::uint64_t revision,const pub::Balance& bins) {
        for(auto& row:bins) for(auto n:row) stock.put(n);
        std::ostringstream result;
        result<<revision<<' '<<owner.h<<' '<<solid.h<<' '<<face.h<<' '<<stock.h;
        return result.str();
    }
};

std::string digest(const pub::Volume& v) {
    Digest d;
    for(auto& g:v.tiles()) if(g) d.shape(0,*g);
    for(auto& [id,p]:v.members()) d.shape(id,*p->skin);
    auto tags=v.materials();
    auto owners=v.owners();
    for(int c=0;c<int(tags.size());++c) if(tags[c]) d.cell(c,tags[c],owners[c]);
    for(auto& [id,s]:v.secondary()) d.secondary(id,s.parent,s.cause,s.count);
    return d.line(v.revision(),v.inventory());
}
std::string digest(const mill::Site& site,const mill::World& world,
                   const mill::Frame& f,std::span<const int> owners) {
    Digest d;
    for(auto& p:f.parts) d.shape(p.id,*p.skin);
    for(auto c:site.cells) d.cell(c,int(site[c].material),owners[c]);
    for(int i=int(f.chips.size());i>0;--i) {
        auto g=world.fragment(i-1);
        d.secondary(-1-i,g.parent,int(g.origin),g.count);
    }
    pub::Balance counts{};
    for(std::size_t i=0;i<f.inventory.size();++i) {
        auto& a=f.inventory[i];
        counts[i]={a.fixed,a.rigid,a.chips[0],a.chips[1],a.chips[2],a.chips[3]};
    }
    return d.line(f.revision,counts);
}

void record(const Options& o) {
    mill::Site site;
    game::Player player(site,o.workers);
    if(o.plan.empty()) player.reset(game::demonstration());
    else {
        std::ifstream input(o.plan);
        require(input && fs::file_size(o.plan)<=1048576,"cannot read plan");
        player.reset(game::parseTape(std::string(std::istreambuf_iterator<char>(input),{})));
    }
    const auto& world=player.simulation();
    mill::Frame f;
    world.capture(f);
    pub::Initial data;
    data.layout={{mill::sx,mill::sy,mill::sz},mill::index(0),mill::pitch};
    for(auto c:site.cells) {
        int tag=int(site[c].material);
        data.layout.mass[tag]=mill::properties(site[c].material).mass;
        auto& runs=data.sources;
        if(!runs.empty() && runs.back().tag==tag && runs.back().first+runs.back().length==c)
            ++runs.back().length;
        else runs.push_back({c,1,tag,0});
    }
    auto file=output(o.record),proof=output(o.receipt);
    pub::writeInitial(file,data);
    std::vector<int> previous(world.owners().begin(),world.owners().end());
    std::vector<int> chip(mill::capacity,-1);
    if(proof.is_open()) proof<<digest(site,world,f,previous)<<'\n';
    std::size_t claimed=0;
    int events=0;
    std::uint64_t revision=0;
    for(int tick=0;tick<o.ticks;++tick) {
        auto step=player.advance(1,{},f);
        if(!step.metrics.transfers) continue;
        pub::Event event{revision,f.revision,{}};
        for(auto [c,i]:world.contributions().subspan(claimed)) chip[c]=i;
        claimed=world.contributions().size();
        auto& runs=event.runs;
        auto owner=world.owners();
        int moves=0;
        for(int c:site.cells) {
            int from=previous[c],to=owner[c]<0?-2-chip[c]:owner[c];
            if(from==to) continue;
            require(from>=0 && to!=-1,"missing source or chip");
            int kind=to<0?int(world.fragment(chip[c]).origin):0;
            if(!runs.empty() && runs.back().first+runs.back().length==c &&
               runs.back().from==from && runs.back().to==to) ++runs.back().length;
            else runs.push_back({c,1,from,to,kind});
            previous[c]=to;
            ++moves;
        }
        require(moves==step.metrics.transfers && event.revision==world.tick(),"bad live transfer count");
        pub::writeEvent(file,event);
        revision=event.revision;
        if(proof.is_open()) proof<<digest(site,world,f,previous)<<'\n';
        ++events;
    }
    pub::writeEnd(file,revision);
    file.close();
    if(proof.is_open()) proof.close();
    std::cout<<"Recorded "<<events<<" events from "<<o.ticks<<" ticks and "<<site.cells.size()
             <<" sources. Last revision "<<revision<<", world hash "<<world.hash()<<'\n';
}

void replay(const Options& o) {
    using Clock=std::chrono::steady_clock;
    auto csv=output(o.csv),proof=output(o.receipt);
    if(csv.is_open()) csv<<"trial,revision,runs,transfers,dirty_tiles,dirty_members,cells,boxes,panels,"
                            "ownership_ms,products_ms,index_ms,total_ms,members,secondary\n";
    std::vector<double> samples;
    for(int trial=1;trial<=o.repeat;++trial) {
        std::ifstream file(o.replay,std::ios::binary);
        require(file.is_open(),"cannot open capture");
        auto data=pub::readInitial(file);
        pub::Volume v(data.layout,data.sources,o.workers);
        std::ifstream expected;
        if(!o.expect.empty()) {
            expected.open(o.expect);
            require(expected.is_open(),"cannot open receipts");
        }
        auto verify=[&] {
            if(o.audit) pub::audit(v);
            bool write=trial==1 && proof.is_open();
            if(!write && !expected.is_open()) return;
            auto row=digest(v);
            if(write) proof<<row<<'\n';
            if(expected.is_open()) {
                std::string wanted;
                if(!std::getline(expected,wanted) || wanted!=row)
                    throw std::runtime_error("receipt mismatch at revision "+std::to_string(v.revision())+
                                             "\nactual "+row+"\nexpected "+wanted);
            }
        };
        verify();
        pub::Event event{};
        while(pub::readEvent(file,event,v.revision(),data.layout.capacity())) {
            auto start=Clock::now();
            auto p=v.apply(event);
            double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            samples.push_back(ms);
            if(csv.is_open()) {
                auto r=p.rebuilt;
                csv<<trial<<','<<v.revision()<<','<<event.runs.size()<<','<<p.transfers<<','
                   <<p.dirtyTiles<<','<<p.dirtyMembers<<','<<r.cells<<','<<r.boxes<<','<<r.panels
                   <<std::setprecision(12)<<','<<p.ownershipMs<<','<<p.productsMs<<','<<p.indexMs
                   <<','<<ms<<','<<v.members().size()<<','<<v.secondary().size()<<'\n';
            }
            verify();
        }
        if(expected.is_open()) {
            expected>>std::ws;
            require(expected.eof() && !expected.bad(),"trailing receipts");
        }
    }
    if(csv.is_open()) csv.close();
    if(proof.is_open()) proof.close();
    std::cout<<samples.size()<<" updates, "<<o.workers<<" workers, "<<o.repeat<<" runs";
    if(!samples.empty()) {
        std::sort(samples.begin(),samples.end());
        auto at=[&](int p){return samples[(p*samples.size()+99)/100-1];};
        auto misses=std::count_if(samples.begin(),samples.end(),[](double x){return x>1000./60;});
        std::cout<<std::fixed<<std::setprecision(3)<<", apply ms p50 "<<at(50)<<" p95 "<<at(95)
                 <<" p99 "<<at(99)<<" max "<<samples.back()<<", above 16.667 ms "<<misses;
    }
    std::cout<<". Excludes file I/O, simulation, drawing and audits.\n";
}
} // namespace

int main(int argc,char** argv) try {
    auto o=options(argc,argv);
    if(o.record.empty()) replay(o);
    else record(o);
} catch(const std::exception& e) {
    std::cerr<<"mill_events failed with "<<e.what()<<'\n';
    return 1;
}
