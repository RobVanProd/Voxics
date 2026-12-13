// Offline range-consumer example. See README.md for build and replay.
// The capture contains material transfers, never visibility decisions.
#include "voxics/lab/publish/capture.hpp"
#include "voxics/lab/publish/first_hits.hpp"
#include "voxics/lab/publish/surface_patch.hpp"

#include <fstream>
#include <iostream>
#include <memory>

namespace {
using namespace voxics::lab::publish;
using Mask=std::uint64_t;

void check(bool ok) {
    if(!ok) throw std::runtime_error("surface reconstruction failed");
}
struct Sample {
    int cell,owner,face;
    Tag material;
    bool scar;
    bool operator==(const Sample&) const = default;
};
using Page=std::shared_ptr<const std::vector<Sample>>;
struct Row {
    Visibility bits{};
    std::vector<FirstHit> hits;
    std::vector<SampleSlice<Page>> runs;
};
struct Surface {
    // Six original sites per material cell. Detached fragments have a
    // separate physical recipient and no longer own these sites.
    std::vector<int> cells,slot;
    std::vector<Row> rows;
    std::vector<Mask> dirty,transfer;
    int step[3];
    std::size_t readers=0,onlyReaders=0,composed=0,written=0,drawn=0,retained=0;
    explicit Surface(const Volume& v):slot(v.layout().capacity(),-1) {
        for(int i=0;i<int(slot.size());++i) if(v.materials()[i]) {
            slot[i]=int(cells.size());
            cells.push_back(i);
        }
        auto s=v.layout().extent;
        step[0]=1;
        step[1]=s.x*s.z;
        step[2]=s.x;
        rows.resize((6*cells.size()+63)/64);
        dirty.resize(rows.size());
        transfer.resize(rows.size());
        for(std::size_t i=0;i<rows.size();++i) transfer[i]=dirty[i]=valid(i);
        update(v);
    }
    Mask valid(std::size_t i) const {
        return ~Mask{}>>(64-std::min<std::size_t>(64,6*cells.size()-i*64));
    }
    int other(int c,int face) const {
        return c+((face&1)?-1:1)*step[face/2];
    }
    void update(const Volume& v) {
        auto owners=v.owners();
        auto tags=v.materials();
        for(std::size_t row=0;row<rows.size();++row) {
            if(!dirty[row]) continue;
            const auto& old=rows[row];
            Row next;
            std::vector<FirstHit> patch;
            Visibility bits{};
            auto sample=[&](unsigned bit) {
                auto pos=64*row+bit;
                int c=cells[pos/6],f=int(pos%6);
                return Sample{c,owners[c],f,tags[c],tags[other(c,f)]!=0};
            };
            for(Mask m=dirty[row];m;m&=m-1) {
                auto site=sample(std::countr_zero(m));
                if(site.owner<0) continue;
                auto bit=m&-m;
                int hit=owners[other(site.cell,site.face)];
                if(hit>=0) {
                    auto id=std::uint32_t(hit);
                    auto it=std::find_if(patch.begin(),patch.end(),[&](auto h){return h.id==id;});
                    if(it==patch.end()) patch.push_back({id,std::uint32_t(row),bit});
                    else it->sites|=bit;
                }
                (hit==site.owner?bits.blocked:bits.shown)|=bit;
            }
            next.bits=replace_sites(next.hits,std::uint32_t(row),valid(row),{old.bits,old.hits},
                                    dirty[row],{bits,patch});
            auto keep=old.bits.shown&next.bits.shown&~transfer[row];
            if(next.hits!=old.hits) {
                ++readers;
                if(next.bits==old.bits && keep==old.bits.shown) ++onlyReaders;
            }
            if(keep==old.bits.shown && keep==next.bits.shown) {
                // Even an untouched draw can need a new first-hit list.
                next.runs=old.runs;
            } else {
                std::vector<SurfaceEdit> edits;
                auto page=std::make_shared<std::vector<Sample>>();
                for(Mask m=next.bits.shown;m;m&=m-1) {
                    auto bit=m&-m;
                    if(keep&bit) {
                        auto k=std::popcount(old.bits.shown&(bit-1));
                        edits.push_back({std::size_t(k),1,false});
                    } else {
                        edits.push_back({page->size(),1,true});
                        page->push_back(sample(std::countr_zero(m)));
                    }
                }
                next.runs=splice_surface<Page>(old.runs,{page,0,page->size()},edits,
                                               std::popcount(next.bits.shown));
                written+=page->size();
            }
            rows[row]=std::move(next);
            transfer[row]=dirty[row]=0;
        }
        verify(v);
    }
    void apply(const Volume& v,const Event& event) {
        for(auto run:event.runs) for(int c=run.first;c<run.first+run.length;++c) {
            check(slot[c]>=0);
            for(int f=0;f<6;++f) {
                auto i=6*std::size_t(slot[c])+f;
                transfer[i>>6]|=Mask{1}<<(i&63);
                dirty[i>>6]|=Mask{1}<<(i&63);
                int neighbor=slot[other(c,f)];
                if(neighbor>=0) {
                    auto j=6*std::size_t(neighbor)+(f^1);
                    dirty[j>>6]|=Mask{1}<<(j&63);
                }
            }
        }
        update(v);
    }
    void verify(const Volume& v) {
        // Independently expand the actual collision and rendering products,
        // then check every address of this second consumer against the cells.
        audit(v);
        auto owners=v.owners();
        auto tags=v.materials();
        std::size_t count=0;
        for(std::size_t i=0;i<rows.size();++i) {
            const auto& row=rows[i];
            int hits[64];
            std::fill_n(hits,64,-1);
            for(auto hit:row.hits) for(Mask bits=hit.sites;bits;bits&=bits-1) {
                auto bit=std::countr_zero(bits);
                check(hits[bit]<0 && hit.word==i);
                hits[bit]=int(hit.id);
            }
            std::size_t cursor=0,k=0;
            for(std::size_t b=0;b<64 && i*64+b<cells.size()*6;++b) {
                auto j=i*64+b;
                auto c=cells[j/6];
                int f=int(j%6),adj=other(c,f);
                int id=owners[c],hit=id>=0 && owners[adj]>=0?owners[adj]:-1;
                bool show=id>=0 && owners[adj]!=id;
                check(hit==hits[b] && bool((row.bits.shown>>b)&1)==show &&
                      bool((row.bits.blocked>>b)&1)==(id>=0 && !show));
                if(!show) continue;
                auto& run=row.runs.at(k);
                check(run.page && run.page->at(run.first+cursor)==Sample{c,id,f,tags[c],tags[adj]!=0});
                ++count;
                if(++cursor==run.count) {++k;cursor=0;}
            }
            check(!cursor && k==row.runs.size());
            composed+=k>1;
        }
        retained+=count-written;
        drawn+=count;
        std::cout<<v.revision()<<','<<count<<','<<count-written<<','<<written<<','
                 <<readers<<','<<onlyReaders<<','<<composed<<'\n';
        readers=onlyReaders=composed=written=0;
    }
};
} // namespace

int main(int argc,char** argv) try {
    if(argc!=2) throw std::runtime_error("supply one volume capture");
    std::ifstream in(argv[1]);
    auto data=readInitial(in);
    Volume volume(data.layout,data.sources,2);
    std::cout<<"revision,visible,retained,new,changed_readers,readers_only,multiple_ranges\n";
    Surface view(volume);
    Event event;
    while(readEvent(in,event,volume.revision(),volume.layout().capacity())) {
        volume.apply(event);
        view.apply(volume,event);
    }
    std::cerr<<"Verified "<<view.drawn<<" visible samples including "<<view.retained<<" retained\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
