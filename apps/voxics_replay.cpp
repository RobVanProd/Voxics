// Opt-in, fixed-tick replay of edit data for bounded lab prefabs. No scripting runtime.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/staged_wall_fixture.hpp"
#ifdef VOXICS_REPLAY_SUPPORT_TOY
#include "voxics/lab/toy_building_fixture.hpp"
#include "voxics_batch_checkpoint.hpp"
#include "voxics_support_replay.hpp"
#include <optional>
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace voxics;
using namespace voxics::lab;
constexpr unsigned max_tick=600, max_cuts=64, max_threads=8;
constexpr std::size_t max_input=32768;
class InputError : public std::runtime_error { using runtime_error::runtime_error; };
struct Cut { unsigned tick; IVec3 cell; unsigned line; };
struct Program {
    unsigned until{};
    std::vector<Cut> cuts;
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    std::optional<SupportReplayProgram> support;
#endif
};

[[noreturn]] void invalid(unsigned line, const char* why) {
    throw InputError("line "+std::to_string(line)+": "+why);
}
template<class T>
T integer(std::string_view token,unsigned line) {
    T value{};
    const auto [end,ec]=std::from_chars(token.data(),token.data()+token.size(),value);
    if(ec!=std::errc{}||end!=token.data()+token.size())invalid(line,"invalid or out-of-range integer");
    return value;
}
std::string readBounded(const char* filename) {
    std::error_code ec;
    if(!std::filesystem::is_regular_file(filename,ec))
        throw InputError("replay input must be a regular file");
    std::ifstream file(filename,std::ios::binary);
    if(!file)throw InputError("cannot open replay input");
    std::array<char,max_input+1> data{};
    file.read(data.data(),static_cast<std::streamsize>(data.size()));
    const auto read=static_cast<std::size_t>(file.gcount());
    if(read>max_input)throw InputError("input exceeds 32768 bytes");
    if(file.bad()||!file.eof())throw InputError("could not read replay input completely");
    for(std::size_t i=0;i<read;++i){
        const unsigned char ch=data[i];
        if(!(ch=='\r'||ch=='\n'||ch=='\t'||(ch>=32&&ch<=126)))
            throw InputError("replay input must be ASCII text");
    }
    return {data.data(),read};
}
Program parse(std::string input) {
    std::istringstream stream(std::move(input));
    stream.imbue(std::locale::classic());
    std::string record;
    unsigned line=0,headers=0,last=staged_wall_warm_ticks;
    Program out;
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    std::array<bool,toy_three_story_levels.size()> edited{};
#endif
    while(std::getline(stream,record)){
        ++line;
        if(auto hash=record.find('#');hash!=std::string::npos)record.resize(hash);
        std::istringstream words(record);
        words.imbue(std::locale::classic());
        std::vector<std::string> tokens;
        for(std::string token;words>>token;) {
            if(tokens.size()==5)invalid(line,"too many fields");
            tokens.push_back(std::move(token));
        }
        if(tokens.empty())continue;
        if(headers==0) {
            if(tokens!=std::vector<std::string>{"voxics-replay","1"})invalid(line,"expected voxics-replay 1");
        } else if(headers==1) {
#ifdef VOXICS_REPLAY_SUPPORT_TOY
            if(tokens==std::vector<std::string>{"scene","toy-support-v1"})out.support.emplace();
            else if(tokens==std::vector<std::string>{"scene","toy-building-v1"})out.support.emplace().building=true;
            else if(tokens==std::vector<std::string>{"scene","toy-three-story-v1"}){
                auto& scene=out.support.emplace();
                scene.building=scene.three_story=true;
            }
            else if(tokens!=std::vector<std::string>{"scene","staged-wall-v1"})invalid(line,"unknown replay scene");
#else
            if(tokens!=std::vector<std::string>{"scene","staged-wall-v1"})invalid(line,"expected scene staged-wall-v1");
#endif
        } else if(headers==2) {
            if(tokens.size()!=2||tokens[0]!="until")invalid(line,"expected until <tick>");
            out.until=integer<unsigned>(tokens[1],line);
#ifdef VOXICS_REPLAY_SUPPORT_TOY
            if(out.support){
                out.support->until=out.until;
                if(out.until==0||out.until>max_tick)invalid(line,"toy support end tick must be 1..600");
            } else
#endif
            if(out.until<=staged_wall_warm_ticks||out.until>max_tick)invalid(line,"end tick must be 41..600");
#ifdef VOXICS_REPLAY_SUPPORT_TOY
        } else if(out.support) {
            auto& scene=*out.support;
            if(scene.building){
                if(tokens.size()!=5||tokens[0]!="cut")invalid(line,"expected cut <tick> <x> <y> <z>");
                const auto tick=integer<unsigned>(tokens[1],line);
                if(tick>=scene.until||(!scene.edits.empty()&&tick<=scene.edits.back().tick))
                    invalid(line,"building edits must increase and precede the end tick");
                const IVec3 cell{integer<int>(tokens[2],line),integer<int>(tokens[3],line),integer<int>(tokens[4],line)};
                const auto levels=toyBuildingLevels(scene.three_story);
                const auto level=std::ranges::find_if(levels,[&](const auto& l){return cell==l.a||cell==l.trim;});
                if(level==levels.end())invalid(line,"only A or trim cells are editable");
                const auto index=level-levels.begin();
                if(edited[index])invalid(line,"at most one edit per level");
                edited[index]=true;
                scene.edits.push_back({tick,cell});
            } else if(!scene.capacity_b){
                if(tokens.size()!=2||tokens[0]!="capacity-b")invalid(line,"expected capacity-b <8..24>");
                scene.capacity_b=integer<unsigned>(tokens[1],line);
                if(scene.capacity_b<8||scene.capacity_b>24)invalid(line,"capacity-b must be 8..24");
            } else {
                if(tokens.size()!=2||tokens[0]!="cut-a"||scene.cut_a_tick)
                    invalid(line,"only one optional cut-a <tick> is allowed");
                scene.cut_a_tick=integer<unsigned>(tokens[1],line);
                if(*scene.cut_a_tick>=scene.until)invalid(line,"cut-a must be before the end tick");
            }
#endif
        } else {
            if(tokens.size()!=5||tokens[0]!="cut")invalid(line,"expected cut <tick> <x> <y> <z>");
            if(out.cuts.size()==max_cuts)invalid(line,"at most 64 cuts per replay");
            const auto tick=integer<unsigned>(tokens[1],line);
            if(tick<last)invalid(line,"cut ticks must not decrease or precede warm tick 40");
            if(tick>=out.until)invalid(line,"all cuts must be before the end tick");
            out.cuts.push_back({tick,{integer<int>(tokens[2],line),integer<int>(tokens[3],line),integer<int>(tokens[4],line)},line});
            last=tick;
        }
        if(headers<3)++headers;
    }
    if(headers!=3)invalid(line+1,"missing required version, scene or end tick");
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    if(out.support&&!out.support->building&&!out.support->capacity_b)invalid(line+1,"missing required capacity-b");
#endif
    return out;
}

