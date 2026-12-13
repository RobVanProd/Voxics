#include "voxics/lab/publish/volume.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <chrono>
#include <limits>

namespace voxics::lab::publish {
namespace {
using Clock=std::chrono::steady_clock;
double lap(Clock::time_point& start) {
    auto now=Clock::now();
    return std::chrono::duration<double,std::milli>(now-std::exchange(start,now)).count();
}
void require(bool ok,const char* message) {
    if(!ok) throw std::invalid_argument(message);
}
int bin(int id,int cause=0) {return id==0?0:(id>0?1:2+cause);}

struct Field {
    using Tag=publish::Tag;
    Layout layout;
    std::vector<Tag> material;
    double spacing() const {return layout.pitch;}
    std::array<int,3> steps() const {
        auto s=layout.extent;
        return {1,s.x*s.z,s.x};
    }
    IVec3 coordinates(int i) const {
        auto s=layout.extent;
        return layout.origin+IVec3{i%s.x,i/(s.x*s.z),i/s.x%s.z};
    }
    Tag tag(int i) const {return material[i];}
    double weight(int i) const {return layout.mass[tag(i)];}
    void check(int first,int length) const {
        auto s=layout.extent;
        require(first>=0 && first<int(material.size()) && length>0,"invalid run");
        int x=first%s.x,z=first/s.x%s.z,y=first/(s.x*s.z);
        require(x>0 && length<s.x-x && z>0 && z+1<s.z && y>0 && y+1<s.y,
                "run crosses a row or the empty apron");
    }
};

Tree buildTree(std::vector<Box> boxes) {
    auto h=std::make_shared<Hierarchy<>>();
    h->local=std::move(boxes);
    h->seal();
    h->transform({});
    return h;
}
} // namespace

int Layout::capacity() const {
    // Keep products representable in the signed indices used by the game.
    int n=1;
    for(int i=0;i<3;++i) {
        int d=extent[i];
        require(d>=3 && d<=(1<<25)/n,"invalid or oversized grid");
        n*=d;
        require(origin[i]>=-(1<<26) && origin[i]<=(1<<26),"invalid grid offset");
    }
    require(tile>0 && tile<=(1<<20) && pitch>0 && std::isfinite(pitch),"invalid grid scale");
    require(mass[0]==0,"air has mass");
    for(double m:mass) require(m>=0 && std::isfinite(m),"invalid mass");
    return n;
}

struct Volume::Impl {
    Field field;
    std::vector<int> owner;
    std::vector<std::vector<int>> source;
    std::vector<Geometry> fixed;
    Tree hierarchy;
    std::map<int,std::shared_ptr<const Resident>> mobile;
    std::map<int,Secondary> chips;
    Balance bins{};
    std::uint64_t revision{};
    int nx,nz;
    DeterministicPairExecutor pool;
    std::vector<std::vector<unsigned char>> marks;

    int tile(int c) const {
        auto s=field.layout.extent;
        int d=field.layout.tile;
        return (c%s.x)/d+nx*((c/s.x%s.z)/d+nz*(c/(s.x*s.z)/d));
    }

    // Only the affected members own new vectors. The old skin pointers
    // are retained until the replacement hierarchies have also succeeded.
    struct Draft {
        Balance bins;
        std::vector<Geometry> fixed;
        Tree hierarchy;
        std::vector<int> counts; // -1 is an unchanged tile
        std::map<int,std::shared_ptr<Resident>> changes;
        std::map<int,Secondary> chips;
        Receipt stats{};

        explicit Draft(const Impl& v):bins(v.bins),fixed(v.fixed),hierarchy(v.hierarchy),
            counts(v.fixed.size(),-1) {}
        int& touch(int i) {
            auto& n=counts[i];
            if(n<0) {
                n=fixed[i]?fixed[i]->count:0;
                ++stats.dirtyTiles;
            }
            return n;
        }
        Resident& member(int id) {
            auto& r=changes[id];
            if(!r) r=std::make_shared<Resident>();
            return *r;
        }
    };

