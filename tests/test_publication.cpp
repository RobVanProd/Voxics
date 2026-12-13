#include "voxics/lab/publish/capture.hpp"
#include "voxics/lab/publish/binding.hpp"
#include "voxics/lab/publish/first_hits.hpp"
#include "voxics/lab/publish/ordinals.hpp"
#include "voxics/lab/publish/partition.hpp"
#include "voxics/lab/publish/surface_ranges.hpp"
#include "voxics/lab/publish/surface_patch.hpp"
#include "voxics/lab/publish/word_span.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>

namespace pub=voxics::lab::publish;
namespace {
void require(bool ok) {
    if(!ok) throw std::runtime_error("publication check failed");
}
void bitSpans() {
    using Word=std::uint64_t;
    constexpr std::size_t size=8195;
    std::mt19937_64 random(98351);
    std::vector<Word> words(size/64+3);
    for(auto& v:words) v=random();
    auto expected=words;
    auto assign=[&](std::size_t start,std::size_t count,bool set){
        require(pub::assignBits(words,size,start,count,set));
        for(std::size_t j=start;j<start+count;++j) {
            Word bit=Word(1)<<(j%64);
            if(set) expected[j/64]|=bit;
            else expected[j/64]&=~bit;
        }
        require(words==expected);
    };
    for(std::size_t start=0;start<64;++start) {
        for(std::size_t len=0;len<=192;++len) {
            assign(start,len,true);
            assign(start,len,false);
            assign(start+4032,len,false);
            assign(start+4032,len,true);
        }
    }
    assign(0,size,true);
    assign(size,0,false);
    assign(1,size-2,false);
    assign(64,4032,true);
    assign(4096,4096,true);
    for(int i=0;i<2048;++i) {
        auto start=std::size_t(random()%(size+1));
        assign(start,random()%(size-start+1),random()&1);
    }
    auto maximum=std::numeric_limits<std::size_t>::max();
    require(!pub::assignBits(words,size,maximum,2,true));
    require(!pub::assignBits(words,size,7,maximum,false));
    require(!pub::assignBits(words,size,size,1,true));
    require(!pub::assignBits(words,size,size+1,0,true));
    require(!pub::assignBits(words,maximum,0,1,false));
    require(!pub::assignBits(std::span(words).first(size/64),size,0,8,false));
    require(pub::assignBits({},0,0,0,false) && words==expected);

    pub::Ordinals set(size);
    std::vector<unsigned char> mark(size);
    for(int round=0;round<64;++round) {
        for(int i=0;i<50;++i) {
            std::size_t start=random()%size;
            std::size_t end=std::min(size,start+std::size_t(random()%3500));
            bool fresh=true;
            for(auto k=start;k<end;++k) {
                if(mark[k]) fresh=false;
                mark[k]=1;
            }
            require(set.insert(start,end)==fresh);
        }
        std::vector<std::size_t> want,got;
        for(std::size_t k=0;k<size;++k) if(mark[k]) want.push_back(k);
        set.drain([&](std::size_t k){got.push_back(k);});
        require(want==got);
        std::fill(mark.begin(),mark.end(),0);
    }
}
template<class Error=std::invalid_argument,class F> void rejected(F f) {
    try {f();} catch(const Error&) {return;}
    throw std::runtime_error("invalid event accepted");
}

void firstHits() {
    using Bits=std::uint64_t;
    using Hit=pub::FirstHit;
    using List=std::vector<Hit>;
    // Two readers swap roles while every sample stays visible. Then
    // just the sites that now read owner 7 become covered.
    List old{{7,5,5},{2,5,2}},next{{2,5,1}},current;
    auto bits=pub::replace_sites(current,5,7,{{7,0},old},1,{{1,0},next});
    require(bits==pub::Visibility{7,0} && current==List{{2,5,3},{7,5,4}});
    List blocked{{7,5,4}},again;
    bits=pub::replace_sites(again,5,7,{bits,current},4,{{0,4},blocked});
    require(bits==pub::Visibility{3,4} && again==current);
    auto invalid=[&](Bits mask,pub::Visibility patch,List hits) {
        List prior{{1,2,1}};
        rejected([&]{pub::replace_sites(prior,5,7,{bits,current},mask,{patch,hits});});
        require(prior==List{{1,2,1}});
    };
    invalid(1,{1,1},{{4,5,1}});
    invalid(4,{0,4},{});
    invalid(1,{1,0},{{2,5,2}});
    invalid(8,{0,0},{});
    invalid(7,{0,0},{{1,5,3},{2,5,2}});
    invalid(7,{0,0},{{1,5,1},{1,5,2}});
    invalid(7,{0,0},{{2,5,2},{3,5,1}});
    invalid(7,{0,0},{{1,6,1}});
    invalid(7,{0,0},{{1,5,0}});
    rejected([&]{pub::replace_sites(current,5,7,{},0,{});});
    // Compare each sparse write with a complete, site-by-site scan.
    std::mt19937_64 random(931);
    for(unsigned n=1;n<=64;++n) {
        Bits valid=~Bits{}>>(64-n);
        struct Site {std::uint32_t id; bool visible,hidden;};
        std::array<Site,64> sites{};
        auto scan=[&](Bits select,List& hits) {
            pub::Visibility flags{};
            for(unsigned i=0;i<n;++i) {
                Bits bit=Bits{1}<<i;
                if(!(select&bit)) continue;
                auto [id,shown,covered]=sites[i];
                if(shown) flags.shown|=bit;
                if(covered) flags.blocked|=bit;
                if(!id) continue;
                auto same=std::find_if(hits.begin(),hits.end(),[&](Hit h){return h.id==id;});
                if(same==hits.end()) hits.push_back({id,0,bit});
                else same->sites|=bit;
            }
            return flags;
        };
        List previous;
        bits={};
        for(unsigned trial=0;trial<96;++trial) {
            auto mask=trial?random()&valid:valid;
            for(unsigned i=0;i<n;++i) if(mask&(Bits{1}<<i)) {
                auto id=trial?std::uint32_t(random()%13):i+1;
                bool hidden=id && random()%3==0;
                sites[i]={id,!hidden && random()%2!=0,hidden};
            }
            List updates,result,want;
            auto flags=scan(mask,updates);
            bits=pub::replace_sites(result,0,valid,{bits,previous},mask,{flags,updates});
            require(bits==scan(valid,want) && result==want);
            previous=std::move(result);
        }
    }
}

void surfaceEdits() {
    using Runs=std::vector<pub::SampleSlice<unsigned>>;
    using Edits=std::vector<pub::SurfaceEdit>;
    using Value=std::pair<unsigned,std::size_t>;
    Runs runs{{0,17,128}};
    std::vector<Value> visible;
    for(unsigned i=0;i<128;++i) visible.emplace_back(0,17+i);
    std::mt19937_64 random(103);
    for(unsigned step=1;step<=256;++step) {
        Edits edits;
        std::vector<Value> want;
        std::size_t offset=11+step,fresh=0;
        for(std::size_t i=0;i<visible.size();++i) {
            if(random()%4) {
                want.push_back(visible[i]);
                edits.push_back({i,1,false});
            }
            if(random()%5==0) {
                want.emplace_back(step,offset+fresh);
                edits.push_back({fresh++,1,true});
            }
        }
        for(unsigned k=0;k<8;++k) want.emplace_back(step,offset+fresh+k);
        edits.push_back({fresh,8,true});
        auto next=pub::splice_surface<unsigned>(runs,{step,offset,fresh+8},edits,want.size());
        std::vector<Value> got;
        for(auto [page,first,n]:next) {
            require(n && (got.empty() || got.back()!=Value{page,first-1}));
            for(std::size_t k=0;k<n;++k) got.emplace_back(page,first+k);
        }
        require(want==got);
        visible=std::move(want);
        runs=std::move(next);
    }
    auto bad=[&](Edits edits,std::size_t count) {
        rejected([&]{pub::splice_surface<unsigned>(runs,{300,0,2},edits,count);});
    };
    bad({{1,1,true},{0,1,true}},2);
    bad({{0,1,true}},1);
    bad({{0,3,true}},3);
    bad({{0,2,true}},3);
    bad({{0,2,false},{0,2,true},{1,1,false}},5);
    bad({{0,2,true},{visible.size(),1,false}},3);
    constexpr auto limit=std::numeric_limits<std::size_t>::max();
    rejected([&]{pub::splice_surface<unsigned>(Runs{{0,limit,1}},{},{},0);});
    rejected([&]{pub::splice_surface<unsigned>(Runs{{0,0,limit},{1,0,1}},{},{},0);});
    rejected([&]{pub::splice_surface<unsigned>(runs,{1,limit,1},{},0);});
    rejected([&]{pub::splice_surface<unsigned>(Runs{{0,2,8}},{0,1,2},Edits{{0,2,true}},2);});
    require(pub::splice_surface<unsigned>(Runs{{0,2,8}},{0,10,2},Edits{{6,2,false},{0,2,true}},4)
            ==Runs{{0,8,4}});
    require(pub::splice_surface<unsigned>(runs,{},{},0).empty());
}
pub::Layout layout() {
    pub::Layout grid{{13,9,8},{-7,-4,2},.125,3};
    grid.mass[1]=.12;
    grid.mass[255]=4;
    return grid;
}
constexpr int cell(int x,int y,int z) {return x+13*(z+8*y);}
constexpr int start=cell(1,1,1);
constexpr int remote=cell(1,7,5);
constexpr int a=2000000000,b=18;

void malformed() {
    auto grid=layout();
    std::vector<pub::Source> rows={{start,5,1,0},{start+5,4,255,a},{remote,1,1,0}};
    auto test=[&](pub::Source item) {
        auto bad=rows;
        bad.push_back(item);
        rejected([&]{pub::Volume wrong(grid,bad);});
    };
    test({start,1,1,0});
    test({remote-1,1,1,0});
    test({remote+1,11,1,0});
    test({remote+1,1,42,0});
    test({remote+1,1,255,-1});
    test({remote+1,1,0,1});
    test({2147483647,2147483647,1,2});
    auto bad=grid;
    bad.extent.x=2147483647;
    rejected([&]{pub::Volume oversized(bad,rows);});
    rejected([&]{pub::Volume badPool(grid,rows,0);});

    pub::Volume v(grid,rows,3);
    pub::audit(v);
    auto old=v.fixedTree();
    auto far=v.tiles()[5*(1+3*2)];
    require(bool(far));
    auto check=[&](pub::Event e) {
        auto bins=v.inventory();
        auto tree=v.fixedTree();
        auto rev=v.revision();
        auto values=std::vector<int>(v.owners().begin(),v.owners().end());
        rejected([&]{v.apply(e);});
        require(rev==v.revision() && tree==v.fixedTree() && v.inventory()==bins &&
                std::equal(values.begin(),values.end(),v.owners().begin()));
        pub::audit(v);
    };
    check({0,0,{{start,1,0,a}}});
    check({3,4,{{start,1,0,a}}});
    check({0,1,{{start,1,0,0}}});
    check({0,1,{{start,1,0,-1}}});
    check({0,1,{{start,1,0,-2,4}}});
    check({0,1,{{start,1,0,-2,1},{start+2,1,0,-2,2}}});
    check({0,1,{{start,1,0,-2},{start+5,1,a,-2}}});
    check({0,1,{{start,5,0,a},{start+4,1,0,b}}});
    check({0,1,{{start,2,0,a},{start+3,3,0,b}}});
    check({0,1,{{start,12,0,a}}});
    check({0,1,{{start,1,0,b},{remote+1,1,0,a}}});
    pub::Event e{0,5,{{start+8,1,a,b},{start+3,2,0,-900,2},{start,2,0,b},{start+5,1,a,0}}};
    auto result=v.apply(e);
    require(result.transfers==6 && v.members().size()==2 && v.revision()==5 &&
            v.secondary().at(-900).count==2 && v.fixedTree()!=old && v.tiles()[5*(1+3*2)]==far);
    require(v.members().at(b)->cells==std::vector<int>{start,start+1,start+8});
    pub::audit(v);
    check(e);
    check({5,6,{{start,1,b,-900}}});
    auto previous=v.members().at(b);
    v.apply({5,6,{{start+6,2,a,b},{start+8,1,b,-2},{start,1,b,a}}});
    require(v.members().at(b)!=previous && previous->skin->count==3 &&
            v.members().at(b)->skin->count==3);
    pub::audit(v);
    v.apply({6,8,{{start,1,a,b},{start+5,1,0,b},{start+2,1,0,b},{remote,1,0,-4}}});
    require(v.members().size()==1 && v.fixedTree()->local.empty());
    pub::audit(v);
}
void randomized() {
    std::mt19937 rand(6905);
    for(int tile:{1,2,3,4,26}) {
        auto grid=layout();
        grid.tile=tile;
        std::vector<pub::Source> rows;
        for(int y=1;y<8;++y) for(int z=1;z<7;++z)
            rows.push_back({cell(1,y,z),11,(y+z)%3?1:255,0});
        std::reverse(rows.begin(),rows.end());
        pub::Volume v(grid,rows,3);
        std::vector<int> before(v.owners().begin(),v.owners().end());
        int ids[]={0,a,b,1,6,0,0,0};
        int chip=-2;
        for(int k=0;k<80;++k) {
            pub::Event e{v.revision(),v.revision()+7,{}};
            std::vector<bool> used(before.size());
            for(int j=0;j<40;++j) {
                int c=cell(1+int(rand()%11),1+int(rand()%7),1+int(rand()%6));
                if(used[c] || before[c]<0) continue;
                int dest=rand()%19?ids[rand()%std::size(ids)]:chip--;
                if(dest==before[c]) continue;
                used[c]=true;
                e.runs.push_back({c,1,before[c],dest,dest<0?int(rand()%4):0});
                before[c]=dest;
            }
            require(v.apply(e).transfers==int(e.runs.size()));
            require(std::equal(before.begin(),before.end(),v.owners().begin()));
            pub::audit(v);
        }
    }
}
void largeMember(int tile) {
    // A single job exceeds a lane's small-work threshold. Preserve
    // floating-point reductions as well as the exact greedy runs, even
    // where a run crosses materials or returns to a partly empty tile.
    auto grid=layout();
    grid.extent={40,22,24};
    grid.origin={-181,61,-79};
    // At 48 the largest job is the fixed tile, at 8 the moving body.
    grid.tile=tile;
    grid.pitch=.1;
    std::vector<pub::Source> sources;
    pub::Event release{0,4,{}},cut{4,9,{}};
    for(int y=1;y<=20;++y) for(int z=1;z<=22;++z) {
        auto first=1+40*(z+24*y);
        sources.push_back({first,16,1,0});
        sources.push_back({first+16,16+(y+z)%6,255,0});
        release.runs.push_back({first+3,28,0,b});
        cut.runs.push_back({first+6,4,b,0});
        cut.runs.push_back({first+12,1,b,-2,3});
    }
    std::reverse(release.runs.begin(),release.runs.end());
    std::mt19937 rng(531);
    std::shuffle(cut.runs.begin(),cut.runs.end(),rng);
    pub::Volume one(grid,sources,1),many(grid,sources,4);
    auto same=[](const auto& x,const auto& y) {
        require(x && y && x->count==y->count && x->mass==y->mass && x->radius==y->radius &&
                x->center==y->center && x->inertia==y->inertia && x->inverse==y->inverse);
        require(std::equal(x->solids.begin(),x->solids.end(),y->solids.begin(),y->solids.end(),
                           [](auto p,auto q) {return p.center==q.center && p.half==q.half;}));
        require(std::equal(x->panels.begin(),x->panels.end(),y->panels.begin(),y->panels.end(),
                           [](auto p,auto q) {
                               return p.origin==q.origin && p.width==q.width && p.height==q.height &&
                                      p.normal==q.normal && p.material==q.material && p.scar==q.scar;
                           }));
    };
    same(one.tiles().front(),many.tiles().front());
    auto apply=[&](const pub::Event& event) {
        auto serial=one.apply(event);
        auto parallel=many.apply(event);
        require(serial.transfers==parallel.transfers && one.inventory()==many.inventory());
        pub::audit(one);
        pub::audit(many);
        same(one.members().at(b)->skin,many.members().at(b)->skin);
        for(std::size_t i=0;i<one.tiles().size();++i) {
            if(!one.tiles()[i]) require(!many.tiles()[i]);
            else same(one.tiles()[i],many.tiles()[i]);
        }
    };
    apply(release);
    auto held=many.members().at(b);
    apply(cut);
    require(held->skin->count==28*440 && many.members().at(b)->skin->count==23*440 &&
            many.secondary().at(-2).count==440);
    // Gaps, isolated cells, steps across both transverse axes, and a
    // mixture of open air and newly exposed material on the same plane.
    pub::Event holes{9,14,{}},back{14,15,{}};
    for(int c:many.members().at(b)->cells) if(rng()%8==0) {
        holes.runs.push_back({c,1,b,0});
        back.runs.push_back({c,1,0,b});
    }
    std::shuffle(holes.runs.begin(),holes.runs.end(),rng);
    auto intact=many.members().at(b);
    apply(holes);
    require(many.members().at(b)->skin->count>8192);
    apply(back);
    same(many.members().at(b)->skin,intact->skin);
}
void incompleteMember() {
    // Exercise the exact split threshold. The face pass sees a dense
    // list, but only the shape pass can validate it against the owner map.
    struct Field {
        using Tag=pub::Tag;
        double spacing() const {return 1.;}
        std::array<int,3> steps() const {return {1,34*34,34};}
        voxics::IVec3 coordinates(int c) const {return {c%34,c/(34*34),c/34%34};}
        Tag tag(int) const {return 1;}
        double weight(int) const {return 2.;}
    };
    std::vector<int> owner(34*34*10,-1),cells;
    for(int y=1;y<=8;++y) for(int z=1;z<=32;++z) for(int x=1;x<=32;++x) {
        int c=x+34*(z+34*y);
        owner[c]=b;
        cells.push_back(c);
    }
    std::vector<unsigned char> marks(owner.size());
    pub::Geometry body,other;
    auto finish=[&] {
        pub::Products<pub::Tag> jobs;
        jobs.add(0,0,{},other);
        jobs.addMember(b,cells,body);
        return jobs.finish(Field{},owner,2,[](auto,auto run){run(0);},[]{},
                           [&](auto){return std::span(marks);});
    };
    auto built=finish();
    require(built.cells==8192 && built.boxes==1 && built.panels==6);
    auto saved=other=body;
    auto check=[&] {
        rejected<std::logic_error>(finish);
        require(saved==body && saved==other);
        require(std::none_of(marks.begin(),marks.end(),[](auto m){return m!=0;}));
    };
    owner[cells[129]]=a;
    check();
    owner[cells[129]]=b;
    std::swap(cells[39],cells[40]);
    check();
    std::swap(cells[39],cells[40]);
    require(finish().panels==6 && !other);

    // The split passes through a full solid. Using the current owner's
    // neighbour flags would omit the entire new face across that split.
    auto current=body;
    auto half=std::span(cells).first(4096);
    auto scratch=marks;
    auto proposal=[&] {
        return pub::prepareMember(Field{},owner,b,half,
            [](auto n,auto task){require(n==2);task(1);task(0);},
            [&](auto lane){return std::span(lane?scratch:marks);});
    };
    auto prepared=proposal();
    require(prepared->count==4096 && current==body && prepared->panels.size()==6);
    std::swap(half[1],half[2]);
    rejected<std::logic_error>(proposal);
    std::swap(half[1],half[2]);
    half[1]=half[0];
    rejected<std::logic_error>(proposal);
    half[1]=half[0]+1;
    owner[half[17]]=a;
    rejected<std::logic_error>(proposal);
    require(std::none_of(marks.begin(),marks.end(),[](auto m){return m!=0;}) &&
            std::none_of(scratch.begin(),scratch.end(),[](auto m){return m!=0;}));
    for(int c:half) owner[c]=a;
    auto fresh=pub::bake(Field{},owner,a,half,marks);
    require(fresh->center==prepared->center && fresh->mass==prepared->mass &&
            fresh->inverse==prepared->inverse && fresh->inertia==prepared->inertia);
    require(fresh->solids.size()==1 && prepared->solids.size()==1 &&
            fresh->solids[0].center==prepared->solids[0].center &&
            fresh->solids[0].half==prepared->solids[0].half);
    require(fresh->panels.size()==prepared->panels.size());
    for(size_t i=0;i<fresh->panels.size();++i) {
        const auto& x=fresh->panels[i];
        const auto& y=prepared->panels[i];
        require(x.origin==y.origin && x.width==y.width && x.height==y.height &&
                x.material==y.material && x.scar==y.scar && x.normal==y.normal);
    }
}
void format() {
    pub::Initial initial{layout(),{{start,3,1,0}}};
    pub::Event e{0,94,{{start,2,0,a}}},copy{};
    std::stringstream s;
    pub::writeInitial(s,initial);
    pub::writeEvent(s,e);
    pub::writeEnd(s,94);
    auto data=pub::readInitial(s);
    pub::Volume v(data.layout,data.sources);
    auto next=[&]{return pub::readEvent(s,copy,v.revision(),data.layout.capacity());};
    require(next());
    v.apply(copy);
    require(!next() && v.revision()==94 && v.owners()[start]==a);
    pub::audit(v);
    for(auto text:{"","event 94 -4 1","event 94 97 1 0 1 0 -1","event 95 100 1 1 1 1 2 0",
                   "event 94 95 999999999","end 93","end 94 junk"}) {
        s.clear();
        s.str(text);
        rejected(next);
    }
    pub::Ordinals ordinal(8195);
    std::vector<int> keys;
    for(int c:{8194,0,64,4095,4096,101}) require(ordinal.insert(c));
    require(!ordinal.insert(8194));
    ordinal.drain([&](int c){keys.push_back(c);});
    require((keys==std::vector<int>{0,64,101,4095,4096,8194}) && ordinal.insert(8194));
    require(ordinal.insert(0,0) && ordinal.insert(0,64) && ordinal.insert(64,65));
    require(ordinal.insert(4031,4240) && ordinal.insert(8189,8194));
    require(!ordinal.insert(60,100) && !ordinal.insert(4090,4128));
    int position=0;
    ordinal.drain([&](std::size_t i) {
        if(position==100) position=4031;
        if(position==4240) position=8189;
        require(int(i)==position++);
    });
    require(position==8195);
}
void bindings() {
    using List=std::vector<std::vector<pub::Key>>;
    const List body={{{91,0},{44,2}},{{44,0}},{}};
    auto copy=body;
    auto check=[&]{pub::verifyDrawing(7,body,7,copy);};
    check();
    rejected([&]{pub::verifyDrawing(6,body,7,copy);});
    copy[0][1].part=1;
    rejected(check);
    copy=body;
    std::swap(copy[0][0],copy[0][1]);
    rejected(check);
    copy=body;
    copy.pop_back();
    rejected(check);
    copy=body;
    copy[1].clear();
    rejected(check);
    constexpr std::size_t sizes[]{2,1,0};
    auto index=pub::selected(sizes,[&](auto m,auto k){return body[m][k];});
    std::vector<pub::Parent> parents={{44,8},{91,8}};
    auto authors=[&] {
        pub::verifyParents(index,parents,[](std::uint64_t id) {
            require(id==44 || id==91);
            return std::uint64_t(8);
        });
    };
    authors();
    parents.front().original=7;
    rejected(authors);
    parents.front().original=8;
    parents.push_back({101,9});
    rejected(authors);
    parents.resize(1);
    rejected(authors);

    // Two thin boards at a common centre have equal local dimensions.
    // Their long axes differ. A probe near the tip of either one is
    // strictly inside only its own collider.
    struct Board {
        int centre[2]{},half[2]{9,1};
        bool turned{};
        int material=5,history=12;
        bool operator==(const Board&) const=default;
        bool inside(int x,int z) const {
            if(turned) std::swap(x,z);
            return std::abs(x)<half[0] && std::abs(z)<half[1];
        }
    };
    std::vector<pub::Key> retained;
    pub::partition(index,[](auto id){return id==44?3:2;},[&](auto key,auto to){
        if(!to) retained.push_back(key);
    });
    require(retained==std::vector<pub::Key>{{44,1},{91,1}});
    auto original=[](pub::Key key){ Board b; b.turned=key.source==91;return b; };
    std::vector<Board> shapes{original(retained[1]),original(retained[0])};
    std::vector<pub::Collider> links{{retained[0],1},{retained[1],0}};
    auto cover=[&] {
        pub::verifyColliders(retained,links,shapes.size(),[&](auto key,auto slot) {
            return shapes.at(slot)==original(key);
        });
    };
    cover();
    require(shapes[0].inside(0,8) && !shapes[1].inside(0,8));
    require(shapes[1].inside(8,0) && !shapes[0].inside(8,0));
    shapes[0].turned=false;
    rejected(cover);
    shapes[0].turned=true;
    ++shapes[0].history;
    rejected(cover);
    --shapes[0].history;
    ++shapes[1].material;
    rejected(cover);
    --shapes[1].material;
    links[1].slot=1;
    rejected(cover);
    links[1].slot=2;
    rejected(cover);
    links[1].slot=0;
    links[1].key=retained[0];
    rejected(cover);
    links.pop_back();
    shapes.pop_back();
    rejected(cover);
}
void segments() {
    constexpr std::uint64_t sparse=1ull<<52;
    const std::size_t sizes[]{2,0,1,1};
    pub::Key keys[]={{sparse,3},{7,0},{sparse,0},{7,2}};
    auto order=[&] {
        return pub::selected(sizes,[&](auto member,auto slot) {
            return keys[member?member:slot];
        });
    };
    auto entries=order();
    auto count=[](auto id){return id==sparse?5:3;};
    std::vector<int> dest;
    pub::partition(entries,count,[&](auto key,auto to){
        dest.push_back(to?int(to->member):-1);
        if(to) require(keys[to->member?to->member:to->slot]==key);
    });
    require((dest==std::vector<int>{0,-1,3,2,-1,-1,0,-1}));
    const pub::SourceRow rows[]={{1,0},{7,3},{10,2},{sparse,5},{~0ull,1}};
    auto lookup=[&](std::size_t i){return rows[i];};
    std::vector<int> all;
    auto route=[&](auto,auto to){all.push_back(to?int(to->member):-1);};
    auto stats=pub::partitionAll(entries,std::size(rows),lookup,route);
    require(stats.empty==1 && stats.standing==7 && stats.assigned==4);
    require((all==std::vector<int>{0,-1,3,-1,-1,2,-1,-1,0,-1,-1}));
    all.clear();
    stats=pub::partitionAll({},std::size(rows),lookup,route);
    require(stats.empty==1 && stats.standing==11 && !stats.assigned &&
            all==std::vector<int>(11,-1));
    rejected([&]{pub::partitionAll(entries,2,lookup,route);});
    rejected([&]{pub::partitionAll(entries,3,[&](auto i){return rows[i+2];},route);});
    rejected([&]{pub::partitionAll({},2,[&](auto){return rows[1];},route);});
    pub::SurfaceRanges page;
    page.append(1);
    page.append(4,keys[0]);
    page.append(3,keys[0]);
    page.append(5,keys[2]);
    page.append(2,pub::Key{sparse,4});
    page.append(1);
    require(page.size()==16 && page.runs().size()==5);
    using Spans=std::vector<std::pair<std::size_t,std::size_t>>;
    auto shown=[&](std::size_t m) {
        Spans draw;
        page.visible(entries,m,[&](auto start,auto n){draw.emplace_back(start,n);});
        return draw;
    };
    require(shown(0)==Spans{{0,1},{8,8}});
    require(shown(1)==Spans{{0,16}});
    require(shown(2)==Spans{{0,8},{13,3}});
    page.skip(2);
    page.skip(3);
    page.append(4);
    require(page.size()==25 && page.runs().size()==7);
    require(shown(0)==Spans{{0,1},{8,8},{21,4}});
    rejected<std::length_error>([&]{page.skip(std::size_t(-1));});
    require(page.size()==25);
    auto discard=[](auto,auto){};
    rejected([&]{pub::partition(entries,[](auto){return 3;},discard);});
    rejected([&]{pub::partition(entries,[](auto){return -1;},discard);});
    std::reverse(entries.begin(),entries.end());
    rejected([&]{pub::partition(entries,count,discard);});
    rejected([&]{pub::partitionAll(entries,std::size(rows),lookup,discard);});
    keys[3]=keys[0];
    rejected(order);
}
void changingNeighbors() {
    constexpr std::size_t owners=19,parts=8,members=6;
    constexpr std::uint64_t stride=1ull<<46;
    std::mt19937 rng(821);
    std::vector<std::optional<pub::Key>> blocker;
    std::vector<bool> lost;
    pub::SurfaceRanges page;
    for(unsigned int i=0;i<240;++i) {
        std::optional<pub::Key> key;
        if(rng()%4) key=pub::Key{stride*(rng()%owners),std::uint32_t(rng()%parts)};
        auto n=rng()%9;
        bool erased=rng()%5==0;
        if(erased) page.skip(n);
        else page.append(n,key);
        lost.insert(lost.end(),n,erased);
        blocker.insert(blocker.end(),n,key);
    }
    for(int generation=0;generation<100;++generation) {
        std::array<std::vector<pub::Key>,members> group;
        std::array<std::size_t,members> sizes;
        std::size_t assigned[owners][parts];
        bool touched[owners]{};
        for(std::size_t id=0;id<owners;++id) for(unsigned k=0;k<parts;++k) {
            auto m=rng()%(members+5);
            assigned[id][k]=m;
            if(m<members) {
                group[m].push_back({stride*id,k});
                touched[id]=true;
            }
        }
        for(std::size_t m=0;m<members;++m) {
            std::shuffle(group[m].begin(),group[m].end(),rng);
            sizes[m]=group[m].size();
        }
        auto index=pub::selected(sizes,[&](auto m,auto k){return group[m][k];});
        bool seen[owners][parts]{};
        pub::partition(index,[](auto){return parts;},[&](pub::Key key,auto to) {
            auto id=key.source/stride;
            auto m=assigned[id][key.part];
            require(!seen[id][key.part] && (to!=nullptr)==(m<members));
            if(to) require(to->member==m && group[m].at(to->slot)==key);
            seen[id][key.part]=true;
        });
        for(std::size_t id=0;id<owners;++id) for(bool routed:seen[id]) require(touched[id]==routed);
        std::size_t ordinal=0;
        auto report=pub::partitionAll(index,owners,
            [&](auto i){return pub::SourceRow{i*stride,parts};},[&](pub::Key key,auto to) {
                require(key.source==ordinal/parts*stride && key.part==ordinal%parts);
                auto m=assigned[ordinal/parts][ordinal%parts];
                require(to?to->member==m && m<members:m>=members);
                ++ordinal;
            });
        require(!report.empty && report.assigned==index.size() && ordinal==owners*parts &&
                report.standing+report.assigned==ordinal);
        for(std::size_t m=0;m<members;++m) {
            std::vector<std::size_t> shown,expected;
            auto count=page.visible(index,m,[&](auto start,auto n) {
                require(n && (shown.empty() || shown.back()+1<start));
                for(std::size_t k=0;k<n;++k) shown.push_back(start+k);
            });
            for(std::size_t i=0;i<blocker.size();++i) {
                auto key=blocker[i];
                if(!lost[i] && (!key || assigned[key->source/stride][key->part]!=m))
                    expected.push_back(i);
            }
            require(count==expected.size() && shown==expected);
        }
    }
}
void hierarchy() {
    // A slow, exact median reference with a fresh full sort at every
    // level. Witness order depends on both the split axis and leaf order.
    pub::Hierarchy<> tree;
    auto check=[&] {
        tree.seal();
        auto& runs=tree.local;
        std::vector<int> order(runs.size());
        std::iota(order.begin(),order.end(),0);
        int cursor=0;
        auto compare=[&](auto&& self,int first,int end)->int {
            auto ix=cursor++;
            auto& node=tree.nodes.at(ix);
            require(node.size==end-first);
            if(node.size==1) {
                require(node.leaf==order[first]);
                return ix;
            }
            voxics::Aabb bounds;
            for(int i=first;i<end;++i) bounds.include(runs[order[i]].center);
            auto d=bounds.max-bounds.min;
            int k=d.x>=d.y?0:1;
            if(d.z>d[k]) k=2;
            std::sort(order.begin()+first,order.begin()+end,[&](int i,int j) {
                auto a=runs[i].center[k],b=runs[j].center[k];
                return a==b?i<j:a<b;
            });
            int mid=first+(end-first)/2;
            require(node.leaf<0 && node.left==self(self,first,mid));
            require(node.right==self(self,mid,end));
            return ix;
        };
        if(!order.empty()) compare(compare,0,int(order.size()));
        require(std::size_t(cursor)==tree.nodes.size() && tree.order==order);
    };
    std::mt19937 gen(147);
    for(int n=0;n<5000;n+=n/7+1) {
        tree.local.assign(n,pub::Box{});
        check();
        for(auto& b:tree.local) {
            auto value=[&]{return (int(gen()%15)-7)*.1;};
            b.center={value(),value(),value()};
            if(gen()%2) b.center.y=std::nextafter(b.center.y,1.);
        }
        check();
    }
    double tiny=std::numeric_limits<double>::denorm_min();
    double big=std::numeric_limits<double>::max();
    tree.local={{{0,tiny,0},{}},{{-big,0,0},{}},{{big,-tiny,-0.},{}},{{0,0,tiny},{}}};
    check();
}
} // namespace
int main() try {
    bitSpans();firstHits();surfaceEdits();
    malformed();randomized();largeMember(48);largeMember(8);incompleteMember();
    format();segments();bindings();changingNeighbors();hierarchy();
    std::cout<<"PASS volume replay, ownership, rollback, retained tiles, surface and tree audits, interval routing and draw ranges\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