void vec(std::ostream& out,Vec3 p) {out<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
void frame(std::ostream& out,const World& w,BodyId wall) {
    out<<R"({"event":"frame","tick":)"<<w.tick()
       <<R"(,"state_hash":")"<<w.stateHash()<<R"(","wall_cells":)"<<w.body(wall).map.solidVoxelCount()
       <<R"(,"dynamic":[)";
    bool more=false;
    for(const auto& b:w.bodies())if(!b.is_static) {
        if(more)out<<',';
        more=true;
        const auto pose=b.gridTransform();
        out<<R"({"id":)"<<b.id<<R"(,"cells":)"<<b.map.solidVoxelCount()<<R"(,"sleeping":)"
           <<(b.sleeping?"true":"false")<<R"(,"grid_dimensions":[)"<<b.map.dimensions().x<<','<<b.map.dimensions().y<<','
           <<b.map.dimensions().z<<R"(],"edge":)"<<b.map.voxelSize()<<R"(,"grid_position":)";
        vec(out,pose.position);
        out<<R"(,"com":)";vec(out,b.position);
        out<<R"(,"orientation":[)"<<pose.rotation.w<<','<<pose.rotation.x<<','<<pose.rotation.y<<','<<pose.rotation.z<<"]}";
    }
    out<<"]}\n";
}

bool apply(std::ostream& out,World& w,BodyId wall,const Cut& cmd) {
    const auto before=w.stateHash();
    const auto& map=w.body(wall).map;
    const auto p=cmd.cell;
    std::string_view status="applied",reason="none";
    std::vector<BodyId> released;
    if(!map.inBounds(p)) {status="rejected";reason="out-of-bounds";}
    else if(std::ranges::find(staged_wall_anchors,p)!=staged_wall_anchors.end()) {
        status="rejected";reason="anchor";
    } else if(!map.occupied(p)) {status="noop";reason="already-empty";}
    else {
        try {released=StaticSplitExperiment::cut(w,wall,p,staged_wall_anchors);}
        catch (const std::invalid_argument&) {status="rejected";reason="unsupported-split";}
    }
    const auto after=w.stateHash();
    if(w.tick()!=cmd.tick||(status!="applied"&&before!=after))
        throw std::logic_error("edit boundary violated atomicity");
    out<<R"({"event":"cut","tick":)"<<w.tick()<<R"(,"line":)"<<cmd.line<<R"(,"cell":[)"<<p.x<<','<<p.y<<','<<p.z
       <<R"(],"status":")"<<status<<R"(","reason":")"<<reason<<R"(","before_hash":")"<<before
       <<R"(","after_hash":")"<<after<<R"(","wall_cells":)"<<w.body(wall).map.solidVoxelCount()<<R"(,"released":[)";
    for(std::size_t i=0;i<released.size();++i) {
        if(i)out<<',';
        out<<released[i];
    }
    out<<"]}\n";
    return status=="rejected";
}