    Impl(Layout layout,std::span<const Source> base,unsigned workers):
        field{layout,std::vector<Tag>(layout.capacity())},owner(field.material.size(),-1),
        pool(workers),marks(workers,std::vector<unsigned char>(owner.size())) {
        auto s=layout.extent;
        int d=layout.tile;
        nx=(s.x+d-1)/d;
        nz=(s.z+d-1)/d;
        auto count=nx*nz*((s.y+d-1)/d);
        require(count<=(1<<20),"too many fixed tiles");
        source.resize(count);
        fixed.resize(count);
        require(!base.empty() && base.size()<=owner.size(),"invalid source table");
        for(auto [first,n,m,id]:base) {
            field.check(first,n);
            require(m>0 && m<256 && layout.mass[m]>0 && id>=0,"bad source material or owner");
            for(int c=first;c<first+n;++c) {
                require(owner[c]==-1,"duplicate source cell");
                owner[c]=id;
                field.material[c]=Tag(m);
            }
        }
        Draft d0(*this);
        for(int c=0;c<int(owner.size());++c) if(int id=owner[c];id>=0) {
            int k=tile(c);
            source[k].push_back(c);
            ++d0.bins[field.tag(c)][bin(id)];
            if(!id) ++d0.touch(k);
            else d0.member(id).cells.push_back(c);
        }
        d0.touch(0); // even an all-mobile volume publishes an empty fixed index
        auto start=Clock::now();
        finish(d0,start);
    }

    void finish(Draft& d,Clock::time_point& start) {
        Products<Tag> jobs;
        auto next=mobile;
        std::vector<Resident*> seal;
        for(auto& [id,b]:d.changes) {
            auto& cells=b->cells;
            if(auto it=mobile.find(id);it!=mobile.end()) {
                // Incoming rows and surviving sources are disjoint ordered
                // lists. Preserve the exact reduction order of a full bake.
                auto n=cells.size();
                for(int c:it->second->cells) if(owner[c]==id) cells.push_back(c);
                if(n) std::inplace_merge(cells.begin(),cells.begin()+n,cells.end());
            }
            if(cells.empty()) {next.erase(id);continue;}
            next[id]=b;
            jobs.add(id,int(cells.size()),cells,b->skin);
            seal.push_back(b.get());
        }
        for(int i=0;i<int(fixed.size());++i) if(d.counts[i]>=0)
            jobs.add(0,d.counts[i],source[i],d.fixed[i]);
        d.stats.dirtyMembers=int(d.changes.size());
        d.stats.ownershipMs=lap(start);
        d.stats.rebuilt=jobs.finish(field,owner,marks.size(),
            [&](auto n,auto job){pool.parallelFor(n,job);},[]{},
            [&](std::size_t lane){return std::span(marks[lane]);});
        d.stats.productsMs=lap(start);
        bool touched=d.stats.dirtyTiles>0;
        pool.parallelFor(seal.size()+int(touched),[&](std::size_t k) {
            if(touched && !k) {
                std::vector<Box> boxes;
                for(auto& s:d.fixed) if(s)
                    boxes.insert(boxes.end(),s->solids.begin(),s->solids.end());
                d.hierarchy=buildTree(std::move(boxes));
            } else {
                auto& body=*seal[k-int(touched)];
                body.tree=buildTree(body.skin->solids);
            }
        });
        d.stats.indexMs=lap(start);
        // All fallible work is complete. The maps have identical allocators
        // and compare integer IDs only. No callback can see a partial swap.
        chips.merge(d.chips);
        mobile.swap(next);
        fixed.swap(d.fixed);
        hierarchy.swap(d.hierarchy);
        bins=d.bins;
    }

