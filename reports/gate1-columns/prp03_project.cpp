// Detached one-substep projections. No World instance, no discovery, no
// updated constraints, no write-back, no tick loop fed from a projection.
#include "prp03_tape.hpp"
#include "research/fixed/velocity.hpp"
#include "research/linked_support.hpp"
#include <cmath>
#include <iostream>
#include <iomanip>
#include <map>
#include <numeric>
#include <string>
#include <stdexcept>

namespace audit {
using namespace voxics;
namespace cb=contact_block;
namespace ls=linked_support;
using p3t::Danger;using p3t::State;
constexpr double h=(1./60)/4;
constexpr Vec3 g{0,-9.81,0};
constexpr double friction=.7;
void require(bool p,const char* text) {if(!p)throw std::runtime_error(text);}
struct Row {
    struct {unsigned a,b;} key;
    Contact contact;
    Vec3 tangent;
    double normal_impulse{},restitution_target{};
    bool disk{};
};
struct End {
    Quat orientation{};
    Vec3 local_com{};
    double inv_mass;
    bool is_static;
    Vec3& linear_velocity;
    Vec3& angular_velocity;
};
double inverseEffectiveMass(const End& a,const End& b,Vec3 ra,Vec3 rb,Vec3 n,const Mat3& ia,const Mat3& ib) {
    const Vec3 an=cross(ra,n),bn=cross(rb,n);
    return a.inv_mass+b.inv_mass+dot(an,ia*an)+dot(bn,ib*bn);
}
void impulse(End a,End b,Vec3 ra,Vec3 rb,Vec3 j,const Mat3& ia,const Mat3& ib) {
    if(!a.is_static) {
        a.linear_velocity+=j*a.inv_mass;a.angular_velocity+=ia*cross(ra,j);
    }
    if(!b.is_static) {
        b.linear_velocity-=j*b.inv_mass;b.angular_velocity-=ib*cross(rb,j);
    }
}
Vec3 relativeVelocity(const End& a,const End& b,Vec3 ra,Vec3 rb) {
    return a.linear_velocity+cross(a.angular_velocity,ra)-b.linear_velocity-cross(b.angular_velocity,rb);
}
std::pair<Vec3,Vec3> tangents(Vec3 n) {
    const Vec3 axis=std::abs(n.x)<.5773502691896258?Vec3{1,0,0}:
                    std::abs(n.y)<.5773502691896258?Vec3{0,1,0}:Vec3{0,0,1};
    const Vec3 t=normalized(cross(n,axis));
    return {t,cross(n,t)};
}

struct Sample {
    std::vector<unsigned> ids;
    std::vector<cb::Node> nodes;
    std::vector<support_block::Load> mass;
    std::vector<cb::Point> points;
    std::vector<p3t::Row> rows;
    std::vector<cb::Reaction> native;
    bool disk{},changed{};
    double kinetic(cb::Nodes b)const {
        double value=0;
        for(unsigned i=0;i<b.size();++i)if(b[i].im)
            value+=.5*(mass[i].mass*lengthSquared(b[i].v)+dot(b[i].w,mass[i].inertia*b[i].w));
        return value;
    }
    void append(const p3t::Row& r,const std::vector<State>& state) {
        const auto index=[&](unsigned id) {
            const auto it=std::find(ids.begin(),ids.end(),id);
            if(it!=ids.end())return unsigned(it-ids.begin());
            const auto& b=state.at(id);
            nodes.push_back({id?1./b.mass:0.,b.inv,id?b.v+g*h:b.v,b.w});
            mass.push_back({b.mass,b.inertia});
            ids.push_back(id);
            return unsigned(ids.size()-1);
        };
        rows.push_back(r);
        points.push_back({index(r.a),index(r.b),r.ra,r.rb,r.n,r.gap>0?-r.gap/h:0.,{r.warm,r.wt}});
        native.push_back({r.applied,r.tangent});
        disk|=r.disk!=0;
        changed|=r.warm!=r.applied || r.wt!=r.tangent;
    }
};
struct Stats {
    double work{},normal{},speed{},spin{},side{},cone{},balance{},slip{};
    void print()const {
        for(double x:{work,normal,speed,spin,side,cone,balance,slip})std::cout<<','<<x;
    }
};
Stats evaluate(const Sample& s,std::span<const cb::Reaction> proposals,bool disk,
               const std::vector<State>& recorded,bool compare) {
    std::vector<cb::Node> b=s.nodes;
    std::vector<Row> rows(s.rows.size());
    std::vector<fixed_work::Coefficients> scratch(rows.size());
    for(unsigned k=0;k<rows.size();++k) {
        const auto& p=s.points[k];const auto& r=s.rows[k];
        rows[k]={{p.a,p.b},{p.ra,p.rb,p.n,r.gap},proposals[k].tangent,proposals[k].normal,0.,disk};
        if(compare)require(disk==bool(r.disk),"mixed response");
    }
    const auto endpoint=[&](unsigned i)->End{return {{},{},b[i].im,b[i].im==0,b[i].v,b[i].w};};
    const auto inertia=[&](unsigned i)->const Mat3&{return b[i].inv;};
    WorldConfig cfg;cfg.friction=friction;
    fixed_work::cached(rows,endpoint,inertia,tangents,h,cfg,scratch.data());
    Stats result;
    result.work=s.kinetic(b)-s.kinetic(s.nodes);
    std::vector<Vec3> force(b.size()),moment(b.size());
    for(unsigned j=0;j<rows.size();++j) {
        const auto& x=rows[j];const auto& p=s.points[j];
        const auto& raw=s.rows[j];
        if(compare)require(raw.solved==x.normal_impulse && raw.st==x.tangent,"reference impulse");
        const auto z=p.n*x.normal_impulse+x.tangent;
        force[p.a]+=z;force[p.b]-=z;moment[p.a]+=cross(p.ra,z);moment[p.b]-=cross(p.rb,z);
        result.cone=std::max({result.cone,-x.normal_impulse,
                               length(x.tangent)-friction*x.normal_impulse,std::abs(dot(x.tangent,p.n))});
        const auto rel=cb::detail::relative(b,p);
        result.normal=std::max(result.normal,p.target-dot(p.n,rel));
        result.slip=std::max(result.slip,dot(x.tangent,rel));
        if(raw.a && unsigned(raw.a)%36!=unsigned(raw.b)%36)result.side+=x.normal_impulse;
    }
    for(unsigned i=0;i<b.size();++i)if(b[i].im) {
        const auto& r=recorded.at(s.ids[i]);
        if(compare)require(r.vs==b[i].v && r.ws==b[i].w,"reference velocity");
        result.balance=std::max({result.balance,length((b[i].v-s.nodes[i].v)*r.mass-force[i]),
                                 length(r.inertia*(b[i].w-s.nodes[i].w)-moment[i])});
        result.speed=std::max(result.speed,length(b[i].v));
        result.spin=std::max(result.spin,length(b[i].w));
    }
    require(std::isfinite(result.work) && std::isfinite(result.speed) && std::isfinite(result.spin)
            && result.cone<1e-8 && result.balance<1e-8,"inadmissible reaction");
    return result;
}
struct Tape {
    std::ifstream stream;
    std::vector<State> state;
    std::vector<p3t::Row> rows;
    std::vector<Danger> pairs;
    explicit Tape(std::string path):stream(path,std::ios::binary) {
        stream.exceptions(std::ios::badbit|std::ios::failbit);
    }
    void read(unsigned tick,unsigned sub) {
        const auto get=[&](auto& data){
            if(!data.empty())stream.read(reinterpret_cast<char*>(data.data()),data.size()*sizeof(data[0]));
        };
        std::array<double,5> info;
        get(info);
        require(info[0]==tick && info[1]==sub && info[2]==217 &&
                info[3]>=0 && info[3]<100000 && info[4]>=0 && info[4]<100000,"header");
        state.resize(info[2]);rows.resize(info[3]);pairs.resize(info[4]);get(state);get(rows);get(pairs);
    }
};

void inspect(const std::string& label,unsigned tick,unsigned sub,const Tape& tape) {
    if(tape.rows.empty())return;
    // Compact per-substep connectivity, no links through the fixed plane.
    std::array<unsigned,217> parent{};
    std::iota(parent.begin(),parent.end(),0);
    const auto root=[&](unsigned i){while(parent[i]!=i)i=parent[i];return i;};
    for(const auto& r:tape.rows)if(r.a && r.b)parent[root(r.b)]=root(r.a);
    std::map<unsigned,std::vector<const p3t::Row*>> groups;
    for(const auto& r:tape.rows)groups[root(r.b)].push_back(&r);
    for(auto& [key,contacts]:groups) {
        if(contacts.size()<4)continue;
        bool alert=false,control=false;
        for(const auto& p:tape.pairs)if(root(p.b)==key) {
            if(tick==34 && sub>=2 && ((label=="i1" && p.a==113 && p.b==149)
                || (label=="i5" && p.a==137 && p.b==173)))control=true;
            if(p.raw1<=.025 || p.kept1+.005>.025 || p.gaphi>0)continue;
            bool cold=false,warm=false;
            for(const auto c:contacts)if(c->a==p.a && c->b==p.b) {
                const auto& a=tape.state[c->a];const auto& b=tape.state[c->b];
                const auto speed=dot(a.v+cross(a.w,c->ra)-b.v-cross(b.w,c->rb),c->n);
                cold|=speed<0 && !c->warm;warm|=speed>0 && c->warm>0;
            }
            alert|=cold && warm;
        }
        if(!alert && !control && contacts.size()<=support_block::max_points)continue;
        Sample m;
        for(auto c:contacts)m.append(*c,tape.state);
        const bool impact=alert || control;
        unsigned depth=0;
        if(!impact) {
            depth=ls::horizon(m.nodes,m.mass,m.points,g,h,.0015,4);
            if(!depth)continue;
        }
        require(!m.disk && !m.changed,"existing intervention");
        const auto stock=evaluate(m,m.native,m.disk,tape.state,true);
        std::vector<cb::Reaction> proposal(m.points.size());
        cb::Counters work;
        ls::Stats info;
        const auto result=impact?cb::seed(m.nodes,m.points,friction,proposal,work):
            ls::seed(m.nodes,m.mass,m.points,friction,depth,proposal,info);
        const auto applied=result==cb::Result::accepted?evaluate(m,proposal,impact,tape.state,false):stock;
        std::cout<<label<<','<<tick<<','<<sub<<','<<(alert?"alert":control?"control":"linked")<<',';
        for(auto id:m.ids)std::cout<<id<<'.';
        std::cout<<','<<m.points.size()<<','<<depth<<','<<unsigned(result)<<','
                 <<(impact?work.linearizations:info.steps)<<','<<info.scratch_bytes;
        stock.print();applied.print();std::cout<<'\n';
    }
}
} // namespace audit

int main(int argc,char** argv) try {
    using namespace audit;
    if(argc<3)throw std::invalid_argument("project tape-directory label [label ...]");
    std::cout<<std::setprecision(17)<<"label,t,s,mode,ids,rows,depth,status,steps,scratch";
    for(auto prefix:{"old","new"})for(auto metric:{"work","normal","speed","spin","side","cone","balance","slip"})
        std::cout<<','<<prefix<<'_'<<metric;
    std::cout<<'\n';
    for(int i=2;i<argc;++i) {
        Tape tape(std::string(argv[1])+"/"+argv[i]+".tape");
        for(unsigned tick=1;tick<=360;++tick)for(unsigned sub=0;sub<4;++sub) {
            tape.read(tick,sub);inspect(argv[i],tick,sub,tape);
        }
        std::cerr<<argv[i]<<" ok\n";
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