bool execute(const Program& p,unsigned threads,bool support_cache,std::ostream& out) {
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    if(p.support){
        executeSupportReplay(*p.support,threads,support_cache,out);
        return false;
    }
    if(support_cache)throw InputError("--support-cache needs a toy support scene");
#else
    (void)support_cache;
#endif
    WorldConfig config;
    config.narrowphase_threads=threads;
    World w(config);
    const auto [floor,wall,witness]=addStagedWallFixture(w);
    (void)floor;
    for(unsigned t=0;t<staged_wall_warm_ticks;++t)w.step();
    if(!w.body(witness).sleeping)throw std::runtime_error("staged-wall fixture did not warm up");
    w.captureBaseline();
    out<<R"({"event":"header","schema":1,"scene":"staged-wall-v1","fixed_dt_s":)"
       <<config.fixed_dt<<R"(,"start_tick":)"<<w.tick()<<R"(,"end_tick":)"<<p.until<<"}\n";
    bool rejected=false;
    std::size_t i=0;
    for(;;) {
        frame(out,w,wall);
        if(w.tick()==p.until)break;
        while(i<p.cuts.size()&&p.cuts[i].tick==w.tick()) {
            rejected=apply(out,w,wall,p.cuts[i])||rejected;
            ++i;
        }
        w.step();
    }
    if(i!=p.cuts.size())throw std::logic_error("unprocessed replay edit");
    out<<R"({"event":"end","tick":)"<<w.tick()<<R"(,"rejected":)"<<(rejected?"true":"false")<<"}\n";
    return rejected;
}
} // namespace

int main(int argc,char** argv) {
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    if(argc>=2&&std::string_view(argv[1])=="--batch-checkpoint")
        return runBatchCheckpoint(argc-2,argv+2,std::cout,std::cerr);
#endif
    if(argc==2&&std::string_view(argv[1])=="--help") {
        std::cout<<"usage: voxics_replay <input-file> [--threads 1..8]\n";
        return 0;
    }
    bool support_cache=false;
#ifdef VOXICS_REPLAY_SUPPORT_TOY
    if(argc>2&&std::string_view(argv[argc-1])=="--support-cache"){
        support_cache=true;
        --argc;
    }
#endif
    if(!(argc==2||(argc==4&&std::string_view(argv[2])=="--threads"))) {
        std::cerr<<"usage: voxics_replay <input-file> [--threads 1..8]\n"; return 2;
    }
    try {
        unsigned threads=1;
        if(argc==4) {
            threads=integer<unsigned>(argv[3],0);
            if(threads==0||threads>max_threads)throw InputError("workers must be 1..8");
        }
        const auto program=parse(readBounded(argv[1])); // fully parse before stepping or writing stdout
        std::cout.imbue(std::locale::classic());
        std::cout<<std::setprecision(17);
        const bool rejected=execute(program,threads,support_cache,std::cout);
        std::cout.flush();
        if(!std::cout)throw std::runtime_error("replay output failed");
        return rejected?3:0;
    }catch(const InputError& e){std::cerr<<"input error: "<<e.what()<<'\n';return 2;}
    catch(const std::exception& e){std::cerr<<"replay failed: "<<e.what()<<'\n';return 4;}
}