    // A fixed face can only change in a touched tile or on its six borders.
    // For an X run the side tests apply to each intersected tile just once.
    void adjust(Draft& d,int first,int n,int sign) const {
        auto s=field.layout.extent;
        int size=field.layout.tile;
        if(first%s.x%size==0 && owner[first-1]==0) d.touch(tile(first-1));
        if((first+n)%s.x%size==0 && owner[first+n]==0) d.touch(tile(first+n));
        int y=first/(s.x*s.z),z=first/s.x%s.z;
        for(int c=first;c<first+n;) {
            int i=tile(c),k=std::min(first+n-c,size-c%s.x%size);
            d.touch(i)+=sign*k;
            if(y%size==0 && fixed[i-nx*nz]) d.touch(i-nx*nz);
            if((y+1)%size==0 && fixed[i+nx*nz]) d.touch(i+nx*nz);
            if(z%size==0 && fixed[i-nx]) d.touch(i-nx);
            if((z+1)%size==0 && fixed[i+nx]) d.touch(i+nx);
            c+=k;
        }
    }

    Receipt apply(const Event& e) {
        auto start=Clock::now();
        require(e.previous==revision && e.revision>revision,"stale material event");
        require(!e.runs.empty() && e.runs.size()<=owner.size(),"invalid event size");
        Draft d(*this);
        auto rows=std::span<const Transfer>(e.runs);
        std::vector<Transfer> sorted;
        auto less=[](auto& a,auto& b){return a.first<b.first;};
        if(!std::is_sorted(rows.begin(),rows.end(),less)) {
            sorted=e.runs;
            std::sort(sorted.begin(),sorted.end(),less);
            rows=sorted;
        }
        int end=0;
        for(auto [first,n,from,to,cause]:rows) {
            field.check(first,n);
            require(first>=end,"overlapping transfers");
            end=first+n;
            require(from>=0 && to!=-1 && to!=from,"invalid ownership transition");
            require(cause>=0 && cause<4 && (!cause || to<0),"invalid recipient class");
            d.stats.transfers+=n;
            if(!from || !to) adjust(d,first,n,to?-1:1);
            if(from>0) d.member(from);
            Secondary* sink=nullptr;
            if(to>0) {
                auto& cells=d.member(to).cells;
                for(int c=first;c<end;++c) cells.push_back(c);
            } else if(to<0) {
                require(!chips.contains(to),"retired recipient reused");
                auto [it,added]=d.chips.try_emplace(to,Secondary{from,cause,0,0});
                sink=&it->second;
                require(sink->cause==cause && sink->parent==from,"ambiguous secondary recipient");
                sink->count+=n;
            }
            for(int c=first;c<end;++c) {
                require(owner[c]==from,"source is empty or has the wrong owner");
                auto& stock=d.bins[field.tag(c)];
                --stock[bin(from)];
                ++stock[bin(to,cause)];
                if(sink) sink->mass+=field.weight(c);
            }
            if(sink) require(std::isfinite(sink->mass),"secondary mass overflow");
        }
        for(auto& row:rows) std::fill_n(owner.data()+row.first,row.length,row.to);
        try {
            finish(d,start);
        } catch(...) {
            for(auto& row:rows) std::fill_n(owner.data()+row.first,row.length,row.from);
            for(auto& mask:marks) std::fill(mask.begin(),mask.end(),0);
            throw;
        }
        revision=e.revision;
        return d.stats;
    }
};

Volume::Volume(Layout layout,std::span<const Source> sources,unsigned workers) {
    require(workers>0 && workers<=32,"invalid worker count");
    impl_=std::make_unique<Impl>(layout,sources,workers);
}
Volume::~Volume()=default;
Receipt Volume::apply(const Event& e) {return impl_->apply(e);}
const Layout& Volume::layout() const {return impl_->field.layout;}
std::uint64_t Volume::revision() const {return impl_->revision;}
std::span<const int> Volume::owners() const {return impl_->owner;}
std::span<const Tag> Volume::materials() const {return impl_->field.material;}
const Balance& Volume::inventory() const {return impl_->bins;}
std::span<const Geometry> Volume::tiles() const {return impl_->fixed;}
const Tree& Volume::fixedTree() const {return impl_->hierarchy;}
const std::map<int,std::shared_ptr<const Resident>>& Volume::members() const {return impl_->mobile;}
const std::map<int,Secondary>& Volume::secondary() const {return impl_->chips;}
} // namespace voxics::lab::publish
