#include "voxics/lab/publish/capture.hpp"

#include <charconv>
#include <iomanip>
#include <istream>
#include <limits>
#include <ostream>
#include <string>

namespace voxics::lab::publish {
namespace {
void require(bool valid,const char* reason) {
    if(!valid) throw std::invalid_argument(reason);
}
std::string token(std::istream& in) {
    std::string s;
    require(bool(in>>std::setw(80)>>s) && s.size()<80,"missing or oversized capture field");
    return s;
}
template<class T=int> T number(std::istream& in) {
    auto s=token(in);
    T v;
    auto [p,err]=std::from_chars(s.data(),s.data()+s.size(),v);
    require(err==std::errc{} && p==s.data()+s.size(),"bad capture number");
    return v;
}
IVec3 point(std::istream& in) {return {number(in),number(in),number(in)};}
} // namespace

void writeInitial(std::ostream& out,const Initial& data) {
    const auto& l=data.layout;
    int k=0;
    for(double m:l.mass) k+=m>0;
    auto old=out.precision(std::numeric_limits<double>::max_digits10);
    out<<"VOXICS_VOLUME 1\nlayout "<<l.extent.x<<' '<<l.extent.y<<' '<<l.extent.z<<' '
       <<l.origin.x<<' '<<l.origin.y<<' '<<l.origin.z<<' '<<l.pitch<<' '<<l.tile<<"\nmasses "<<k<<'\n';
    for(int i=1;i<256;++i) if(l.mass[i]>0) out<<i<<' '<<l.mass[i]<<'\n';
    out.precision(old);
    out<<"sources "<<data.sources.size()<<'\n';
    for(auto [first,n,m,id]:data.sources) out<<first<<' '<<n<<' '<<m<<' '<<id<<'\n';
}
void writeEvent(std::ostream& out,const Event& e) {
    out<<"event "<<e.previous<<' '<<e.revision<<' '<<e.runs.size()<<'\n';
    for(auto [first,n,a,b,kind]:e.runs) out<<first<<' '<<n<<' '<<a<<' '<<b<<' '<<kind<<'\n';
}
void writeEnd(std::ostream& out,std::uint64_t revision) {
    out<<"end "<<revision<<'\n';
}

Initial readInitial(std::istream& in) {
    require(token(in)=="VOXICS_VOLUME" && number(in)==1,"wrong volume version");
    require(token(in)=="layout","missing layout");
    Initial data;
    auto& l=data.layout;
    l.extent=point(in);
    l.origin=point(in);
    l.pitch=number<double>(in);
    l.tile=number(in);
    require(token(in)=="masses","missing masses");
    int count=number(in);
    require(count>0 && count<=255,"invalid material count");
    for(int i=0;i<count;++i) {
        int key=number(in);
        auto m=number<double>(in);
        require(key>0 && key<256 && !l.mass[key] && m>0,"bad material");
        l.mass[key]=m;
    }
    require(token(in)=="sources","missing sources");
    int n=number(in);
    require(n>0 && n<=l.capacity(),"invalid source count");
    for(int i=0;i<n;++i)
        data.sources.push_back({number(in),number(in),number(in),number(in)});
    return data;
}

bool readEvent(std::istream& in,Event& e,std::uint64_t previous,int capacity) {
    auto kind=token(in);
    if(kind=="end") {
        require(number<std::uint64_t>(in)==previous,"wrong final revision");
        in>>std::ws;
        require(in.eof() && !in.bad(),"trailing capture data");
        return false;
    }
    require(kind=="event","missing event");
    e.previous=number<std::uint64_t>(in);
    e.revision=number<std::uint64_t>(in);
    require(e.previous==previous && e.revision>previous,"broken event chain");
    int n=number(in);
    require(n>0 && n<=capacity,"invalid row count");
    e.runs.clear();
    for(int i=0;i<n;++i)
        e.runs.push_back({number(in),number(in),number(in),number(in),number(in)});
    return true;
}
} // namespace voxics::lab::publish
